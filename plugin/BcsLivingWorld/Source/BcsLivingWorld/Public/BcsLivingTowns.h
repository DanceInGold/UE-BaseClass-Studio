#pragma once

#include "Async/Future.h"
#include "BcsBuildingKit.h"
#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "Templates/SharedPointer.h"
#include "TownPlanner.h"
#include "BcsLivingTowns.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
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
	TSharedPtr<BcsLiving::FGroundGrid> Grid;
	TFuture<TSharedPtr<BcsLiving::FTownPlan>> Work;
	TSharedPtr<BcsLiving::FTownPlan> Result;
	/** Transforms and custom data by mesh, on their way into the level. */
	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> Data;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> OldMeshes;
	/** Ground heights at some places, to notice when finer land arrives. */
	TArray<FVector> Checks;
	/** What the world system knows the deep water of this harbour by. */
	TArray<FName> DeepWater;
	double NextCheck = 0.0;
	/** Set for a single house. */
	TSharedPtr<BcsLiving::FBuildingInput> Building;
	FName BuildingKit;
	/** Somebody has kept a place free or given it back, so the plan is made once more. */
	bool bRenew = false;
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
	bool bKitsRead = false;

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
	void SpawnTown(FBcsTown& Town);
	void TearDown(FBcsTown& Town);
	/** Tells the world system where the harbour needs deep water. */
	void DigHarbour(FBcsTown& Town);
	/** In cm: the value of the system, more if the ship needs it. 0: the sea stays as it is. */
	double GetNeededDepth() const;
	/** Plans towns and forests around a place once more. */
	void RenewAround(const FVector& Location, double Radius);
	bool IsKeptFree(double X, double Y) const;
	UStaticMesh* OwnPart(const FString& Name) const;
};
