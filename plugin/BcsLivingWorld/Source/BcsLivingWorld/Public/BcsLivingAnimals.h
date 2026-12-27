#pragma once

#include "BcsLivingEffect.h"
#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "BcsLivingAnimals.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

struct FBcsBird
{
	double Radius = 3000.0;
	double Height = 2000.0;
	double Speed = 0.3;
	double Phase = 0.0;
	double Wobble = 0.0;
	double Scale = 1.0;
	int32 Side = 1;
};

struct FBcsFlock
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
	TArray<FBcsBird> Birds;
	double Age = 0.0;
	double Until = 0.0;
	double WingTime = 1.0;
	double Glide = 0.5;
};

struct FBcsSeaAnimal
{
	/** Relative to the group: along its course and across. */
	FVector2D Offset = FVector2D::ZeroVector;
	double Phase = 0.0;
	double Scale = 1.0;
	double LastHeight = 0.0;
};

/** A family of dolphins or a whale. */
struct FBcsPod
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
	TArray<FBcsSeaAnimal> Animals;
	bool bWhale = false;
	bool bBreach = false;
	FVector Location = FVector::ZeroVector;
	double Yaw = 0.0;
	double Speed = 400.0;
	double Age = 0.0;
	double Duration = 90.0;
	int32 Blows = 0;
};

/** Birds, dolphins and whales that visit the ship. Switched off, they are gone at once. */
UCLASS(ClassGroup=(BCS))
class BCSLIVINGWORLD_API UBcsLivingAnimals : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	UBcsLivingAnimals();

	/** Off: animals come only by command. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animals", meta=(DisplayName="Kommen von selbst", ToolTip="Aus: Tiere kommen nur noch auf Befehl oder aus einem Blueprint.\n\nÄndert sich mit: Besuche ohne Befehl\nBleibt gleich: Tiere, die schon da sind; CallBirds, CallDolphins und CallWhale"))
	bool bAnimalsVisit = true;

	/** How often animals come. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animals", meta=(DisplayName="Wie oft Tiere kommen", ToolTip="Teilt die Pause zwischen zwei Besuchen. Bei 2 kommen Tiere doppelt so oft.\n\nÄndert sich mit: Pause bis zu den nächsten Vögeln, Delfinen oder Walen\nBleibt gleich: Wie lange sie bleiben; Wie viele es sind", ClampMin="0.2", ClampMax="5", UIMin="0.2", UIMax="5", EditCondition="bAnimalsVisit"))
	double VisitRate = 1.0;

	/** Times the birds of a flock. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animals", meta=(DisplayName="Größe der Schwärme", ToolTip="Vervielfacht die Zahl der Vögel in einem Schwarm.\n\nÄndert sich mit: Vögel am Schiff\nBleibt gleich: Wie oft sie kommen; Delfine und Wale", ClampMin="0", ClampMax="3", UIMin="0", UIMax="3"))
	double BirdAmount = 1.0;

	/** Times the dolphins of a family. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animals|Details", meta=(DisplayName="Größe der Delfinfamilie", ToolTip="Vervielfacht die Zahl der Delfine in einer Familie.\n\nÄndert sich mit: Delfine neben dem Schiff\nBleibt gleich: Größe eines Delfins; Wale kommen immer allein", ClampMin="0.4", ClampMax="2", UIMin="0.4", UIMax="2"))
	double PodSize = 1.0;

	/** How often a whale comes on the open sea instead of dolphins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animals|Details", meta=(DisplayName="Anteil der Wale", ToolTip="Wie oft auf offener See ein Wal statt einer Delfinfamilie kommt.\n\nÄndert sich mit: Wal oder Delfine beim nächsten Besuch\nBleibt gleich: Wie oft überhaupt Tiere kommen", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1"))
	double WhaleShare = 0.35;

	/** Splash of a jump and the breath of a whale. The actor stands on the water, its scale is the width of the splash. The built-in one can be the parent of a Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animals|Effects", meta=(DisplayName="Gischt und Blas"))
	FBcsLivingEffect SplashEffect;

	UFUNCTION(BlueprintCallable, Category="Animals")
	void CallBirds();

	UFUNCTION(BlueprintCallable, Category="Animals")
	void CallDolphins();

	UFUNCTION(BlueprintCallable, Category="Animals")
	void CallWhale(bool bWithBreach = false);

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	// Called by the living world
	void StartAnimals();
	void ClearAnimals();
	void UpdateAnimals(float DeltaSeconds);
	/** After a jump over the map: the animals of the old place are gone, the next ones come soon. */
	void ForgetPlace();
	void DrawAnimalsDebug() const;

private:
	TArray<FBcsFlock> Flocks;
	TArray<FBcsPod> Pods;
	double NextBirds = 12.0;
	double NextPod = 45.0;

	// Taken from the living world before every step
	FVector ShipLocation = FVector::ZeroVector;
	FVector ShipVelocity = FVector::ZeroVector;
	FRotator CameraRotation = FRotator::ZeroRotator;
	double ShipHalfLength = 1500.0;
	double ShipHalfWidth = 400.0;
	double SeaLevel = 0.0;
	double ShipLatitude = 0.0;
	BcsLiving::EBiome Biome = BcsLiving::EBiome::Atlantic;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AnimalMaterial;

	void LookAround();
	void UpdateFlocks(float DeltaSeconds);
	void UpdatePods(float DeltaSeconds);
	void AddFlock(const FString& MeshName, int32 Usual, double WingTime, double Glide, double Low, double High, double Wide);
	void AddSplash(const FVector& Location, double Size, double Height, double Duration, double Kind);
	bool FindOpenWater(double Distance, FVector& OutLocation) const;
};
