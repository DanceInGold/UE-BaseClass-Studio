#pragma once

#include "Async/Future.h"
#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"
#include "TownPlanner.h"
#include "UObject/ObjectKey.h"
#include "BcsLivingForests.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

/** Plants on one piece of land of the world system. */
struct FBcsForestPatch
{
	TWeakObjectPtr<UProceduralMeshComponent> Source;
	FVector Corner = FVector::ZeroVector;
	/** -1 as long as nothing stands there. */
	int32 Tier = -1;
	int32 WantedTier = -1;
	int32 Revision = 0;
	bool bGrass = false;
	/** When the land disappeared. */
	double GoneSince = -1.0;
	int32 PlantCount = 0;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	TFuture<TSharedPtr<BcsLiving::FScatterResult>> Work;
	bool bWorking = false;
};

/** Trees, bushes and grass on the land around the ship. Switched off, the land is bare. */
UCLASS(ClassGroup=(BCS))
class BCSLIVINGWORLD_API UBcsLivingForests : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	/** Trees stand this far around the ship. Beyond about a third of it, one model stands for a whole grove. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forests", meta=(DisplayName="Wald bis Entfernung", ToolTip="So weit um das Schiff stehen Bäume. Weiter kostet mehr Leistung.\n\nÄndert sich mit: Ab wann eine Küste bewaldet aussieht; Wie weit einzelne Bäume statt ganzer Haine stehen\nBleibt gleich: Dichte und Größe der Bäume; Gras", ClampMin="1", ClampMax="20", UIMin="1", UIMax="20"))
	double ForestRange = 10.0;

	/** How close plants stand to each other. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forests", meta=(DisplayName="Dichte", ToolTip="Wie eng Bäume, Büsche und Gras stehen. Höher kostet mehr Leistung.\n\nÄndert sich mit: Abstand zwischen den Pflanzen\nBleibt gleich: Wo Wald ist und wo Wiese; Größe der Bäume", ClampMin="0.25", ClampMax="2", UIMin="0.25", UIMax="2"))
	double PlantDensity = 1.0;

	/** How much of the land is forest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forests", meta=(DisplayName="Waldanteil", ToolTip="Wie viel vom Land Wald ist. 0 lässt nur Büsche und Gras, 2 schließt fast alle Lichtungen.\n\nÄndert sich mit: Größe der Wälder und Lichtungen\nBleibt gleich: Abstand der Bäume im Wald; Fels, Schnee und Baumgrenze bleiben frei", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double ForestAmount = 1.0;

	/** Times the size of all trees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forests", meta=(DisplayName="Größe der Bäume", ToolTip="Vervielfacht die Höhe aller Bäume.\n\nÄndert sich mit: Höhe und Breite der Bäume\nBleibt gleich: Zahl und Platz der Bäume; Büsche und Gras", ClampMin="0.5", ClampMax="1.5", UIMin="0.5", UIMax="1.5"))
	double TreeSize = 1.0;

	/** Grass and reed stand this far around the ship. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forests|Details", meta=(DisplayName="Gras bis Entfernung", ToolTip="So weit um das Schiff stehen Gras, Schilf und Steine.\n\nÄndert sich mit: Wiesen dicht am Ufer\nBleibt gleich: Bäume und Büsche", ClampMin="0", ClampMax="1000", UIMin="0", UIMax="1000"))
	double GrassRange = 450.0;

	/** How strongly leaves turn in autumn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forests|Details", meta=(DisplayName="Herbstfarben", ToolTip="Wie stark sich Laub im Herbst färbt.\n\nÄndert sich mit: Farbe der Laubbäume von Mitte September bis Dezember\nBleibt gleich: Nadelbäume und Palmen; Die anderen Jahreszeiten", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1"))
	double AutumnColors = 1.0;

	/** Plants everything again. The old trees stay until the new ones are ready. */
	UFUNCTION(BlueprintCallable, Category="Forests")
	void Replant();

	UFUNCTION(BlueprintPure, Category="Forests")
	int32 GetPlantCount() const;

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	// Called by the living world
	void StartForests();
	void ClearForests();
	void UpdateForests();
	void UpdateSeason();
	void LookSoon() { NextForest = 0.0; }
	void DrawForestsDebug() const;

	/** Plants again around a place in cm, because something was built or cleared there. */
	void MakeRoom(const FVector& Location, double Reach);

private:
	TMap<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch> Forests;
	double NextForest = 0.0;
	/** The values the forests were planted with. */
	FVector4 SeenValues = FVector4(0.0, 0.0, 0.0, 0.0);
	double ReplantAt = 0.0;
	double AutumnNow = 0.0;

	// Taken from the living world before every step
	FVector ShipLocation = FVector::ZeroVector;
	double WorldWidth = 0.0;
	double ShipLatitude = 0.0;
	double ShipLongitude = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlantMaterial;

	void LookAround();
	void StartForest(FBcsForestPatch& Patch, UProceduralMeshComponent* Source, int32 Tier, bool bGrass);
	bool FinishForest(FBcsForestPatch& Patch);
};
