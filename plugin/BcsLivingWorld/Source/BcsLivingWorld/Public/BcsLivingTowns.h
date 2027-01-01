#pragma once

#include "Async/Future.h"
#include "BcsBuildingKit.h"
#include "BcsLivingSystem.h"
#include "BcsOwnBuilding.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "CityPlanner.h"
#include "RealHouses.h"
#include "Templates/SharedPointer.h"
#include "TownPlanner.h"
#include "BcsLivingTowns.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** A town that somebody else asks for, e.g. a zone with a type or a mission. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsTownOrder
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	FString Name;

	/** Somewhere near the coast. The town looks for the shore up to 7 km around it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	FVector Location = FVector::ZeroVector;

	/** People. Decides on size, harbour and towers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town", meta=(ClampMin="60", ClampMax="5000000"))
	double Population = 3000.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	EBcsTownStyle Style = EBcsTownStyle::North;

	/** With a quay and cranes, however small it is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	bool bPort = false;

	/** Only deep water before the shore and on the way out to sea, no buildings: somebody else builds the quay. Population then only says how long it is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	bool bOnlyWater = false;

	/** Nothing but the harbour, no houses. Population then only says how much ground around it is looked at. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	bool bOnlyHarbour = false;

	/** Length of the quay in cm, and the harbour stays exactly at this shore. 0: as the number of people says. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town", meta=(ClampMin="0", ClampMax="52800"))
	double QuayLength = 0.0;

	/** What KeepAllFree keeps free under this name does not count for this town: its own place. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	FName OwnArea;

	/** Another number arranges cranes, sheds and containers of the harbour anew, the houses stay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Town")
	int32 Arrangement = 0;
};

/** A single house on a fixed place, e.g. on a building plot of a zone. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsBuildingOrder
{
	GENERATED_BODY()

	/** Middle of the house. The height comes from the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building")
	FVector Location = FVector::ZeroVector;

	/** Degrees, the front looks there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building")
	double Yaw = 0.0;

	/** Name of the kit. None: one that fits style and kind, without one the built-in parts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building")
	FName Kit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building")
	EBcsTownStyle Style = EBcsTownStyle::North;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building")
	EBcsBuildingKind Kind = EBcsBuildingKind::Home;

	/** In modules, 0: random within the limits of the kit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building", meta=(ClampMin="0", ClampMax="40"))
	int32 Wide = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building", meta=(ClampMin="0", ClampMax="40"))
	int32 Deep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building", meta=(ClampMin="0", ClampMax="40"))
	int32 Floors = 0;

	/** Same number, same house. 0: from the name of the source. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Building")
	int32 Seed = 0;
};

/** A place of the settlement list. */
struct FBcsSettlement
{
	FString Name;
	double Latitude = 0.0;
	double Longitude = 0.0;
	double Population = 0.0;
	int32 Style = 0;
	bool bPort = false;
	/** Where the harbour lies if that is not the shore nearest to the middle. */
	double HarbourLatitude = 0.0;
	double HarbourLongitude = 0.0;
};

/** An own model in the level, so that it is also found where it is larger than the house it replaces. */
struct FBcsPlacedModel
{
	FName Building;
	FBox Bounds = FBox(ForceInit);
};

/** A town while it is being built and afterwards. */
struct FBcsTown
{
	enum class EStage : uint8
	{
		FindShore,
		Sample,
		Plan,
		Spawn,
		Done,
		Failed
	};
	FString Name;
	uint64 Key = 0;
	FVector Center = FVector::ZeroVector;
	BcsLiving::FTownInput Input;
	EStage Stage = EStage::FindShore;
	int32 Cursor = 0;
	double RetryAt = 0.0;
	/** So long it waits for the map to know the quays around, then it is planned without them. */
	double WallsUntil = 0.0;
	/** Kept free for this town itself. */
	FName OwnArea;
	TSharedPtr<BcsLiving::FGroundGrid> Grid;
	TFuture<TSharedPtr<BcsLiving::FTownPlan>> Work;
	TSharedPtr<BcsLiving::FTownPlan> Result;
	/** Transforms and custom data by mesh, on their way into the level. */
	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> Data;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> OldMeshes;
	TArray<FBcsPlacedModel> Models;
	/** Ground heights at some places, to notice when finer land arrives. */
	TArray<FVector> Checks;
	/** The coast the plan was made with, and how far away the ship was then. */
	std::vector<BcsLiving::FCoastCheck> CoastChecks;
	double PlannedFrom = 0.0;
	/** What the world system knows the deep water of this harbour by. */
	TArray<FName> DeepWater;
	double NextCheck = 0.0;
	/** Set for a single house. */
	TSharedPtr<BcsLiving::FBuildingInput> Building;
	FName BuildingKit;
	/** Somebody has kept a place free or given it back, so the plan is made once more. */
	bool bRenew = false;
};

/** A house of a city, a town or a harbour, for own blueprints and the console. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsRealHouse
{
	GENERATED_BODY()

	/** Stays the same in every game. An own model is tied to it. */
	UPROPERTY(BlueprintReadOnly, Category="House")
	FName Building;

	/** Only some have one. */
	UPROPERTY(BlueprintReadOnly, Category="House")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category="House")
	FString Kind;

	/** Middle of its floor. */
	UPROPERTY(BlueprintReadOnly, Category="House")
	FVector Location = FVector::ZeroVector;

	/** To the north, to the east and up, in cm. */
	UPROPERTY(BlueprintReadOnly, Category="House")
	FVector Size = FVector::ZeroVector;

	/** Degrees, its longest wall looks there. */
	UPROPERTY(BlueprintReadOnly, Category="House")
	double Yaw = 0.0;

	UPROPERTY(BlueprintReadOnly, Category="House")
	int32 Floors = 0;

	/** None: built-in parts. */
	UPROPERTY(BlueprintReadOnly, Category="House")
	FName Kit;

	/** An own model stands there. */
	UPROPERTY(BlueprintReadOnly, Category="House")
	bool bReplaced = false;
};

/** A large city: real houses from Resources/cities or made up streets and blocks. */
struct FBcsCity
{
	/** A house of the list beside the file. */
	struct FListed
	{
		FName Building;
		double Latitude = 0.0;
		double Longitude = 0.0;
	};
	FString Name;
	/** Different for every city of this game. */
	uint64 Number = 0;
	/** Made up. Then there is no file, one unit is 1 cm and Offset is its middle. */
	bool bMade = false;
	BcsLiving::FCityArea Area;
	std::vector<BcsLiving::FCityArea> Others;
	/** What is known about its districts so far. Stays, so that all tiles agree on it. */
	std::unordered_map<uint64_t, BcsLiving::FDistrictGround> Grounds;
	TArray<FListed> Listed;
	/** The houses of the file that are built when only single ones are wanted, by tile. */
	TMap<int32, std::unordered_set<std::string>> Singles;
	/** Tiles of houses that were looked for by name. */
	TMap<FName, int32> Places;
	TArray<uint8> Bytes;
	BcsLiving::FCityFile File;
	/** From the units of the file to the world, at the ship's turn around the earth. */
	double Stretch = 1.0;
	FVector2D Offset = FVector2D::ZeroVector;
};

/** Walls or roofs on their way into the level. */
struct FBcsShellMesh
{
	TArray<FVector> Points;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	TArray<FVector2D> Uv;
	TArray<FVector2D> Info;
	TArray<FVector2D> Part;
	TArray<FVector2D> Panel;
	TArray<FLinearColor> Data;
	/** Whose roof material it wears, -1: the material of the city. */
	int32 Kit = -1;
};

/** What the background has made of a tile, far away or in detail. */
struct FBcsCityPlan
{
	/** What the numbers in Real.Houses mean. */
	TSharedPtr<std::vector<BcsLiving::FRealHouse>> Houses;
	BcsLiving::FRealPlan Real;
	TArray<FBcsShellMesh> Shells;
	/** Modules by mesh. */
	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> Data;
};

/** A piece of a city while it is being built and afterwards. */
struct FBcsCityTile
{
	enum class EStage : uint8
	{
		Sample,
		Plan,
		Done
	};
	enum class EDetail : uint8
	{
		None,
		Plan,
		Spawn,
		Done
	};
	TSharedPtr<FBcsCity> City;
	/** In the file, -1 in a made up city. */
	int32 Index = 0;
	int32 North = 0;
	int32 East = 0;
	/** Too far away for single houses, only in a made up city. */
	bool bCoarse = false;
	/** How often the ground of its districts was not known. */
	int32 Tries = 0;
	uint64 Key = 0;
	/** Its corner in the world. */
	FVector Corner = FVector::ZeroVector;
	EStage Stage = EStage::Sample;
	EDetail Detail = EDetail::None;
	int32 Cursor = 0;
	double NextCheck = 0.0;
	/** Something else stands here now, or the ground has changed. */
	bool bRenew = false;
	TSharedPtr<BcsLiving::FGroundGrid> Grid;
	TSharedPtr<std::vector<BcsLiving::FRealHouse>> Houses;
	TFuture<TSharedPtr<std::vector<BcsLiving::FRealHouse>>> Reading;
	/** Blocks and streets of a made up city, those of the next plan are filled in the background. */
	TSharedPtr<std::vector<BcsLiving::FBlockGround>> Blocks;
	TSharedPtr<std::vector<BcsLiving::FBlockGround>> NextBlocks;
	TFuture<TSharedPtr<FBcsCityPlan>> Work;
	TFuture<TSharedPtr<FBcsCityPlan>> DetailWork;
	TSharedPtr<FBcsCityPlan> Plan;
	TSharedPtr<FBcsCityPlan> DetailPlan;
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> Far;
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> Near;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Modules;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Models;
	TArray<FBcsPlacedModel> PlacedModels;
	int32 ModuleCount = 0;
	/** With bRenew: a block now keeps its single houses from far away, or no longer. */
	bool bReplan = false;
};

/** A boat that rides the waves. */
struct FBcsBoat
{
	TWeakObjectPtr<UStaticMeshComponent> Mesh;
	uint64 Town = 0;
	FVector Location = FVector::ZeroVector;
	double Yaw = 0.0;
	double HalfLength = 500.0;
	double HalfWidth = 180.0;
};

/** Towns, villages, harbours and boats. Builds them when the ship comes near. Switched off, the land is empty and forests grow there. */
UCLASS(ClassGroup=(BCS))
class BCSLIVINGWORLD_API UBcsLivingTowns : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	/** Towns are built when they are this near. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns", meta=(DisplayName="Bauen ab Entfernung", ToolTip="So nah muss ein Ort dem Schiff sein, damit er gebaut wird. Weiter kostet mehr Leistung.\n\nÄndert sich mit: Wie früh ein Ort am Horizont auftaucht; Wie viele Orte gleichzeitig stehen\nBleibt gleich: Größe und Aussehen der Orte; Wälder", ClampMin="2", ClampMax="15", UIMin="2", UIMax="15"))
	double TownRange = 9.0;

	/** Times the people of every place. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns", meta=(DisplayName="Größe der Orte", ToolTip="Vervielfacht die Einwohner jedes Ortes. Danach richten sich Länge, Tiefe, Hafen und Hochhäuser.\n\nÄndert sich mit: Zahl der Häuser; Länge am Ufer und Tiefe ins Land; Hafen, Kräne und Hochhäuser\nBleibt gleich: Größe eines Hauses; Lage und Baustil", ClampMin="0.3", ClampMax="3", UIMin="0.3", UIMax="3"))
	double TownSize = 1.0;

	/** How often a village without a name stands at the coast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns", meta=(DisplayName="Dörfer dazwischen", ToolTip="Wie oft zwischen den echten Orten ein Dorf ohne Namen an der Küste steht.\n\nÄndert sich mit: Zahl der Dörfer an der Küste\nBleibt gleich: Die 7.342 echten Orte", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double HamletAmount = 1.0;

	/** How many windows are lit at night. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns", meta=(DisplayName="Licht in den Fenstern", ToolTip="Wie viele Fenster bei Nacht leuchten. Spät am Abend werden es von selbst weniger.\n\nÄndert sich mit: Zahl der hellen Fenster in der Nacht\nBleibt gleich: Helligkeit eines Fensters; Aussehen bei Tag", ClampMin="0", ClampMax="1.5", UIMin="0", UIMax="1.5"))
	double WindowLight = 1.0;

	/** At most this many boats lie in all harbours together. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Boote höchstens", ToolTip="So viele Boote liegen höchstens in allen Häfen zusammen. Jedes schwimmt einzeln auf den Wellen und kostet Leistung.\n\nÄndert sich mit: Boote an Kai und Stegen\nBleibt gleich: Häuser, Kräne und Stege", ClampMin="0", ClampMax="120", UIMin="0", UIMax="120"))
	double MostBoats = 60.0;

	/** The water at a quay and on the way there is at least this deep. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Wassertiefe im Hafen", ToolTip="So tief ist das Wasser am Kai und auf dem Weg ins offene Meer mindestens. Braucht das Schiff mehr, wird es von selbst tiefer. 0 lässt den Meeresboden, wie er ist.\n\nÄndert sich mit: Meeresboden vor dem Kai und in der Zufahrt\nBleibt gleich: Land, Kai und Häuser; Meeresboden überall sonst", ClampMin="0", ClampMax="25", UIMin="0", UIMax="25"))
	double HarbourDepth = 12.0;

	/** In m. In a stepped row every house stands this much further ahead than the one on its left. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Versatz der Reihenhäuser", ToolTip="So weit steht in einer versetzten Reihe jedes Haus vor dem links daneben, immer in dieselbe Richtung wie bei einer Treppe. Nach fünf Häusern beginnt die Reihe neu. Unter 0 geht es andersherum, 0 stellt alle in eine Linie. Eigene Bausätze bringen ihren Versatz selbst mit.\n\nÄndert sich mit: Lage der Häuser in geschlossenen Reihen\nBleibt gleich: Freistehende Häuser; Straßenblöcke großer Städte", ClampMin="-3", ClampMax="3", UIMin="-3", UIMax="3"))
	double RowStep = 1.0;

	/** How many of the closed rows are stepped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Anteil versetzter Reihen", ToolTip="Wie viele der geschlossenen Reihen versetzt stehen. Die anderen stehen in einer Linie.\n\nÄndert sich mit: Zahl der versetzten Reihen\nBleibt gleich: Wie weit ein Haus vorsteht; Eigene Bausätze", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1"))
	double RowStepShare = 0.35;

	/** Streets and blocks in places with 100,000 people and more. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Große Städte mit Straßen", ToolTip="Baut Städte ab 100.000 Einwohnern aus Vierteln mit Straßen und Blöcken, bis weit ins Land. Ohne stehen dort nur Reihen am Ufer.\n\nÄndert sich mit: Häuser und Straßen in großen Städten; Leistung in der Nähe großer Städte\nBleibt gleich: Kleine Orte und Dörfer; Hafen, Kai und Boote"))
	bool bCityBlocks = true;

	/** Single real houses where the plugin knows them, e.g. in Hamburg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Einzelne echte Häuser", ToolTip="Stellt bekannte Gebäude und Häuser mit eigenem Modell an ihren echten Platz, zurzeit in Hamburg. Alles andere bleibt erfunden.\n\nÄndert sich mit: Bekannte Gebäude in Hamburg; Eigene Modelle für echte Häuser\nBleibt gleich: Erfundene Häuser rundherum; Alle anderen Orte"))
	bool bRealHouses = true;

	/** All real houses instead of made up ones, e.g. to choose one that an own model replaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Alle echten Häuser", ToolTip="Zeigt alle echten Häuser statt der erfundenen, zurzeit 150.898 in Hamburg. Praktisch, um eines auszusuchen und durch ein eigenes Modell zu ersetzen.\n\nÄndert sich mit: Alle Häuser in Hamburg: erfunden oder echt\nBleibt gleich: Alle anderen Orte; Hafen, Kai und Boote"))
	bool bAllRealHouses = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Große Städte bis", ToolTip="So weit um das Schiff stehen die Häuser großer Städte. Weiter kostet Speicher und Leistung.\n\nÄndert sich mit: Wie weit die Stadt am Horizont reicht\nBleibt gleich: Aussehen der Häuser; Kleine Orte und Dörfer", ClampMin="1", ClampMax="12", UIMin="1", UIMax="12"))
	double RealHouseRange = 5.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Module in großen Städten bis", ToolTip="So nah an der Kamera bekommen Häuser in großen Städten richtige Fenster, Türen und deine Module. Weiter weg sind die Fenster nur gemalt.\n\nÄndert sich mit: Ab wann Module zu sehen sind; Zahl der Bauteile und damit die Leistung\nBleibt gleich: Grundriss, Höhe und Dach; Eigene Modelle für einzelne Häuser, die stehen immer", ClampMin="0", ClampMax="1500", UIMin="0", UIMax="1500"))
	double RealHouseDetail = 350.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Towns|Details", meta=(DisplayName="Höhe der echten Häuser", ToolTip="Vervielfacht die echte Höhe. Die Spielwelt ist in Hamburg 1,68-mal so breit wie die Erde, die Höhen sind echt. Mit 1,7 stimmen die Verhältnisse wieder.\n\nÄndert sich mit: Höhe und Zahl der Stockwerke\nBleibt gleich: Grundriss und Lage; Eigene Modelle für einzelne Häuser", ClampMin="0.5", ClampMax="3", UIMin="0.5", UIMax="3"))
	double RealHouseHeight = 1.0;

	/** Own models instead of single houses, by the name from bcs.Towns.Which. Comes before the assets below /Game/BuildingKits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Towns|Parts", meta=(DisplayName="Eigene Häuser"))
	TMap<FName, FBcsOwnHouse> OwnHouses;

	/** Puts an own model in the place of a house, at once and until the game ends. */
	UFUNCTION(BlueprintCallable, Category="Towns|Parts")
	void SetOwnHouse(FName Building, const FBcsOwnHouse& House);

	/** The usual house comes back. */
	UFUNCTION(BlueprintCallable, Category="Towns|Parts")
	void RemoveOwnHouse(FName Building);

	/** The house at a place, real or made up, whatever its height. False: none stands there or it is not built yet. */
	UFUNCTION(BlueprintCallable, Category="Towns|Real houses")
	bool FindRealHouse(FVector Location, FBcsRealHouse& OutHouse) const;

	/** The house that a line from Start towards Direction meets first, real, made up or an own model, up to Range in cm. */
	UFUNCTION(BlueprintCallable, Category="Towns|Real houses")
	bool FindRealHouseAhead(FVector Start, FVector Direction, double Range, FBcsRealHouse& OutHouse) const;

	/** Own building modules: the name of a part without SM_LW_, e.g. North_Window, and the mesh that stands there instead. It keeps its own materials. bcs.Towns.Parts lists all names with their size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Towns|Parts", meta=(DisplayName="Eigene Teile"))
	TMap<FName, TObjectPtr<UStaticMesh>> OwnParts;

	/** Replaces a part of all houses and builds the towns again. No mesh: the built-in part comes back. */
	UFUNCTION(BlueprintCallable, Category="Towns|Parts")
	void SetOwnPart(FName Part, UStaticMesh* Mesh);

	/** Builds a town that stays known until RemoveTown is called with the same source. A second call with the source replaces it. */
	UFUNCTION(BlueprintCallable, Category="Towns|Orders")
	void BuildTown(FName Source, const FBcsTownOrder& Order);

	UFUNCTION(BlueprintCallable, Category="Towns|Orders")
	void RemoveTown(FName Source);

	/** Builds a single house that stays known until RemoveBuilding is called with the same source. Towns and trees make room. */
	UFUNCTION(BlueprintCallable, Category="Towns|Orders")
	void PlaceBuilding(FName Source, const FBcsBuildingOrder& Order);

	UFUNCTION(BlueprintCallable, Category="Towns|Orders")
	void RemoveBuilding(FName Source);

	/** Half of the ground this order needs in cm, X into the depth and Y along the front. Ask before looking for a plot. */
	UFUNCTION(BlueprintCallable, Category="Towns|Orders")
	FVector2D GetBuildingHalfSize(FName Source, const FBcsBuildingOrder& Order);

	/** Own building kits that were found below /Game/BuildingKits. */
	UFUNCTION(BlueprintCallable, Category="Towns|Parts")
	TArray<UBcsBuildingKit*> GetBuildingKits();

	/** Reads the kits once more and builds the towns again. */
	UFUNCTION(BlueprintCallable, Category="Towns|Parts")
	void ReloadBuildingKits();

	/** Neither houses nor trees in this circle in cm, e.g. for a base that the player builds. Lasts until ReleaseArea is called with the same source. */
	UFUNCTION(BlueprintCallable, Category="Towns|Orders")
	void KeepFree(FName Source, FVector Location, double Radius);

	UFUNCTION(BlueprintCallable, Category="Towns|Orders")
	void ReleaseArea(FName Source);

	/** The same for many circles at once, X, Y and radius in cm. Replaces what this source kept free before. */
	void KeepAllFree(FName Source, const TArray<FVector>& Circles, bool bOnlyGround = false);

	/** Plans the towns around once more, e.g. because a quay came or went. They stay until the new plan is ready. */
	void RenewTowns(const FVector& Location, double Radius);

	/** The same only for towns with houses whose harbour lies in this circle. */
	void RenewTownsAt(const FVector& Location, double Radius);

	/** The nearest place of the list of settlements: how far it is in km on the ground, and how people build there. */
	double FindSettlement(double Latitude, double Longitude, int32& OutStyle) const;

	/** The own mesh that stands in for a part, none: the built-in one. */
	UStaticMesh* OwnPart(const FString& Name) const;

	/** FindBerth along the quay of one plan. Side: from the plan to this side of the world. */
	bool FindBerthAt(const BcsLiving::FTownPlan& Plan, const FVector& Side, const FVector& Near, double Heading, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const;

	/** Place for a ship of this size at the quay of the nearest port town, for the middle of the hull. Heading and OutYaw in degrees, lengths in cm. */
	UFUNCTION(BlueprintCallable, Category="Towns")
	bool FindBerth(FVector Near, double Heading, double Range, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const;

	UFUNCTION(BlueprintPure, Category="Towns")
	int32 GetHouseCount() const;

	UFUNCTION(BlueprintPure, Category="Towns")
	int32 GetTownCount() const;

	/** Every town near the ship and how far it is. */
	UFUNCTION(BlueprintCallable, Category="Towns")
	void LogTowns() const;

	/** The parts of the nearest town with number and size, as a guide for own modules. */
	UFUNCTION(BlueprintCallable, Category="Towns|Parts")
	void LogParts() const;

	/** Whether surfaces use the own textures from BuildingKits/Textures. Without them every surface is calculated. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Towns")
	void ShowOwnTextures(bool bShow);

	/** Writes to the log how many sets of own textures the houses can pick from. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Debug")
	void LogOwnTextures() const;

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	// Called by the living world
	void StartTowns();
	void ClearTowns();
	void UpdateTowns();
	void UpdateBoats(float DeltaSeconds);
	void UpdateLights();
	void LookSoon() { NextTowns = 0.0; }
	void DrawTownsDebug() const;

	// Real houses (BcsLivingRealHouses.cpp)
	void UpdateCities();
	void ClearCities();
	/** Whether trees have to leave a place to the real houses. Safe in the background. */
	TFunction<bool(double, double)> GetCityGround() const;
	/** Cities, houses and own models. */
	UFUNCTION(BlueprintCallable, Category="Towns|Real houses")
	void LogCities() const;
	/** For bcs.Towns.Which, Template, Replace and Restore: the house before the camera. */
	bool LogHouseAhead(FBcsRealHouse& OutHouse) const;
	/** True: the template is written. */
	bool WriteTemplate() const;
	/** For bcs.Towns.Replace without a model: the one that is selected in the Content Browser, otherwise the template for Blender. */
	void EditHouseAhead();
#if WITH_EDITOR
	/** Set by the editor module: the free camera after F8 (false: there is none), and the static mesh selected in the Content Browser. */
	static TFunction<bool(FVector&, FRotator&)> GetFreeCamera;
	static TFunction<UStaticMesh*()> GetSelectedMesh;
#endif
	void ReplaceHouseAhead(const FString& MeshPath, double Yaw, double Scale);
	void RestoreHouseAhead();
	/** For bcs.Towns.House: on the first land before the camera. */
	void PlaceTestBuilding(FName Source, FBcsBuildingOrder Order);

	// For the forests
	TArray<TSharedPtr<BcsLiving::FTownPlan>> GetPlans() const;
	/** Middle of every circle that is kept free, its radius in Z. */
	TArray<FVector> GetFreeAreas() const;

private:
	struct FNamedOrder
	{
		FName Source;
		FBcsTownOrder Order;
	};
	struct FNamedArea
	{
		FName Source;
		FVector Location = FVector::ZeroVector;
		double Radius = 0.0;
		/** Only the ground is taken, e.g. by another harbour: a town whose middle lies there still stands around it. */
		bool bOnlyGround = false;
	};
	struct FNamedBuilding
	{
		FName Source;
		FBcsBuildingOrder Order;
	};
	TArray<FNamedOrder> Orders;
	TArray<FNamedBuilding> BuildingOrders;
	TArray<FNamedArea> FreeAreas;
	TArray<FBcsSettlement> Settlements;
	TArray<TSharedPtr<FBcsTown>> Towns;
	TArray<FBcsBoat> Boats;
	double NextTowns = 0.0;
	/** The values the towns were built with. */
	FVector SeenValues = FVector::ZeroVector;
	FVector2D SeenRows = FVector2D::ZeroVector;
	double RebuildAt = 0.0;

	// Taken from the living world before every step
	FVector ShipLocation = FVector::ZeroVector;
	FVector CameraLocation = FVector::ZeroVector;
	double SeaLevel = 0.0;
	double WorldWidth = 0.0;
	double ShipLatitude = 0.0;
	double ShipLongitude = 0.0;
	BcsLiving::EBiome Biome = BcsLiving::EBiome::Atlantic;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BuildingMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBcsBuildingKit>> BuildingKits;
	/** Of the kits in BuildingKits, in the same order. */
	std::vector<BcsLiving::FKitRules> KitRules;
	bool bKitsRead = false;

	/** The houses of all cities on their own material: painted windows need more data than a module. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CityMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBcsOwnBuilding>> OwnBuildings;

	TArray<TSharedPtr<FBcsCity>> Cities;
	TArray<TSharedPtr<FBcsCityTile>> CityTiles;
	double NextCities = 0.0;
	double NextRoom = 0.0;
	/** The tile whose ground was compared last. */
	int32 NextLook = 0;
	/** Trees make room here soon. */
	FBox NewHouses = FBox(ForceInit);
	/** The switches the cities were built with. */
	int32 SeenCities = 0;
	uint64 LastCity = 0;
	/** Ground of single real houses and their own models, in cells of FTownPlan. */
	TSharedPtr<std::unordered_set<uint64>> SingleGround;
	/** Ground of own models in made up cities. There they may touch their neighbours. */
	TSharedPtr<std::vector<BcsLiving::FModelGround>> ModelGround;
	bool bSinglesFound = false;
	/** The values the tiles were built with. */
	double SeenRealHeight = 1.0;

	/** A place that is large enough for streets and blocks. */
	struct FWantedCity
	{
		FString Name;
		FVector Middle = FVector::ZeroVector;
		BcsLiving::FCityArea Area;
	};
	int32 GetCitySwitches() const { return (bRealHouses ? 1 : 0) | (bAllRealHouses ? 2 : 0) | (bCityBlocks ? 4 : 0); }
	double GetCityPeople(double Population) const;
	TArray<FWantedCity> FindBigPlaces(const FVector& Location, double Reach) const;
	void CollectMadeCities();
	bool IsMadeCity(double X, double Y) const;
	/** A file with real houses lies around the ship. */
	bool IsNearFile() const;
	/** The ground of all districts of a tile. False: some of it is not known yet. bGuess: then without. */
	bool ReadDistricts(FBcsCityTile& Tile, bool bGuess);
	TSharedPtr<BcsLiving::FCityPlanInput> MakePlanInput(const FBcsCityTile& Tile) const;
	/** Nearer than this in cm, every house of a made up city stands alone. */
	double GetFineRange() const { return FMath::Max(180000.0, RealHouseDetail * 130.0); }
	void ReadCityList(FBcsCity& City, const FString& File);
	void FindSingles();
	bool FindHousePlace(FName Building, FVector& OutPlace) const;
	bool IsWanted(const FBcsCity& City, int32 North, int32 East, int32 Index) const;
	void LoadCities();
	void PlaceCities();
	void CollectCityTiles();
	void StepCityTile(FBcsCityTile& Tile);
	void StepCityDetail(FBcsCityTile& Tile, bool bWanted);
	void ShowCityTile(FBcsCityTile& Tile);
	void TearDown(FBcsCityTile& Tile);
	void DropDetail(FBcsCityTile& Tile);
	TSharedPtr<BcsLiving::FRealInput> MakeCityInput(const FBcsCityTile& Tile) const;
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> AddShells(const FBcsCityTile& Tile, const FBcsCityPlan& Plan, bool bVisible);
	double GetTileDistance(const FBcsCityTile& Tile, const FVector& Location, bool bWithHeight) const;
	void RenewCities(const FVector& Location, double Radius);
	/** Whether a town has put something where real houses stand. */
	void MakeRoomFor(const BcsLiving::FTownPlan& Town);
	bool IsRealCity(double X, double Y) const;
	/** Tells towns in the background where real houses stand. */
	TFunction<bool(double, double)> GetCityArea() const;
	void FillHouse(const FBcsCityTile& Tile, const BcsLiving::FPlacedHouse& Placed, FBcsRealHouse& OutHouse) const;
	void FillHouse(const FBcsTown& Town, const BcsLiving::FTownHouse& Known, FBcsRealHouse& OutHouse) const;
	/** The same as FindRealHouse, but far away the houses of a street are still one. OutTile: such a tile. */
	bool FindHouseAt(const FVector& Location, FBcsRealHouse& OutHouse, const FBcsCityTile*& OutTile) const;
	/** From far away a side of a block is one house. Puts the single one at this place into OutHouse. */
	void FindSingleHouse(const FBcsCityTile& Tile, const FVector& Location, FBcsRealHouse& OutHouse) const;
	/** The single houses of a tile of a made up city, also where it is far away. */
	TSharedPtr<std::vector<BcsLiving::FRealHouse>> PlanSingleHouses(const FBcsCityTile& Tile) const;
	/** The house nearest to the line, for looks that go just past one. */
	bool FindHouseBeside(const FVector& Start, const FVector& Direction, double Range, FBcsRealHouse& OutHouse) const;
	bool FindHouseByName(FName Building, FBcsRealHouse& OutHouse) const;
	/** The house once more as it was before it was replaced, for the template. Metres around its middle. */
	FString DescribeShape(const FBcsRealHouse& House) const;
	/** Own models that stand in this town, by the place they stand for. */
	struct FTownModel
	{
		FName Building;
		FVector2D Place = FVector2D::ZeroVector;
		FBcsOwnHouse House;
	};
	TArray<FTownModel> CollectTownModels(const FBcsTown& Town) const;
	static FString GetTownPrefix(const FBcsTown& Town);
	static FName GetTownHouseName(const FBcsTown& Town, const BcsLiving::FTownHouse& Known);
	/** Whether the name belongs to a house of this town, and where that stands. */
	static bool ReadTownHouseName(const FBcsTown& Town, FName Building, FVector2D& OutPlace);
	/** Tiles and towns where this house stands or has stood are built once more. */
	void RenewHouse(FName Building, const TArray<FName>& Others);
	/** Own models by the name of the house as the tile has it. */
	TMap<FName, FBcsOwnHouse> CollectOwnHouses(const FBcsCityTile& Tile) const;
	void CollectFreeAreas(std::vector<BcsLiving::FFreeArea>& OutAreas, FName Except = FName());

	void LookAround();
	void ReadBuildingKits();
	UBcsBuildingKit* FindKit(FName Name) const;
	/** Turns the wishes of an order into a house, and OutKit into the kit it is built from (nullptr: built-in parts). */
	BcsLiving::FBuildingInput MakeBuilding(FName Source, const FBcsBuildingOrder& Order, UBcsBuildingKit*& OutKit);
	/** False: the ground there is not known yet. */
	bool PlanBuilding(FBcsTown& Town);
	/** Sorts the parts of a finished plan by mesh. */
	void PrepareSpawn(FBcsTown& Town);
	/** Radius in cm around the middle of a single house. */
	static double GetBuildingRadius(const BcsLiving::FBuildingInput& House, const UBcsBuildingKit* Kit);
	void LoadSettlements();
	void CollectTowns();
	void StepTown(FBcsTown& Town);
	bool FindTownShore(const FVector& Start, FVector& OutShore) const;
	/** Finer land has moved the coast since the plan was made: the harbour belongs somewhere else, or there is room for one only now. */
	bool HasTownCoastChanged(const FBcsTown& Town) const;
	void SpawnTown(FBcsTown& Town);
	void TearDown(FBcsTown& Town);
	/** Tells the world system where the harbour needs deep water. */
	void DigHarbour(FBcsTown& Town);
	/** In cm: the value of the system, more if the ship needs it. 0: the sea stays as it is. */
	double GetNeededDepth() const;
	/** Plans towns and forests around a place once more. */
	void RenewAround(const FVector& Location, double Radius);
	bool IsKeptFree(double X, double Y) const;

public:
	/** The own model for a structure like SM_LW_CraneBig, nullptr: the built-in one. Place: name of the town or zone, X and Y: where it stands, always the same choice there. */
	UStaticMesh* FindStructure(const FString& Name, int32 Style, const FString& Place, double X, double Y) const;
	/** Own things for the quay of a harbour or dock that stand in for no built-in model. Always in the same order. */
	std::vector<BcsLiving::FDockExtra> FindHarbourExtras(int32 Style, const FString& Place) const;
	/** Which of these structures get which own model, by their index. nullptr: the built-in one. */
	TMap<UStaticMesh*, TArray<int32>> SplitStructures(const FString& Name, int32 Style, const FString& Place, const TArray<FTransform>& Transforms) const;
};
