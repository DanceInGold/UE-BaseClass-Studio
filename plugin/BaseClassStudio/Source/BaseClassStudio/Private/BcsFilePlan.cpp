#include "BcsFilePlan.h"

#include "BcsStamp.h"
#include "HAL/FileManager.h"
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
}

EBcsPlanError BcsFilePlan::MakePlan(
	const FString& Module,
	const FString& Folder,
	TArray<FBcsGeneratedFile> Files,
	const bool bOverwriteHandEdited,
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

		const TOptional<FString> Existing = ReadExisting(Action.Path);
		Plan.Seen.Add(Action.Path, Existing);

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

	OutPlan = MoveTemp(Plan);
	return EBcsPlanError::None;
}

EBcsPlanError BcsFilePlan::Apply(const FBcsPlan& Plan, TArray<FString>& OutWritten, TArray<FString>& OutSkipped, FString& OutError)
{
	for (const TPair<FString, TOptional<FString>>& Entry : Plan.Seen)
	{
		if (!SameContent(ReadExisting(Entry.Key), Entry.Value))
		{
			OutError = FString::Printf(TEXT("Das Projekt hat sich seit dem Plan ge\u00e4ndert (%s). Bitte neu planen."), *Entry.Key);
			return EBcsPlanError::Stale;
		}
	}

	for (const FBcsPlanAction& Action : Plan.Actions)
	{
		if (Action.Kind == EBcsPlanKind::SkipFile)
		{
			OutSkipped.Add(Action.Path);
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
	return EBcsPlanError::None;
}
