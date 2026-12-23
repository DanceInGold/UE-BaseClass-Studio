#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"

class FJsonObject;

/** Eine Karte oder ein Revier zur Auswahl, aus world/map-packages.json. */
struct FBcsMapOption
{
	FString Id;
	FString Name;
	FString Description;
	double SizeMb = 0.0;
	double MemoryGb = 0.0;
	/** Rohdaten, die zum Bauen da sein muessen (FBcsMapSource::Id). */
	TArray<FString> Needs;
};

struct FBcsMapGroup
{
	FString Name;
	/** true: genau eine Option der Gruppe, sonst beliebig viele. */
	bool bSingle = false;
	TArray<FBcsMapOption> Options;
};

struct FBcsMapSource
{
	FString Id;
	FString Name;
	double DownloadMb = 0.0;
	bool bPresent = false;
};

/** Auswahl und Zustand, wie "world-map.mjs status --json" sie meldet. */
struct FBcsMapStatus
{
	TArray<FBcsMapGroup> Groups;
	TArray<FBcsMapSource> Sources;

	bool bInstalled = false;
	FString InstalledName;
	FString InstalledAttribution;
	double InstalledMb = 0.0;
	TArray<FString> InstalledSelection;

	FString CacheDir;
	double CacheMb = 0.0;
	double MemoryGb = 0.0;
};

/**
 * Installiert die Weltkarte ins offene Projekt: startet scripts/world-map.mjs (liegt dem Plugin unter
 * Resources/WorldMap bei) mit Node.js und liest dessen JSON-Zeilen mit. Welche Karten es gibt, was geladen und wie
 * gebaut wird, weiss nur das Skript. Neue Karten oder Daten brauchen hier keine Aenderung.
 * Alles laeuft im Game Thread, die Arbeit selbst in einem eigenen Prozess.
 */
class FBcsWorldMapSetup : public TSharedFromThis<FBcsWorldMapSetup>
{
public:
	~FBcsWorldMapSetup();

	/** Liest Auswahl und Zustand neu ein. */
	void Refresh();
	/** Laedt, baut und installiert die gewaehlten Karten. false, wenn es nicht losgeht (Grund in GetMessage). */
	bool Install(const TArray<FString>& Selection);
	/** Loescht geladene Rohdaten und das gebaute Paket. Die Karte im Projekt bleibt. */
	void Clean();
	/** Bricht ab. Ein halber Download bleibt liegen und geht beim naechsten Mal weiter. */
	void Cancel();
	/** Beendet, was laeuft, ohne Meldung. Zum Schliessen des Editors. */
	void Stop();

	/** Laeuft gerade etwas anderes als das kurze Einlesen? */
	bool IsWorking() const { return Job == EJob::Install || Job == EJob::Clean; }
	bool IsBusy() const { return Job != EJob::None; }
	bool IsNodeMissing() const { return bNodeMissing; }

	const TOptional<FBcsMapStatus>& GetStatus() const { return Status; }
	/** "Schritt 1 von 4: Kuestendaten laden, 120 von 928 MB". */
	FString GetStepText() const;
	/** Fortschritt im aktuellen Schritt, leer solange er unbekannt ist. */
	TOptional<float> GetProgress() const;
	/** Ergebnis oder Fehler des letzten Auftrags. */
	const FString& GetMessage() const { return Message; }
	bool HasError() const { return bError; }

	/** Auswahl oder Zustand sind neu eingelesen. */
	FSimpleMulticastDelegate OnStatusChanged;

	/** Ein Auftrag ist zu Ende, gelungen oder nicht. true: es war eine Installation. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnFinished, bool);
	FOnFinished OnFinished;

	/** Verarbeitet eine Zeile des Skripts. Oeffentlich fuer den Test. */
	void ReadLine(const FString& Line);

	static FString ConfiguredNodePath();
	static void SetNodePath(const FString& Path);

	/** Zustand ins Output Log, fuer bcs.Studio.Map. */
	void LogStatus() const;

private:
	enum class EJob : uint8
	{
		None,
		Status,
		Install,
		Clean
	};

	bool Start(EJob NewJob, const FString& Arguments);
	bool Tick(float DeltaTime);
	void ReadOutput();
	void Finish(int32 ExitCode);
	void CloseProcess();
	void Fail(const FString& Text);

	EJob Job = EJob::None;
	FProcHandle Process;
	void* ReadPipe = nullptr;
	void* WritePipe = nullptr;
	FTSTicker::FDelegateHandle TickHandle;
	/** Angefangene Zeile aus der Pipe. */
	FString Pending;

	TOptional<FBcsMapStatus> Status;
	int32 StepIndex = 0;
	int32 StepCount = 0;
	FString StepText;
	double Done = 0.0;
	double Total = 0.0;
	bool bBytes = false;

	FString Message;
	bool bError = false;
	bool bNodeMissing = false;
	/** Ist der laufende oder letzte Auftrag gescheitert? */
	bool bJobFailed = false;
	/** Message kommt vom Einlesen, nicht von einem Auftrag. */
	bool bMessageFromStatus = false;
	bool bStatusRun = false;
};
