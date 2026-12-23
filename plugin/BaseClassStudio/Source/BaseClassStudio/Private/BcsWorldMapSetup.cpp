#include "BcsWorldMapSetup.h"

#include "BcsAppLauncher.h"
#include "BcsLog.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const TCHAR* MapSetupSection = TEXT("BaseClassStudio");
	const TCHAR* MapSetupNodeKey = TEXT("NodePath");

	bool MapFileExists(const FString& Path)
	{
		return !Path.IsEmpty() && IFileManager::Get().FileExists(*Path);
	}

	TSharedPtr<FJsonObject> ParseMapJson(const FString& Text)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Object) ? Object : nullptr;
	}

	/** Ordner mit dem Kartenskript: die Kopie im Plugin, beim Entwickeln am Tool auch das Repo selbst. */
	FString FindMapTool()
	{
		TArray<FString> Folders;
		if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BaseClassStudio")))
		{
			const FString Base = FPaths::ConvertRelativePathToFull(Plugin->GetBaseDir());
			Folders.Add(FPaths::Combine(Base, TEXT("Resources"), TEXT("WorldMap")));
			Folders.Add(FPaths::ConvertRelativePathToFull(FPaths::Combine(Base, TEXT(".."), TEXT(".."))));
		}
		Folders.Add(BcsAppLauncher::ConfiguredAppPath());
		for (const FString& Folder : Folders)
		{
			if (!Folder.IsEmpty() && MapFileExists(FPaths::Combine(Folder, TEXT("scripts"), TEXT("world-map.mjs"))))
			{
				return Folder;
			}
		}
		return FString();
	}

	/**
	 * Node.js: eingetragener Pfad, dann das Node, mit dem das Plugin gebaut wurde (tool.json), dann PATH und die
	 * ueblichen Orte. Ein Editor aus dem Finder kennt den PATH des Terminals nicht, darum reicht PATH allein nicht.
	 */
	FString FindNode(const FString& ToolDir)
	{
		TArray<FString> Candidates;
		Candidates.Add(FBcsWorldMapSetup::ConfiguredNodePath());

		FString Text;
		if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(ToolDir, TEXT("tool.json"))))
		{
			FString Node;
			const TSharedPtr<FJsonObject> Tool = ParseMapJson(Text);
			if (Tool.IsValid() && Tool->TryGetStringField(TEXT("node"), Node))
			{
				Candidates.Add(Node);
			}
		}

#if PLATFORM_WINDOWS
		const TCHAR* Program = TEXT("node.exe");
#else
		const TCHAR* Program = TEXT("node");
#endif
		TArray<FString> Folders;
		FPlatformMisc::GetEnvironmentVariable(TEXT("PATH")).ParseIntoArray(Folders, FPlatformMisc::GetPathVarDelimiter());
#if PLATFORM_WINDOWS
		const FString ProgramFiles = FPlatformMisc::GetEnvironmentVariable(TEXT("ProgramFiles"));
		if (!ProgramFiles.IsEmpty())
		{
			Folders.Add(FPaths::Combine(ProgramFiles, TEXT("nodejs")));
		}
#else
		Folders.Add(TEXT("/opt/homebrew/bin"));
		Folders.Add(TEXT("/usr/local/bin"));
		Folders.Add(FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT(".volta"), TEXT("bin")));
#endif
		for (const FString& Folder : Folders)
		{
			Candidates.Add(FPaths::Combine(Folder.TrimQuotes(), Program));
		}
		for (const FString& Candidate : Candidates)
		{
			if (MapFileExists(Candidate))
			{
				return Candidate;
			}
		}
		return FString();
	}

	FString MapText(const FJsonObject& Object, const TCHAR* Field)
	{
		FString Value;
		Object.TryGetStringField(Field, Value);
		return Value;
	}

	double MapNumber(const FJsonObject& Object, const TCHAR* Field)
	{
		double Value = 0.0;
		Object.TryGetNumberField(Field, Value);
		return Value;
	}

	/** Ruft Read fuer jedes Objekt in einem JSON-Array auf. */
	template <typename FuncType>
	void ForEachMapObject(const FJsonObject& Object, const TCHAR* Field, FuncType Read)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object.TryGetArrayField(Field, Values) || !Values)
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject>* Item = nullptr;
			if (Value.IsValid() && Value->TryGetObject(Item) && Item && Item->IsValid())
			{
				Read(**Item);
			}
		}
	}

	FBcsMapStatus ReadMapStatus(const FJsonObject& Event)
	{
		FBcsMapStatus Out;
		ForEachMapObject(Event, TEXT("groups"), [&Out](const FJsonObject& Json)
		{
			FBcsMapGroup& Group = Out.Groups.AddDefaulted_GetRef();
			Group.Name = MapText(Json, TEXT("name"));
			Group.bSingle = MapText(Json, TEXT("kind")) == TEXT("one");
			ForEachMapObject(Json, TEXT("options"), [&Group](const FJsonObject& Item)
			{
				FBcsMapOption& Option = Group.Options.AddDefaulted_GetRef();
				Option.Id = MapText(Item, TEXT("id"));
				Option.Name = MapText(Item, TEXT("name"));
				Option.Description = MapText(Item, TEXT("description"));
				Option.SizeMb = MapNumber(Item, TEXT("sizeMb"));
				Option.MemoryGb = MapNumber(Item, TEXT("memoryGb"));
				Item.TryGetStringArrayField(TEXT("needs"), Option.Needs);
			});
		});
		ForEachMapObject(Event, TEXT("sources"), [&Out](const FJsonObject& Json)
		{
			FBcsMapSource& Source = Out.Sources.AddDefaulted_GetRef();
			Source.Id = MapText(Json, TEXT("id"));
			Source.Name = MapText(Json, TEXT("name"));
			Source.DownloadMb = MapNumber(Json, TEXT("downloadMb"));
			Json.TryGetBoolField(TEXT("present"), Source.bPresent);
		});
		const TSharedPtr<FJsonObject>* Installed = nullptr;
		if (Event.TryGetObjectField(TEXT("installed"), Installed) && Installed && Installed->IsValid())
		{
			Out.bInstalled = true;
			Out.InstalledName = MapText(**Installed, TEXT("name"));
			Out.InstalledAttribution = MapText(**Installed, TEXT("attribution"));
			Out.InstalledMb = MapNumber(**Installed, TEXT("sizeMb"));
			(*Installed)->TryGetStringArrayField(TEXT("selection"), Out.InstalledSelection);
		}
		const TSharedPtr<FJsonObject>* Cache = nullptr;
		if (Event.TryGetObjectField(TEXT("cache"), Cache) && Cache && Cache->IsValid())
		{
			Out.CacheDir = MapText(**Cache, TEXT("dir"));
			Out.CacheMb = MapNumber(**Cache, TEXT("sizeMb"));
		}
		Out.MemoryGb = MapNumber(Event, TEXT("memoryGb"));
		return Out;
	}

	FString MapProjectArgument()
	{
		return FString::Printf(TEXT("\"%s\""), *FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()));
	}
}

FBcsWorldMapSetup::~FBcsWorldMapSetup()
{
	Stop();
}

void FBcsWorldMapSetup::Stop()
{
	if (Process.IsValid())
	{
		FPlatformProcess::TerminateProc(Process, true);
	}
	CloseProcess();
	Job = EJob::None;
}

FString FBcsWorldMapSetup::ConfiguredNodePath()
{
	FString Path;
	if (GConfig)
	{
		GConfig->GetString(MapSetupSection, MapSetupNodeKey, Path, GEditorSettingsIni);
	}
	return Path.TrimStartAndEnd().TrimQuotes();
}

void FBcsWorldMapSetup::SetNodePath(const FString& Path)
{
	if (GConfig)
	{
		GConfig->SetString(MapSetupSection, MapSetupNodeKey, *Path.TrimStartAndEnd().TrimQuotes(), GEditorSettingsIni);
		GConfig->Flush(false, GEditorSettingsIni);
	}
}

void FBcsWorldMapSetup::Refresh()
{
	if (!IsBusy())
	{
		Start(EJob::Status, FString::Printf(TEXT("status %s"), *MapProjectArgument()));
	}
}

bool FBcsWorldMapSetup::Install(const TArray<FString>& Selection)
{
	if (IsWorking())
	{
		return false;
	}
	// Die Ids gehen in eine Kommandozeile. Anderes als Buchstaben, Ziffern, Punkt und Striche gibt es darin nicht.
	for (const FString& Id : Selection)
	{
		for (const TCHAR Character : Id)
		{
			if (!FChar::IsAlnum(Character) && Character != TEXT('-') && Character != TEXT('_') && Character != TEXT('.'))
			{
				Fail(FString::Printf(TEXT("Diese Karte gibt es nicht: %s"), *Id));
				return false;
			}
		}
	}
	const FString Joined = FString::Join(Selection, TEXT(","));
	return Start(EJob::Install, FString::Printf(TEXT("setup %s%s"), *MapProjectArgument(), Joined.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" --select %s"), *Joined)));
}

void FBcsWorldMapSetup::Clean()
{
	if (!IsWorking())
	{
		Start(EJob::Clean, TEXT("clean"));
	}
}

void FBcsWorldMapSetup::Cancel()
{
	if (!IsWorking())
	{
		return;
	}
	Stop();
	bError = false;
	Message = TEXT("Abgebrochen. Die Karte im Projekt ist unver\u00e4ndert, ein angefangener Download geht beim n\u00e4chsten Mal weiter.");
	UE_LOG(LogBaseClassStudio, Log, TEXT("Weltkarte: %s"), *Message);
	Refresh();
}

bool FBcsWorldMapSetup::Start(const EJob NewJob, const FString& Arguments)
{
	// Das kurze Einlesen darf ein Auftrag jederzeit abloesen.
	Stop();
	Pending.Reset();
	StepText.Reset();
	StepIndex = StepCount = 0;
	Done = Total = 0.0;
	// Das Ergebnis eines Auftrags bleibt beim Einlesen danach stehen, ein alter Fehler vom Einlesen selbst nicht.
	if (NewJob != EJob::Status || bMessageFromStatus)
	{
		Message.Reset();
		bError = false;
	}
	bMessageFromStatus = false;
	bStatusRun = NewJob == EJob::Status;
	bJobFailed = false;

	const FString ToolDir = FindMapTool();
	if (ToolDir.IsEmpty())
	{
		Fail(TEXT("Dem Plugin fehlt das Kartenskript (Resources/WorldMap). Das Plugin mit \"pnpm build:plugin --install\" oder update-tool.mjs neu installieren."));
		return false;
	}
	const FString Node = FindNode(ToolDir);
	bNodeMissing = Node.IsEmpty();
	if (bNodeMissing)
	{
		Fail(TEXT("Node.js fehlt. Version 22 oder neuer von https://nodejs.org installieren und \"Neu einlesen\" klicken, oder unten den Pfad zu node eintragen."));
		return false;
	}

	if (!FPlatformProcess::CreatePipe(ReadPipe, WritePipe))
	{
		ReadPipe = WritePipe = nullptr;
		Fail(TEXT("Das Kartenskript l\u00e4sst sich nicht starten (keine Pipe)."));
		return false;
	}
	const FString CommandLine = FString::Printf(TEXT("\"%s\" %s --json"), *FPaths::Combine(ToolDir, TEXT("scripts"), TEXT("world-map.mjs")), *Arguments);
	UE_LOG(LogBaseClassStudio, Verbose, TEXT("Weltkarte: \"%s\" %s"), *Node, *CommandLine);
	// Niedrigere Prioritaet: Das Bauen rechnet minutenlang, der Editor soll dabei fluessig bleiben.
	Process = FPlatformProcess::CreateProc(*Node, *CommandLine, false, true, true, nullptr, -1, nullptr, WritePipe);
	if (!Process.IsValid())
	{
		CloseProcess();
		Fail(FString::Printf(TEXT("Node.js l\u00e4sst sich nicht starten: %s"), *Node));
		return false;
	}
	Job = NewJob;
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FBcsWorldMapSetup::Tick), 0.1f);
	return true;
}

bool FBcsWorldMapSetup::Tick(float DeltaTime)
{
	// Erst fragen, dann lesen: So geht nichts verloren, was der Prozess kurz vor dem Ende noch geschrieben hat.
	const bool bRunning = FPlatformProcess::IsProcRunning(Process);
	ReadOutput();
	if (bRunning)
	{
		return true;
	}
	int32 ExitCode = -1;
	FPlatformProcess::GetProcReturnCode(Process, &ExitCode);
	// Der Ticker endet mit diesem Aufruf selbst, Finish darf schon den naechsten starten.
	TickHandle.Reset();
	Finish(ExitCode);
	return false;
}

void FBcsWorldMapSetup::ReadOutput()
{
	for (FString Chunk = FPlatformProcess::ReadPipe(ReadPipe); !Chunk.IsEmpty(); Chunk = FPlatformProcess::ReadPipe(ReadPipe))
	{
		Pending += Chunk;
	}
	int32 End = INDEX_NONE;
	while (Pending.FindChar(TEXT('\n'), End))
	{
		const FString Line = Pending.Left(End).TrimStartAndEnd();
		Pending.RightChopInline(End + 1);
		ReadLine(Line);
	}
}

void FBcsWorldMapSetup::ReadLine(const FString& Line)
{
	if (Line.IsEmpty())
	{
		return;
	}
	const TSharedPtr<FJsonObject> Event = Line.StartsWith(TEXT("{")) ? ParseMapJson(Line) : nullptr;
	if (!Event.IsValid())
	{
		// Warnungen von Node selbst
		UE_LOG(LogBaseClassStudio, Log, TEXT("Weltkarte: %s"), *Line);
		return;
	}
	const FString Type = MapText(*Event, TEXT("type"));
	const FString Text = MapText(*Event, TEXT("text"));
	if (Type == TEXT("progress"))
	{
		Done = MapNumber(*Event, TEXT("done"));
		Total = MapNumber(*Event, TEXT("total"));
		bBytes = MapText(*Event, TEXT("unit")) == TEXT("bytes");
	}
	else if (Type == TEXT("step"))
	{
		StepIndex = static_cast<int32>(MapNumber(*Event, TEXT("index")));
		StepCount = static_cast<int32>(MapNumber(*Event, TEXT("count")));
		StepText = Text;
		Done = Total = 0.0;
		UE_LOG(LogBaseClassStudio, Log, TEXT("Weltkarte: %d/%d %s"), StepIndex, StepCount, *Text);
	}
	else if (Type == TEXT("status"))
	{
		Status = ReadMapStatus(*Event);
	}
	else if (Type == TEXT("error"))
	{
		Fail(Text);
	}
	else if (Type == TEXT("done"))
	{
		Message = Text;
		bError = false;
	}
	else
	{
		UE_LOG(LogBaseClassStudio, Log, TEXT("Weltkarte: %s"), *Text);
	}
}

void FBcsWorldMapSetup::Finish(const int32 ExitCode)
{
	const EJob Finished = Job;
	CloseProcess();
	Job = EJob::None;
	if (ExitCode != 0 && !bJobFailed)
	{
		Fail(FString::Printf(TEXT("Das Kartenskript wurde unerwartet beendet (Exit %d). Oft reicht dann der Arbeitsspeicher nicht: andere Programme schlie\u00dfen oder nur ein Revier w\u00e4hlen. Mehr im Output Log."), ExitCode));
	}
	if (Finished == EJob::Status)
	{
		OnStatusChanged.Broadcast();
		return;
	}
	if (!bJobFailed)
	{
		UE_LOG(LogBaseClassStudio, Log, TEXT("Weltkarte: %s"), *Message);
	}
	OnFinished.Broadcast(Finished == EJob::Install);
	Refresh();
}

void FBcsWorldMapSetup::CloseProcess()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
	if (Process.IsValid())
	{
		FPlatformProcess::CloseProc(Process);
		Process.Reset();
	}
	if (ReadPipe || WritePipe)
	{
		FPlatformProcess::ClosePipe(ReadPipe, WritePipe);
		ReadPipe = WritePipe = nullptr;
	}
}

void FBcsWorldMapSetup::Fail(const FString& Text)
{
	Message = Text;
	bError = true;
	bJobFailed = true;
	bMessageFromStatus = bStatusRun;
	UE_LOG(LogBaseClassStudio, Warning, TEXT("Weltkarte: %s"), *Text);
}

FString FBcsWorldMapSetup::GetStepText() const
{
	if (!IsWorking() || StepText.IsEmpty())
	{
		return IsWorking() ? FString(TEXT("Wird vorbereitet \u2026")) : FString();
	}
	FString Out = FString::Printf(TEXT("Schritt %d von %d: %s"), StepIndex, StepCount, *StepText);
	if (bBytes && Total > 0.0)
	{
		Out += FString::Printf(TEXT(", %.0f von %.0f MB"), Done / 1e6, Total / 1e6);
	}
	else if (bBytes && Done > 0.0)
	{
		Out += FString::Printf(TEXT(", %.0f MB"), Done / 1e6);
	}
	else if (Total > 0.0)
	{
		Out += FString::Printf(TEXT(", %.0f %%"), 100.0 * Done / Total);
	}
	return Out;
}

TOptional<float> FBcsWorldMapSetup::GetProgress() const
{
	if (Total <= 0.0)
	{
		return TOptional<float>();
	}
	return static_cast<float>(FMath::Clamp(Done / Total, 0.0, 1.0));
}

void FBcsWorldMapSetup::LogStatus() const
{
	const FString ToolDir = FindMapTool();
	UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Map: Skript %s, Node %s"), ToolDir.IsEmpty() ? TEXT("FEHLT") : *ToolDir, *FindNode(ToolDir));
	if (IsWorking())
	{
		UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Map: %s"), *GetStepText());
	}
	if (!Message.IsEmpty())
	{
		UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Map: %s"), *Message);
	}
	if (!Status.IsSet())
	{
		UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Map: noch nicht eingelesen, gleich noch einmal aufrufen."));
		return;
	}
	const FBcsMapStatus& Current = Status.GetValue();
	UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Map: im Projekt: %s, %.1f MB. Zwischenspeicher: %s, %.0f MB"),
		Current.bInstalled ? *Current.InstalledName : TEXT("keine Karte"), Current.InstalledMb, *Current.CacheDir, Current.CacheMb);
	for (const FBcsMapGroup& Group : Current.Groups)
	{
		for (const FBcsMapOption& Option : Group.Options)
		{
			UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Map:   %s = %s, etwa %.0f MB"), *Option.Id, *Option.Name, Option.SizeMb);
		}
	}
}
