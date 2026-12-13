# 06 Schnittstellen zwischen Klassen

Klassen sollen Werte voneinander lesen können: Das Radar gibt Kontakte aus, das Display zeigt sie, das Geschütz entscheidet danach. Dieses Dokument beschreibt, wie das im erzeugten Code aussieht.

## Prinzip: Anbieter und Leser

```mermaid
flowchart LR
    subgraph Anbieter["Anbieter (z. B. Radar)"]
        A1[aktive Bausteine<br/>mit Ausgaben] --> A2[(F&lt;Name&gt;Data)]
        A2 --> A3[GetData]
        A2 --> A4{{On&lt;Name&gt;DataChanged}}
    end
    subgraph Leser["Leser (z. B. Display)"]
        L1[Quelle finden] --> L2[an Event binden]
        L2 --> L3[(Last&lt;Name&gt;Data)]
        L3 --> L4[Anzeige, Entscheidung,<br/>Blueprint-Event]
    end
    A4 -- Broadcast --> L2
    A3 -. "Abfrage bei Bedarf" .-> L3
```

**Anbieter:** Jede Klasse, deren aktive Bausteine Ausgaben haben, bekommt automatisch

- eine Struct `F<Name>Data` mit allen Ausgaben plus `Timestamp`,
- eine Property `Data` und den Getter `GetData()`,
- ein Delegate `FOn<Name>DataChanged` und die Property `On<Name>DataChanged`,
- `PublishData()`, das die Struct neu befüllt und nur bei Änderung sendet. Aufgerufen per Timer (Standard 0,1 s) oder am Ende des Ticks.

**Leser:** Der Baustein „Werte lesen von …“ erzeugt

- eine Referenz auf die Quelle (`TWeakObjectPtr`),
- Code zum Finden der Quelle in `BeginPlay` bzw. `NativeConstruct`,
- die Bindung an das Event oder, bei Quellen ohne Event, einen Timer, der die Felder liest,
- eine Kopie der letzten Daten `Last<Name>Data` und das Blueprint-Event `On<Name>DataReceived`.

Warum Structs und Events statt direkter Property-Zugriffe: Der Anbieter bestimmt, was öffentlich ist. Leser hängen nicht an internen Namen. Ein Event spart Polling. Und eine Struct lässt sich in einem Rutsch replizieren und an Blueprints geben.

## Generierte Typen am Beispiel Erfassungssystem

```cpp
/** Outputs of UDetectionComponentBase. Marked BcsData, so the value list of a terminal offers its fields in the editor. */
USTRUCT(BlueprintType, meta=(BcsData))
struct SPACEGAME_API FDetectionData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Data", meta=(DisplayName="Online"))
	bool bOnline = false;

	UPROPERTY(BlueprintReadOnly, Category="Data", meta=(DisplayName="Kontakte"))
	int32 ContactCount = 0;

	UPROPERTY(BlueprintReadOnly, Category="Data", meta=(DisplayName="Naechster Kontakt", Units="cm", BcsUnit="cm"))
	float NearestDistance = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Data")
	double Timestamp = 0.0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDetectionDataChanged, const FDetectionData&, Data);
```

Die Felder ergeben sich nur aus den aktiven Bausteinen. Schaltet man „Freund-Feind-Kennung“ ein, kommt `HostileCount` dazu.

Anzeigename und Einheit kommen aus `label` und `einheit` der Ausgabe im Baustein. `meta=(BcsData)` an der Struct und `DisplayName`/`BcsUnit` an den Feldern sind nur im Editor sichtbar. Die [Werteliste](presets/terminal_content/details/werteliste.md) des Terminals sammelt darüber alle Ausgaben des Projekts für ihr Dropdown und übernimmt Name und Einheit in ihre Zeilen.

### Listen, Actor-Zeiger und Enums als Ausgabe

Ausgaben müssen keine einfachen Zahlen sein. Der Baustein „Erfassungsliste und Auswahl“ des Erfassungssystems gibt eine Liste, den gewählten Actor und einen Status aus:

```cpp
UENUM(BlueprintType)
enum class EDetectionStatus : uint8 { Offline, Jammed, Searching, Detected, Tracking };

USTRUCT(BlueprintType)
struct SPACEGAME_API FDetectedActor
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category="Detection") TObjectPtr<AActor> Actor = nullptr;
	UPROPERTY(BlueprintReadOnly, Category="Detection") FName Name;
	UPROPERTY(BlueprintReadOnly, Category="Detection") float Distance = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Detection") bool bSelected = false;
	// operator== vergleicht Actor, Auswahl und Abstand (ab 10 cm Unterschied)
};

// in FDetectionData:
//   EDetectionStatus DetectionStatus; TObjectPtr<AActor> SelectedTarget;
//   float SelectedDistance; TArray<FDetectedActor> DetectedActors; float ScanRadius;
```

Dafür kennt ein Baustein neben den einfachen Typen Enums (`E…`), Actor-Zeiger (`TObjectPtr<A…>`) und Listen von Structs (`TArray<F…>`). Die Typen selbst legt der Baustein im Slot `sharedTypes` an. Enums brauchen in `standard` einen Anfangswert. `PublishData` sendet nur bei Änderung, deshalb muss eine Struct in einer Liste `operator==` haben. Beim Anzeigen als Text (Baustein „Gelesene Werte anzeigen“) erscheinen Listen als Anzahl, Zeiger als Name und Enums als Zahl.

Ein Leser nutzt `SelectedTarget` zum Beispiel für „Auf Ziel ausrichten“ (Parameter *Ziel* auf *Gelesenes Ziel*), siehe [Turmsystem](presets/turret/README.md).

## Quelle finden

| Modus | Wie | Wann sinnvoll |
|---|---|---|
| **Gleicher Actor** | `GetOwner()->FindComponentByClass<URadarComponent>()`. Bei Widgets über `GetOwningPlayerPawn()` | Systeme auf demselben Schiff, Cockpit-Anzeige des eigenen Schiffs |
| **Actor mit Tag** | `UGameplayStatics::GetAllActorsWithTag`, erstes Ergebnis, dann Component suchen | eine zentrale Station, ein Leitschiff |
| **Actor einer Klasse** | `UGameplayStatics::GetActorOfClass`. Ist die Quelle selbst ein Actor, mit ihrer Klasse. Ist sie ein Component, mit der Eigenschaft `SourceActorClass` (`TSubclassOf<AActor>`), die man im Editor auf den Blueprint setzt, der das Component trägt | genau ein solcher Actor im Level |
| **Referenz-Property** | `UPROPERTY(EditInstanceOnly) TObjectPtr<AActor> SourceActor`, im Level pro Instanz gesetzt. Bei Widgets stattdessen `ExposeOnSpawn`, damit die Referenz bei „Create Widget“ als Eingang erscheint | mehrere mögliche Quellen, Designer entscheidet pro Instanz |

Die Workspace-Analyse hilft bei der Wahl: Sie weiß, auf welchen Blueprints das Quell-Component sitzt und welche Tags es gibt, und warnt, wenn der gewählte Weg im Projekt nichts finden würde.

```mermaid
flowchart TD
    S([Leser: BeginPlay]) --> M{Modus}
    M -- Gleicher Actor --> O[Owner bzw. Owning Pawn] --> FC[FindComponentByClass]
    M -- Tag --> T[GetAllActorsWithTag] --> FC
    M -- Klasse --> K[GetActorOfClass] --> FC
    M -- Referenz --> R[Source-Property] --> FC
    FC --> Q{gefunden?}
    Q -- ja --> E{Quelle generiert?}
    E -- ja --> B[AddDynamic an On…DataChanged<br/>+ einmal GetData lesen]
    E -- nein --> P[Timer: Felder lesen]
    Q -- nein --> W[Warnung ins Log,<br/>später erneut versuchen]
```

## Beispiel: Radar → Display und Geschütz

```mermaid
sequenceDiagram
    autonumber
    participant Rad as URadarComponent
    participant Dis as URadarScreenWidget
    participant Tur as UTurretComponent
    Note over Dis,Tur: BeginPlay / NativeConstruct
    Dis->>Rad: FindComponentByClass + AddDynamic
    Tur->>Rad: FindComponentByClass + AddDynamic
    loop alle ScanInterval
        Rad->>Rad: ScanForTargets
        Rad->>Rad: PublishData (nur bei Änderung)
        Rad-->>Dis: OnRadarDataChanged(FRadarData)
        Rad-->>Tur: OnRadarDataChanged(FRadarData)
        Dis->>Dis: ContactCountText setzen
        Tur->>Tur: EvaluateDecision: ContactCount > 0 → Active
        Tur->>Tur: UpdateAim im Tick, wenn Active
    end
```

## Vorhandenes C++ als Quelle

Die Workspace-Analyse liest per Reflection alle Blueprint-lesbaren Properties vorhandener Klassen (z. B. `UHealthComponent::Health`). Solche Klassen haben kein generiertes Event, also liest der Leser per Timer:

```cpp
void UShieldDisplayWidgetBase::PollSource()
{
	if (const UHealthComponent* Src = Source.Get())
	{
		LastHealthData.Health = Src->Health;
		LastHealthData.MaxHealth = Src->MaxHealth;
		RefreshDisplay();
	}
}
```

Voraussetzung: Die Properties sind `public` und das Modul der Quelle ist im `Build.cs` des Ziel-Moduls eingetragen. Das Tool prüft beides und schlägt die Änderung am `Build.cs` vor.

## Blueprint-Variablen als Quelle

C++ kennt Variablen, die nur in einem Blueprint existieren, zur Compile-Zeit nicht. Direkt lesen geht deshalb nicht. Das Tool bietet zwei Umwege an:

```mermaid
flowchart LR
    V[Variable ShieldStrength<br/>nur in BP_PlayerShip] --> Q{Was tun?}
    Q --> A[A: In C++-Basis verschieben<br/>Tool erzeugt Property in der Elternklasse,<br/>Blueprint-Variable wird ersetzt]
    Q --> B[B: Interface<br/>Tool erzeugt IShieldProvider mit GetShieldStrength,<br/>Blueprint implementiert es]
    A --> R[C++ liest direkt]
    B --> S[C++ ruft Interface auf]
```

Variante A ist sauberer, ändert aber den Blueprint. Variante B lässt den Blueprint, wie er ist, kostet aber einen Funktionsaufruf über die Blueprint-VM.

## Multiplayer

Ist der Baustein „Replikation“ aktiv:

- `Data` wird repliziert (`ReplicatedUsing=OnRep_Data`), `OnRep_Data` sendet das Event auf den Clients.
- Zielsuche, Entscheidung und Zustandswechsel laufen nur mit Authority.
- Leser auf Clients bekommen dieselben Events wie auf dem Server.

Multiplayer ist vorerst nicht geplant ([Entscheidung](README.md#entschieden)). Ohne den Baustein entsteht kein Netzwerk-Code. Welche Presets sich später ohne Umbau multiplayerfähig machen lassen, steht im [Preset-Katalog](presets/_gemeinsam/multiplayer.md).
