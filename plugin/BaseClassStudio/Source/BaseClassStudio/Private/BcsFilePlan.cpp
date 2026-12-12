#include "BcsFilePlan.h"

#include "BcsStamp.h"
#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

namespace
{
	bool IsAlpha(const TCHAR Char)
	{
		return (Char >= TEXT('A') && Char <= TEXT('Z')) || (Char >= TEXT('a') && Char <= TEXT('z'));
	}

	bool IsDigit(const TCHAR Char)
	{
		return Char >= TEXT('0') && Char <= TEXT('9');
	}

	/** Wie in plan.ts: ^[A-Za-z][A-Za-z0-9_]*$ */
	bool IsValidModuleName(const FString& Name)
	{
		if (Name.IsEmpty() || !IsAlpha(Name[0]))
		{
			return false;
		}
		for (const TCHAR Char : Name)
		{
			if (!IsAlpha(Char) && !IsDigit(Char) && Char != TEXT('_'))
			{
				return false;
			}
		}
		return true;
	}

	/** Wie in plan.ts: ^[A-Za-z0-9_][A-Za-z0-9_.-]*$ und kein ".." */
	bool IsValidSegment(const FString& Segment)
	{
		if (Segment.IsEmpty() || Segment.Contains(TEXT(".."), ESearchCase::CaseSensitive))
		{
			return false;
		}
		const TCHAR FirstChar = Segment[0];
		if (!IsAlpha(FirstChar) && !IsDigit(FirstChar) && FirstChar != TEXT('_'))
		{
			return false;
		}
		for (const TCHAR Char : Segment)
		{
			if (!IsAlpha(Char) && !IsDigit(Char) && Char != TEXT('_') && Char != TEXT('.') && Char != TEXT('-'))
			{
				return false;
			}
		}
		return true;
	}

	/** Zerlegt an "/" und behaelt leere Teile, damit "/tmp" und "a//b" auffallen. */
	TArray<FString> SplitPath(const FString& Path)
	{
		TArray<FString> Parts;
		Path.ParseIntoArray(Parts, TEXT("/"), false);
		return Parts;
	}

	FString AbsolutePath(const FString& ProjectRelative)
	{
		return FPaths::Combine(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), ProjectRelative);
	}

	/** Liest eine Datei. Nicht gesetzt, wenn es sie nicht gibt. */
	TOptional<FString> ReadExisting(const FString& ProjectRelative)
	{
		const FString Absolute = AbsolutePath(ProjectRelative);
		FString Text;
		if (IFileManager::Get().FileExists(*Absolute) && FFileHelper::LoadFileToString(Text, *Absolute))
		{
			return Text;
		}
		return TOptional<FString>();
	}

	bool SameContent(const TOptional<FString>& A, const TOptional<FString>& B)
	{
		if (A.IsSet() != B.IsSet())
		{
			return false;
		}
		// FString vergleicht mit == ohne Gross- und Kleinschreibung. Hier zaehlt jedes Zeichen.
		return !A.IsSet() || A.GetValue().Equals(B.GetValue(), ESearchCase::CaseSensitive);
	}

	// --- Ersetzen vorhandener Klassen, wie packages/core/src/replace.ts

	const TCHAR* RedirectIniPath = TEXT("Config/DefaultEngine.ini");
	const TCHAR* RedirectSection = TEXT("[CoreRedirects]");

	bool IsIdentifier(const FString& Name)
	{
		if (Name.IsEmpty() || IsDigit(Name[0]))
		{
			return false;
		}
		for (const TCHAR Char : Name)
		{
			if (!IsAlpha(Char) && !IsDigit(Char) && Char != TEXT('_'))
			{
				return false;
			}
		}
		return true;
	}

	/** UShipMover im Modul SpaceGame: /Script/SpaceGame.ShipMover (Klassenpfade stehen ohne Praefix). */
	FString ScriptClassPath(const FString& Module, const FString& CppClass)
	{
		const bool bPrefixed = CppClass.StartsWith(TEXT("A"), ESearchCase::CaseSensitive) || CppClass.StartsWith(TEXT("U"), ESearchCase::CaseSensitive);
		return FString::Printf(TEXT("/Script/%s.%s"), *Module, bPrefixed ? *CppClass.Mid(1) : *CppClass);
	}

	FString RedirectLine(const FString& From, const FString& To)
	{
		return FString::Printf(TEXT("+ClassRedirects=(OldName=\"%s\",NewName=\"%s\")"), *From, *To);
	}

	/** Liest +ClassRedirects=(OldName="...",NewName="...") so wie RedirectLine es schreibt. */
	bool ParseRedirectLine(const FString& Line, FString& OutFrom, FString& OutTo)
	{
		FString Text = Line;
		Text.TrimEndInline();
		const FString Head = TEXT("+ClassRedirects=(OldName=\"");
		const FString Middle = TEXT("\",NewName=\"");
		const FString Tail = TEXT("\")");
		if (!Text.StartsWith(Head, ESearchCase::CaseSensitive) || !Text.EndsWith(Tail, ESearchCase::CaseSensitive))
		{
			return false;
		}
		const FString Inner = Text.Mid(Head.Len(), Text.Len() - Head.Len() - Tail.Len());
		const int32 Split = Inner.Find(Middle, ESearchCase::CaseSensitive);
		if (Split == INDEX_NONE)
		{
			return false;
		}
		OutFrom = Inner.Left(Split);
		OutTo = Inner.Mid(Split + Middle.Len());
		return !OutFrom.Contains(TEXT("\"")) && !OutTo.Contains(TEXT("\""));
	}

	bool IsSectionHeader(const FString& Line)
	{
		return Line.TrimStart().StartsWith(TEXT("["), ESearchCase::CaseSensitive);
	}

	/** Nur Dateien unter Source/<Modul>/ mit gueltigen Pfadteilen, Endung .h oder .cpp. */
	bool IsSourceFileOfModule(const FString& Path, const FString& Module)
	{
		const TArray<FString> Parts = SplitPath(Path);
		if (Parts.Num() < 3 || !Parts[0].Equals(TEXT("Source"), ESearchCase::CaseSensitive) || !Parts[1].Equals(Module, ESearchCase::CaseSensitive))
		{
			return false;
		}
		for (const FString& Part : Parts)
		{
			if (!IsValidSegment(Part))
			{
				return false;
			}
		}
		return Path.EndsWith(TEXT(".h"), ESearchCase::CaseSensitive) || Path.EndsWith(TEXT(".cpp"), ESearchCase::CaseSensitive);
	}

	/** Wo die .cpp zu einem Header ueblicherweise liegt: daneben oder unter Private/ statt Public/ bzw. Classes/. */
	TArray<FString> SourceCandidatesFor(const FString& Header)
	{
		FString Cpp = Header;
		Cpp.RemoveFromEnd(TEXT(".h"), ESearchCase::CaseSensitive);
		Cpp += TEXT(".cpp");
		TArray<FString> Out = { Cpp };
		for (const TCHAR* From : { TEXT("/Public/"), TEXT("/Classes/") })
		{
			if (Cpp.Contains(From, ESearchCase::CaseSensitive))
			{
				Out.Add(Cpp.Replace(From, TEXT("/Private/"), ESearchCase::CaseSensitive));
			}
		}
		return Out;
	}

	TArray<FString> TextLines(const FString& Text)
	{
		TArray<FString> Lines;
		if (!Text.IsEmpty())
		{
			BcsStamp::NormalizeLineEndings(Text).ParseIntoArray(Lines, TEXT("\n"), false);
		}
		return Lines;
	}

	/** Zaehlt UCLASS, USTRUCT, UENUM und UINTERFACE am Zeilenanfang. */
	int32 CountTypeDeclarations(const FString& Text)
	{
		int32 Count = 0;
		for (const FString& RawLine : TextLines(Text))
		{
			const FString Line = RawLine.TrimStart();
			for (const TCHAR* Macro : { TEXT("UCLASS"), TEXT("USTRUCT"), TEXT("UENUM"), TEXT("UINTERFACE") })
			{
				if (Line.StartsWith(Macro, ESearchCase::CaseSensitive) && Line.Mid(FCString::Strlen(Macro)).TrimStart().StartsWith(TEXT("("), ESearchCase::CaseSensitive))
				{
					++Count;
				}
			}
		}
		return Count;
	}

	/** Steht "class [MODUL_API] <Name>" im Text? Vorwaertsdeklarationen ("class UFoo;") zaehlen nicht. */
	bool DeclaresClass(const FString& Text, const FString& ClassName)
	{
		TArray<FString> Tokens;
		Text.ParseIntoArrayWS(Tokens);
		for (int32 Index = 0; Index + 1 < Tokens.Num(); ++Index)
		{
			if (!Tokens[Index].Equals(TEXT("class"), ESearchCase::CaseSensitive))
			{
				continue;
			}
			int32 NameIndex = Index + 1;
			if (Tokens[NameIndex].EndsWith(TEXT("_API"), ESearchCase::CaseSensitive) && NameIndex + 1 < Tokens.Num())
			{
				++NameIndex;
			}
			const FString& Token = Tokens[NameIndex];
			if (Token.Equals(ClassName, ESearchCase::CaseSensitive)
				|| (Token.StartsWith(ClassName, ESearchCase::CaseSensitive) && (Token[ClassName.Len()] == TEXT(':') || Token[ClassName.Len()] == TEXT('{'))))
			{
				return true;
			}
		}
		return false;
	}

	/** #include "Generated/XBase.h" einer eigenen Klasse des Tools: liefert Generated/XBase. */
	TArray<FString> GeneratedBaseIncludes(const FString& Text)
	{
		TArray<FString> Out;
		const FString Head = TEXT("#include \"Generated/");
		const FString Tail = TEXT("Base.h\"");
		for (FString Line : TextLines(Text))
		{
			Line.TrimEndInline();
			if (Line.StartsWith(Head, ESearchCase::CaseSensitive) && Line.EndsWith(Tail, ESearchCase::CaseSensitive))
			{
				const FString Name = Line.Mid(Head.Len(), Line.Len() - Head.Len() - Tail.Len() + 4);
				if (IsIdentifier(Name))
				{
					Out.Add(TEXT("Generated/") + Name);
				}
			}
		}
		return Out;
	}

	FString ToProjectRelative(const FString& Absolute)
	{
		FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
		FPaths::NormalizeDirectoryName(Root);
		FString Path = Absolute;
		FPaths::NormalizeFilename(Path);
		return Path.RemoveFromStart(Root + TEXT("/"), ESearchCase::IgnoreCase) ? Path : FString();
	}

	/** Alle Dateien mit diesem Namen unter Source/<Modul>/, relativ zum Projekt und sortiert. */
	TArray<FString> FindInModule(const FString& Module, const FString& FileName)
	{
		TArray<FString> Found;
		IFileManager::Get().FindFilesRecursive(Found, *AbsolutePath(FString::Printf(TEXT("Source/%s"), *Module)), *FileName, true, false);
		TArray<FString> Out;
		for (const FString& Absolute : Found)
		{
			const FString Relative = ToProjectRelative(Absolute);
			if (!Relative.IsEmpty())
			{
				Out.Add(Relative);
			}
		}
		Out.Sort();
		return Out;
	}
}

FString BcsFilePlan::AddRedirects(const FString& Ini, const TArray<TPair<FString, FString>>& Redirects)
{
	const FString Eol = Ini.Contains(TEXT("\r\n"), ESearchCase::CaseSensitive) ? TEXT("\r\n") : TEXT("\n");
	TArray<FString> Lines = TextLines(Ini);
	if (Lines.Num() > 0 && Lines.Last().IsEmpty())
	{
		Lines.Pop();
	}

	for (const TPair<FString, FString>& Redirect : Redirects)
	{
		int32 Start = Lines.IndexOfByPredicate([](const FString& Line)
		{
			return Line.TrimStartAndEnd().Equals(RedirectSection, ESearchCase::CaseSensitive);
		});
		if (Start == INDEX_NONE)
		{
			if (Lines.Num() > 0 && !Lines.Last().TrimStartAndEnd().IsEmpty())
			{
				Lines.Add(FString());
			}
			Start = Lines.Add(FString(RedirectSection));
		}
		int32 End = Lines.Num();
		for (int32 Index = Start + 1; Index < Lines.Num(); ++Index)
		{
			if (IsSectionHeader(Lines[Index]))
			{
				End = Index;
				break;
			}
		}
		bool bPresent = false;
		for (int32 Index = Start + 1; Index < End; ++Index)
		{
			FString From;
			FString To;
			if (!ParseRedirectLine(Lines[Index], From, To))
			{
				continue;
			}
			if (From.Equals(Redirect.Key, ESearchCase::CaseSensitive) && To.Equals(Redirect.Value, ESearchCase::CaseSensitive))
			{
				bPresent = true;
			}
			else if (To.Equals(Redirect.Key, ESearchCase::CaseSensitive) && !From.Equals(Redirect.Value, ESearchCase::CaseSensitive))
			{
				// Unreal verkettet Redirects nicht: A->B wird zu A->C, wenn jetzt B->C dazukommt.
				Lines[Index] = RedirectLine(From, Redirect.Value);
			}
		}
		if (bPresent)
		{
			continue;
		}
		int32 At = End;
		while (At > Start + 1 && Lines[At - 1].TrimStartAndEnd().IsEmpty())
		{
			--At;
		}
		Lines.Insert(RedirectLine(Redirect.Key, Redirect.Value), At);
	}
	return FString::Join(Lines, *Eol) + Eol;
}

EBcsPlanError BcsFilePlan::MakePlan(
	const FString& Module,
	const FString& Folder,
	TArray<FBcsGeneratedFile> Files,
	const bool bOverwriteHandEdited,
	const TArray<FBcsReplacement>& Replacements,
	const TArray<FString>& ProjectModules,
	FBcsPlan& OutPlan,
	FString& OutError)
{
	if (!IsValidModuleName(Module))
	{
		OutError = FString::Printf(TEXT("Ung\u00fcltiger Modulname: \"%s\"."), *Module);
		return EBcsPlanError::PathOutsideProject;
	}
	// Contains() vergleicht ohne Gross- und Kleinschreibung. Der Ordner auf der Platte muss aber genau so heissen.
	const bool bKnownModule = ProjectModules.ContainsByPredicate([&Module](const FString& Known)
	{
		return Known.Equals(Module, ESearchCase::CaseSensitive);
	});
	if (!bKnownModule)
	{
		OutError = FString::Printf(TEXT("Modul \"%s\" gibt es im Projekt nicht."), *Module);
		return EBcsPlanError::PathOutsideProject;
	}

	// Ein Schraegstrich am Ende ist erlaubt, ein leerer Ordner heisst: direkt im Modulordner.
	FString CleanFolder = Folder;
	CleanFolder.RemoveFromEnd(TEXT("/"), ESearchCase::CaseSensitive);
	FString TargetDir = FString::Printf(TEXT("Source/%s"), *Module);
	if (!CleanFolder.IsEmpty())
	{
		for (const FString& Segment : SplitPath(CleanFolder))
		{
			if (!IsValidSegment(Segment))
			{
				OutError = FString::Printf(TEXT("Ung\u00fcltiger Ordner: \"%s\". Erlaubt sind Buchstaben, Ziffern, _, - und Punkte, getrennt mit /."), *Folder);
				return EBcsPlanError::PathOutsideProject;
			}
		}
		TargetDir += TEXT("/") + CleanFolder;
	}

	if (!IFileManager::Get().DirectoryExists(*AbsolutePath(FString::Printf(TEXT("Source/%s"), *Module))))
	{
		OutError = FString::Printf(TEXT("Den Modulordner Source/%s gibt es im Projekt nicht."), *Module);
		return EBcsPlanError::PathOutsideProject;
	}

	FBcsPlan Plan;
	Plan.PlanId = FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
	Plan.TargetDir = TargetDir;
	Plan.Files = MoveTemp(Files);

	// Vorhandene Klassen ersetzen (packages/core/src/replace.ts): erst verschieben, dann schreiben, dann Redirects.
	const FString BackupDir = FString::Printf(TEXT("Saved/BaseClassStudio/Replaced/%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")));
	TSet<FString> Removed;
	TArray<FBcsPlanAction> RemoveActions;
	TArray<TPair<FString, FString>> Redirects;
	auto ReadSeen = [&Plan](const FString& Path)
	{
		const TOptional<FString> Content = ReadExisting(Path);
		Plan.Seen.Add(Path, Content);
		return Content;
	};
	auto Remove = [&Removed, &RemoveActions, &BackupDir](const FString& Path)
	{
		if (Removed.Contains(Path))
		{
			return;
		}
		Removed.Add(Path);
		FBcsPlanAction Action;
		Action.Kind = EBcsPlanKind::RemoveFile;
		Action.Path = Path;
		Action.Backup = BackupDir + TEXT("/") + Path;
		RemoveActions.Add(MoveTemp(Action));
	};
	auto IsKnown = [&ProjectModules](const FString& Name)
	{
		return ProjectModules.ContainsByPredicate([&Name](const FString& Known)
		{
			return Known.Equals(Name, ESearchCase::CaseSensitive);
		});
	};

	for (const FBcsReplacement& Replacement : Replacements)
	{
		if (!IsIdentifier(Replacement.OldClass) || !IsIdentifier(Replacement.NewClass) || !IsKnown(Replacement.OldModule) || !IsKnown(Replacement.NewModule))
		{
			OutError = FString::Printf(TEXT("Ersetzen von \"%s\" durch \"%s\": Klasse oder Modul ung\u00fcltig."), *Replacement.OldClass, *Replacement.NewClass);
			return EBcsPlanError::PathOutsideProject;
		}
		if (!Replacement.OldHeader.IsEmpty())
		{
			const FString& Header = Replacement.OldHeader;
			if (!IsSourceFileOfModule(Header, Replacement.OldModule))
			{
				OutError = FString::Printf(TEXT("Die Datei %s liegt nicht im Modul %s. Das Tool verschiebt nur Dateien unter Source/%s/."), *Header, *Replacement.OldModule, *Replacement.OldModule);
				return EBcsPlanError::PathOutsideProject;
			}
			const TOptional<FString> Text = ReadSeen(Header);
			if (Text.IsSet())
			{
				if (!DeclaresClass(Text.GetValue(), Replacement.OldClass))
				{
					OutError = FString::Printf(TEXT("%s enth\u00e4lt die Klasse %s nicht (mehr). Bitte den Workspace neu laden."), *Header, *Replacement.OldClass);
					return EBcsPlanError::PathOutsideProject;
				}
				const int32 Declarations = CountTypeDeclarations(Text.GetValue());
				if (Declarations > 1)
				{
					OutError = FString::Printf(TEXT("%s enth\u00e4lt au\u00dfer %s noch weitere Typen (%d UCLASS/USTRUCT/UENUM). Das Tool verschiebt die Datei darum nicht. Bitte %s vorher in eine eigene Datei verschieben oder von Hand entfernen."), *Header, *Replacement.OldClass, Declarations, *Replacement.OldClass);
					return EBcsPlanError::PathOutsideProject;
				}
				Remove(Header);

				FString Source;
				for (const FString& Candidate : SourceCandidatesFor(Header))
				{
					if (ReadSeen(Candidate).IsSet())
					{
						Source = Candidate;
						break;
					}
				}
				if (Source.IsEmpty())
				{
					FString Name = FPaths::GetBaseFilename(Header) + TEXT(".cpp");
					const TArray<FString> Found = FindInModule(Replacement.OldModule, Name);
					if (Found.Num() > 1)
					{
						OutError = FString::Printf(TEXT("Zu %s gibt es mehrere %s (%s). Bitte die richtige von Hand entfernen."), *Header, *Name, *FString::Join(Found, TEXT(", ")));
						return EBcsPlanError::PathOutsideProject;
					}
					if (Found.Num() == 1 && ReadSeen(Found[0]).IsSet())
					{
						Source = Found[0];
					}
				}
				if (!Source.IsEmpty())
				{
					if (!IsSourceFileOfModule(Source, Replacement.OldModule))
					{
						OutError = FString::Printf(TEXT("Die Datei %s liegt nicht im Modul %s."), *Source, *Replacement.OldModule);
						return EBcsPlanError::PathOutsideProject;
					}
					Remove(Source);
				}

				// Stammt die alte Klasse selbst vom Tool, gehoert ihre Base mit dazu. Nur Dateien des Tools, nie fremde.
				if (BcsStamp::Inspect(Text.GetValue()) == EBcsFileOrigin::User)
				{
					const FString Dir = FPaths::GetPath(Header);
					for (const FString& Base : GeneratedBaseIncludes(Text.GetValue()))
					{
						for (const TCHAR* Extension : { TEXT(".h"), TEXT(".cpp") })
						{
							const FString Path = Dir + TEXT("/") + Base + Extension;
							const TOptional<FString> Content = ReadSeen(Path);
							if (!Content.IsSet())
							{
								continue;
							}
							const EBcsFileOrigin Origin = BcsStamp::Inspect(Content.GetValue());
							if (Origin == EBcsFileOrigin::Tool || Origin == EBcsFileOrigin::ToolEdited)
							{
								Remove(Path);
							}
						}
					}
				}
			}
		}
		const FString From = ScriptClassPath(Replacement.OldModule, Replacement.OldClass);
		const FString To = ScriptClassPath(Replacement.NewModule, Replacement.NewClass);
		if (!From.Equals(To, ESearchCase::CaseSensitive))
		{
			Redirects.Emplace(From, To);
		}
	}
	Plan.Actions.Append(MoveTemp(RemoveActions));
	if (Plan.Actions.Num() > 0)
	{
		Plan.bNeedsFullBuild = true;
	}

	for (int32 Index = 0; Index < Plan.Files.Num(); ++Index)
	{
		const FBcsGeneratedFile& File = Plan.Files[Index];
		for (const FString& Segment : SplitPath(File.Path))
		{
			if (!IsValidSegment(Segment))
			{
				OutError = FString::Printf(TEXT("Ung\u00fcltiger Dateipfad: \"%s\"."), *File.Path);
				return EBcsPlanError::PathOutsideProject;
			}
		}

		FBcsPlanAction Action;
		Action.Path = TargetDir + TEXT("/") + File.Path;
		Action.FileIndex = Index;

		const TOptional<FString> OnDisk = ReadExisting(Action.Path);
		Plan.Seen.Add(Action.Path, OnDisk);
		// Eine Datei, die gleich verschoben wird, gilt als frei: die neue wird angelegt.
		const TOptional<FString> Existing = Removed.Contains(Action.Path) ? TOptional<FString>() : OnDisk;

		if (!Existing.IsSet())
		{
			Action.Kind = EBcsPlanKind::CreateFile;
		}
		else if (File.bUserOwned)
		{
			Action.Kind = EBcsPlanKind::SkipFile;
			Action.Reason = TEXT("userOwned");
		}
		else if (BcsStamp::NormalizeLineEndings(Existing.GetValue()).Equals(File.Content, ESearchCase::CaseSensitive))
		{
			Action.Kind = EBcsPlanKind::SkipFile;
			Action.Reason = TEXT("unchanged");
		}
		else
		{
			const EBcsFileOrigin Origin = BcsStamp::Inspect(Existing.GetValue());
			if (Origin == EBcsFileOrigin::Tool)
			{
				Action.Kind = EBcsPlanKind::OverwriteFile;
			}
			else if (Origin == EBcsFileOrigin::ToolEdited && bOverwriteHandEdited)
			{
				Action.Kind = EBcsPlanKind::OverwriteFile;
				Action.bHandEdited = true;
			}
			else
			{
				// Fremde Dateien und Dateien des Nutzers ueberschreibt das Tool nie, auch nicht auf Wunsch.
				Action.Kind = EBcsPlanKind::SkipFile;
				Action.Reason = Origin == EBcsFileOrigin::ToolEdited ? TEXT("handEdited") : (Origin == EBcsFileOrigin::User ? TEXT("userOwned") : TEXT("foreign"));
			}
		}

		if (Action.Kind == EBcsPlanKind::CreateFile || (Action.Kind == EBcsPlanKind::OverwriteFile && Action.Path.EndsWith(TEXT(".h"), ESearchCase::CaseSensitive)))
		{
			Plan.bNeedsFullBuild = true;
		}
		Plan.Actions.Add(MoveTemp(Action));
	}

	// Nur Redirects, die noch fehlen. Steht derselbe schon in der Datei, bleibt sie unberuehrt.
	if (Redirects.Num() > 0)
	{
		const TOptional<FString> IniOnDisk = ReadSeen(RedirectIniPath);
		FString Ini = IniOnDisk.IsSet() ? IniOnDisk.GetValue() : FString();
		for (const TPair<FString, FString>& Redirect : Redirects)
		{
			const FString Next = BcsFilePlan::AddRedirects(Ini, { Redirect });
			FString Before = BcsStamp::NormalizeLineEndings(Ini);
			FString After = BcsStamp::NormalizeLineEndings(Next);
			Before.TrimEndInline();
			After.TrimEndInline();
			if (!Before.Equals(After, ESearchCase::CaseSensitive))
			{
				FBcsPlanAction Action;
				Action.Kind = EBcsPlanKind::AddRedirect;
				Action.Path = RedirectIniPath;
				Action.From = Redirect.Key;
				Action.To = Redirect.Value;
				Plan.Actions.Add(MoveTemp(Action));
				Plan.bNeedsFullBuild = true;
			}
			Ini = Next;
		}
	}

	OutPlan = MoveTemp(Plan);
	return EBcsPlanError::None;
}

EBcsPlanError BcsFilePlan::Apply(const FBcsPlan& Plan, TArray<FString>& OutWritten, TArray<FString>& OutSkipped, TArray<FString>& OutRemoved, FString& OutError)
{
	for (const TPair<FString, TOptional<FString>>& Entry : Plan.Seen)
	{
		if (!SameContent(ReadExisting(Entry.Key), Entry.Value))
		{
			OutError = FString::Printf(TEXT("Das Projekt hat sich seit dem Plan ge\u00e4ndert (%s). Bitte neu planen."), *Entry.Key);
			return EBcsPlanError::Stale;
		}
	}

	TMap<FString, TArray<TPair<FString, FString>>> RedirectsByFile;
	for (const FBcsPlanAction& Action : Plan.Actions)
	{
		if (Action.Kind == EBcsPlanKind::SkipFile)
		{
			OutSkipped.Add(Action.Path);
			continue;
		}
		if (Action.Kind == EBcsPlanKind::RemoveFile)
		{
			// Verschieben statt loeschen: die alte Klasse bleibt unter Saved/ erhalten.
			const FString Backup = AbsolutePath(Action.Backup);
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
			if (!IFileManager::Get().Move(*Backup, *AbsolutePath(Action.Path), false))
			{
				OutError = FString::Printf(TEXT("Datei l\u00e4sst sich nicht nach %s verschieben: %s"), *Action.Backup, *Action.Path);
				return EBcsPlanError::Internal;
			}
			OutRemoved.Add(Action.Path);
			continue;
		}
		if (Action.Kind == EBcsPlanKind::AddRedirect)
		{
			RedirectsByFile.FindOrAdd(Action.Path).Emplace(Action.From, Action.To);
			continue;
		}
		if (!Plan.Files.IsValidIndex(Action.FileIndex))
		{
			OutError = FString::Printf(TEXT("Plan und Dateien passen nicht zusammen: %s"), *Action.Path);
			return EBcsPlanError::Internal;
		}

		const FString Absolute = AbsolutePath(Action.Path);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Absolute), true);
		// UTF-8 ohne BOM und LF, genau wie die App es schickt (docs/adr/0006).
		if (!FFileHelper::SaveStringToFile(Plan.Files[Action.FileIndex].Content, *Absolute, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			OutError = FString::Printf(TEXT("Datei l\u00e4sst sich nicht schreiben: %s"), *Action.Path);
			return EBcsPlanError::Internal;
		}
		OutWritten.Add(Action.Path);
	}

	for (const TPair<FString, TArray<TPair<FString, FString>>>& Entry : RedirectsByFile)
	{
		const TOptional<FString> Ini = ReadExisting(Entry.Key);
		const FString Absolute = AbsolutePath(Entry.Key);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Absolute), true);
		if (!FFileHelper::SaveStringToFile(BcsFilePlan::AddRedirects(Ini.IsSet() ? Ini.GetValue() : FString(), Entry.Value), *Absolute, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			OutError = FString::Printf(TEXT("Datei l\u00e4sst sich nicht schreiben: %s"), *Entry.Key);
			return EBcsPlanError::Internal;
		}
		OutWritten.Add(Entry.Key);
	}
	return EBcsPlanError::None;
}
