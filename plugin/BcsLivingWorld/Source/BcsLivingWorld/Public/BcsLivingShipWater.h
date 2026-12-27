#pragma once

#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "BcsLivingShipWater.generated.h"

class AActor;
class UBcsLivingSea;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UNiagaraComponent;
class UTexture2D;
class UTextureRenderTarget2D;

/** The own ship as the living world sees it. */
struct FBcsShipView
{
	TWeakObjectPtr<AActor> Ship;
	FVector Location = FVector::ZeroVector;
	/** cm/s, smoothed. A jump over the map is no speed. */
	FVector Velocity = FVector::ZeroVector;
	/** Of the box around it, cm. */
	double HalfLength = 1500.0;
	double HalfWidth = 400.0;
};

/** The measured hull at the water, for materials that include hull.hlsl and for everything that starts at the hull, e.g. a wave at the bow. */
struct FBcsHullView
{
	/** False until the hull is measured, then nothing below counts. */
	bool bReady = false;
	/** Half widths for 128 places along the ship and 32 heights, see hull.hlsl. */
	UTexture2D* Shape = nullptr;
	/** HullSpan of hull.hlsl. */
	FLinearColor Span = FLinearColor(0.f, 0.f, 0.f, 0.f);
	/** Ends of the ship at the water and height of the water, in cm in the space of the ship. */
	double Stern = 0.0;
	double Bow = 0.0;
	double Water = 0.0;
};

/** What another system adds to the water at the bow, left and right on their own, e.g. where the bow hits a wave. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsBowPush
{
	GENERATED_BODY()

	/** The bow pushes the water up by this much more, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(ClampMin="0", ClampMax="300", Units="cm"))
	double RiseLeft = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(ClampMin="0", ClampMax="300", Units="cm"))
	double RiseRight = 0.0;

	/** New foam at the bow: 0 only what the speed makes, 1 closed white. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(ClampMin="0", ClampMax="1"))
	double FoamLeft = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(ClampMin="0", ClampMax="1"))
	double FoamRight = 0.0;
};

/** Foam on the water, drawn from one picture into the next. It lies still and follows the ship only in whole cells. */
USTRUCT()
struct FBcsFoamPicture
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Now;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Next;
	/** Edge of the square in cm. */
	double Side = 0.0;
	FVector2D Center = FVector2D::ZeroVector;
	/** Seconds until all foam is gone. */
	double Left = 0.0;
	bool bEmpty = true;
};

/** What the own ship does to the water: waves at the bow and behind the stern, foam at the hull, the trail, and the current of FluidNinja LIVE. */
UCLASS(ClassGroup=(BCS), meta=(DisplayName="Schiff im Wasser"))
class BCSLIVINGWORLD_API UBcsLivingShipWater : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(DisplayName="Schiffswellen", ToolTip="Wie hoch sich das Wasser am Bug und in den Wellen hinter dem Schiff aufrichtet. Mehr Fahrt macht sie zusätzlich höher.\n\nÄndert sich mit: Hohe Bugwellen brechen und werden weiß\nBleibt gleich: Wellen vom Wind (Meer); Wie dein Schiff schwimmt, die Wellen sind nur zu sehen", ClampMin="0", ClampMax="3", UIMin="0", UIMax="3"))
	double WakeStrength = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(DisplayName="Schaum am Rumpf", ToolTip="Weißes Wasser, das der Bug zur Seite wirft. Es liegt neben dem Rumpf und ist nach etwa 10 Sekunden weg.\n\nÄndert sich mit: Der weiße Rand direkt am Rumpf\nBleibt gleich: Schaumspur hinter dem Heck; Schaumkronen auf den Wellen (Meer)", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double ShipFoam = 0.1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(DisplayName="Schaumspur", ToolTip="Das weiße Band, das die Schrauben hinter dem Heck lassen.\n\nÄndert sich mit: Nur wie dicht die Spur ist\nBleibt gleich: Wie lang sie ist (Dauer der Spur); Schaum am Rumpf", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double TrailFoam = 2.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater", meta=(DisplayName="Dauer der Spur", ToolTip="So lange ist die Spur bei ruhigem Meer zu sehen. Je schneller das Schiff, desto länger wird sie dadurch.\n\nÄndert sich mit: Länge der Spur\nBleibt gleich: Wie dicht sie am Heck ist; Schaum am Rumpf", ClampMin="5", ClampMax="300", UIMin="5", UIMax="300"))
	double TrailTime = 80.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater|Details", meta=(DisplayName="Wellentäler", ToolTip="Wie tief das Wasser neben dem Rumpf, hinter dem Heck und zwischen den Schiffswellen absinkt. Bei 0 sinkt es nie unter seinen Spiegel.\n\nÄndert sich mit: Nur die Täler der Schiffswellen\nBleibt gleich: Höhe der Kämme (Schiffswellen); Wellen vom Wind (Meer)", ClampMin="0", ClampMax="3", UIMin="0", UIMax="3"))
	double WakeDepth = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater|Details", meta=(DisplayName="Meer zerreißt den Schaum", ToolTip="Wie stark Wellen, Wind und Regen Löcher in den Schaum reißen. 0 heißt immer wie bei ruhigem Meer.\n\nÄndert sich mit: Löcher und Fäden in Spur und Rumpfschaum; Bei rauer See ist die Spur kürzer\nBleibt gleich: Wie viel neuer Schaum entsteht; Die Wellen selbst", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double FoamTearing = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater|Details", meta=(DisplayName="Strömung mit FluidNinja", ToolTip="Benutzt FluidNinja LIVE, wenn es im Projekt liegt. Das Wasser am Rumpf wird unruhig, und Nebel weicht dem Schiff aus.\n\nÄndert sich mit: Kleine Wellen und Wirbel nah am Schiff; Nebelschwaden auf dem Wasser; Kostet Zeit auf der Grafikkarte\nBleibt gleich: Schiffswellen und Schaum, die laufen auch ohne; Dichter Regen von FluidNinja (Wetter)"))
	bool bUseFluidNinja = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater|Details", meta=(DisplayName="Stärke der Strömung", ToolTip="Wie deutlich die Strömung von FluidNinja am Wasser zu sehen ist.\n\nÄndert sich mit: Unruhe am Rumpf; Wie weit Nebel zur Seite geschoben wird\nBleibt gleich: Schiffswellen und Schaum", ClampMin="0", ClampMax="3", UIMin="0", UIMax="3"))
	double SimulationStrength = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater|Details", meta=(DisplayName="Größe der Strömung", ToolTip="Kantenlänge des Wassers, das FluidNinja rechnet. 0 heißt passend zum Schiff. Gilt ab dem nächsten Start der Simulation.\n\nÄndert sich mit: Größer reicht weiter, wird aber gröber\nBleibt gleich: Schiffswellen und Schaum", ClampMin="0", ClampMax="1000", UIMin="0", UIMax="1000"))
	double SimulationSize = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ShipWater|Details", meta=(DisplayName="Feinheit der Strömung", ToolTip="Zellen je Kante. 0 heißt nach der Qualitätsstufe, 768 bis 2048. Gilt ab dem nächsten Start der Simulation.\n\nÄndert sich mit: Mehr ist feiner und kostet mehr Zeit auf der Grafikkarte\nBleibt gleich: Schiffswellen und Schaum", ClampMin="0", ClampMax="4096", UIMin="0", UIMax="4096"))
	double SimulationResolution = 0.0;

	/** Adds water and foam at the bow until the same source sets something else or ClearBowPush. The largest value of all sources counts, for each side. */
	UFUNCTION(BlueprintCallable, Category="ShipWater|Bow")
	void SetBowPush(FName Source, const FBcsBowPush& Push);

	UFUNCTION(BlueprintCallable, Category="ShipWater|Bow")
	void ClearBowPush(FName Source);

	/** All sources together. */
	UFUNCTION(BlueprintPure, Category="ShipWater|Bow")
	FBcsBowPush GetBowPush() const;

	/** Speed of the ship over the water in m/s. */
	UFUNCTION(BlueprintPure, Category="ShipWater")
	double GetShipSpeed() const { return ShipVelocity.Size2D() / 100.0; }

	/** Writes how the hull at the water was found, and draws it for some seconds. */
	UFUNCTION(BlueprintCallable, Category="ShipWater")
	void LogHull(bool bDraw) const;

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	/** For systems that start at the hull or at the ship. Valid from the first frame on. */
	FBcsHullView GetHull() const;
	/** Half widths to the right and to the left at the water in cm, 0 where there is no hull. X: cm in front of the ship. */
	FVector2D GetHullWidths(double X) const;
	/** How high the side of the ship leans outward here, in cm above the water: about up to the deck. 0 where it stands upright, then nobody knows. */
	double GetHullTop(double X) const;
	/** Tells a material with SimFlow, SimPlace and SimPush how the current moves things on the water. */
	void DrawFlow(UMaterialInstanceDynamic& Material) const;

	// Called by the living world
	void StartShipWater();
	void StopShipWater();
	/** Takes over ship, water and quality of this frame. Has to come before all others. */
	void LookAtShip();
	void UpdateHull();
	/** Tells the drawn sea where the hull is, so no water shows inside. */
	void DrawHullInSea();
	void UpdateWake(float DeltaSeconds);
	void UpdateNinja();
	void UpdateShipFoam(float DeltaSeconds);
	void DrawShipWaterDebug() const;

	// For the console
	/** Strength of the simulation on the sea and, if not negative, how strong its numbers act. */
	void SetSimulation(double Strength, double Slope = -1.0, double Rise = -1.0, double Drag = -1.0);
	/** Amount of the foam at the hull, then if not negative the look of all foam of the ship: width of the rim at the hull in cm, size of the pattern in cm, strength of its threads, how dense foam has to be, contrast, flow. */
	void SetShipFoam(const TArray<double>& Values);
	/** Writes how high the waves of the ship rise and how deep the water sinks, at the hull and behind the stern. */
	void LogWake() const;
	/** Writes how much foam lies to the left and to the right of the ship, and where its trail lies. */
	void LogShipFoam() const;
	/** Reads the pictures of the simulation back and writes their range to the log. */
	void LogNinja() const;

private:
	// The frame, see LookAtShip
	TWeakObjectPtr<AActor> Ship;
	FVector ShipLocation = FVector::ZeroVector;
	FVector ShipVelocity = FVector::ZeroVector;
	double ShipHalfLength = 1500.0;
	double ShipHalfWidth = 400.0;
	double SeaLevel = 0.0;
	int32 LivingQuality = 2;
	UPROPERTY(Transient)
	TObjectPtr<UBcsLivingSea> Sea;

	struct FNamedPush
	{
		FName Source;
		FBcsBowPush Push;
	};
	TArray<FNamedPush> Pushes;

	// Shape of the hull at the water, LivingHull.cpp
	struct FHullPart
	{
		TWeakObjectPtr<UMeshComponent> Mesh;
		/** In the space of the ship, cm. */
		FBox Box;
	};
	TArray<FHullPart> HullParts;
	/** Half widths to the right and to the left in cm, for each place along the ship and each height. */
	TArray<FVector2D> HullWidths;
	TWeakObjectPtr<AActor> HullShip;
	FVector HullScale = FVector::OneVector;
	FBox HullBox = FBox(ForceInit);
	/** What the picture covers in the space of the ship, cm. */
	double HullFrom = 0.0;
	double HullTo = 0.0;
	double HullLow = 0.0;
	/** Ends of the ship at the water and height of the water in the space of the ship, slowly followed. */
	double HullStern = 0.0;
	double HullBow = 0.0;
	double HullWater = 0.0;
	double NextHull = 0.0;
	/** How often the picture got another chance after a worse way. */
	int32 HullTries = 0;
	/** The ship HullSince and HullRest are about. */
	TWeakObjectPtr<AActor> HullSeen;
	double HullSince = 0.0;
	/** Until then the ship still went up or down fast. */
	double HullRest = 0.0;
	/** Next place to measure, -1 when nothing is to do. */
	int32 HullColumn = -1;
	/** 0 picture of a camera, 1 collision, 2 only the size of the ship. */
	int32 HullWay = 0;
	bool bHullReady = false;
	/** When the picture that counts is taken, 0 for the one that only warms up. */
	double HullPhotoAt = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> HullTexture;

	void MeasureHull(int32 Way);
	/** Distances from a camera below the ship to its hull. Returns the height of the picture. */
	int32 PhotographHull(TArray<FLinearColor>& OutDepths, double& OutLow);
	void ReadHullPhoto();
	void FinishHull();

	// Waves of the own ship, LivingWake.cpp
	/** Edge of the simulated square in cm and the ship it was made for. */
	double WakeSide = 0.0;
	double WakeHalfLength = 0.0;
	FVector2D WakeCenter = FVector2D::ZeroVector;
	/** Where the ship was in the last frame. */
	FVector2D WakeShip = FVector2D::ZeroVector;
	double WakeCourse = 0.0;
	/** How fast the ship turns in radians per second, smoothed. */
	double WakeTurn = 0.0;
	bool bWakeEmpty = true;
	bool bNoWakeMaterial = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WakeMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> WakeNow;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> WakeNext;

	void StartWake();
	void StopWake();

	// Foam of the own ship, LivingFoam.cpp
	UPROPERTY(Transient)
	FBcsFoamPicture SideFoam;
	UPROPERTY(Transient)
	FBcsFoamPicture TrailPicture;
	/** Where the ship was in the last frame, and the size the pictures were made for. */
	FVector2D FoamShip = FVector2D::ZeroVector;
	double FoamHalfLength = 0.0;
	bool bNoFoamMaterial = false;
	/** Look of the foam at the ship, see SetShipFoam. The width at the hull is the one at full speed. */
	double FoamReach = 170.0;
	double LaceTile = 1200.0;
	double LaceStrength = 12.0;
	double LaceDensity = 3.0;
	double LaceContrast = 3.0;
	double LaceFlow = 0.5;

	bool StartFoam(FBcsFoamPicture& Picture, double Side);
	void StopFoam();
	void StepFoam(FBcsFoamPicture& Picture, const BcsLiving::FFoamMaker& Maker, double Back, double Noise, double Time, double Rough);
	/** 0 on calm water to 1 in a storm. */
	double GetFoamTearing() const;

	// FluidNinja LIVE, LivingNinja.cpp
	/** How strong the numbers of the simulation act: slope is how much steeper it looks than it is, rise in cm per pressure, drag in cm per speed. */
	double SimulationSlope = 2.0;
	double SimulationRise = 3.0;
	double SimulationDrag = 30.0;
	double NinjaSize = 0.0;
	/** VeloFromBrushMotion as FluidNinja has it now. */
	double NinjaPush = -0.01;
	/** Length of a frame in seconds, smoothed. */
	double NinjaFrame = 1.0 / 60.0;
	double NinjaStart = 0.0;
	TWeakObjectPtr<AActor> NinjaShip;
	FVector NinjaCenter = FVector::ZeroVector;
	/** Where the pictures of the simulation lie, for materials. */
	FLinearColor NinjaPlace = FLinearColor(0.f, 0.f, 0.f, 0.f);
	/** FluidNinja LIVE is not in this project or does not fit. */
	bool bNoNinja = false;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> NinjaSim;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> NinjaFlow;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> NinjaPress;

	/** Loaded when the level starts and kept, or the game would stop for a second as soon as the ship needs them. */
	UPROPERTY(Transient)
	TObjectPtr<UClass> NinjaKind;
	/** Foam texture of FluidNinja. Without it the own one has to do. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> NinjaLace;

	void LoadNinja();
	void StartNinja();
	void StopNinja();
};
