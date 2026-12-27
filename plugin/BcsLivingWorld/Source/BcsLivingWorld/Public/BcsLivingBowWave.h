#pragma once

#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingBow.h"
#include "Templates/SubclassOf.h"
#include "BcsLivingBowWave.generated.h"

class AActor;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;

/** The bow has hit the water. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsBowImpact
{
	GENERATED_BODY()

	/** 0 light to 1 as hard as it gets, for each side of the bow. 0: this side has not hit. */
	UPROPERTY(BlueprintReadOnly, Category="BowWave")
	double Left = 0.0;

	UPROPERTY(BlueprintReadOnly, Category="BowWave")
	double Right = 0.0;

	/** Where the bow meets the water. */
	UPROPERTY(BlueprintReadOnly, Category="BowWave")
	FVector Location = FVector::ZeroVector;

	/** How fast bow and water met, m/s. */
	UPROPERTY(BlueprintReadOnly, Category="BowWave")
	double Speed = 0.0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBcsBowImpactEvent, const FBcsBowImpact&, Impact);

/** Bow and water of this frame, for materials that include bow.hlsl. */
struct FBcsBowLook
{
	bool bReady = false;
	/** Space of the ship, turned only by its course. The models stand Root in front of its middle, on the calm sea. */
	FVector Place = FVector::ZeroVector;
	double Course = 0.0;
	double Root = 0.0;
	double SeaLevel = 0.0;
	/** Crest: height is in Tall, right and left in cm, then how far it goes outward right and left. */
	FLinearColor Size = FLinearColor(0.f, 100.f, 2500.f, 0.85f);
	FLinearColor Tall = FLinearColor(0.f, 0.f, 1.f, 1.f);
	FLinearColor HullSpan = FLinearColor(0.f, 0.f, 0.f, 0.f);
	FLinearColor HullLean = FLinearColor(0.f, 0.f, 0.f, 0.f);
	TWeakObjectPtr<UTexture2D> HullShape;
	/** Height of the water in the space of the ship: at the stem, at the crest right and left. */
	FVector Water = FVector::ZeroVector;
	/** 0 to 1, how much of the spray flies right and left. None where the bow is out of the water. */
	double SprayRight = 1.0;
	double SprayLeft = 1.0;
	/** Wind over the deck in the space of the ship, cm/s. */
	FVector2D Air = FVector2D::ZeroVector;
	/** 0 to 1: how much spray the ship makes by its speed, and how high it flies in cm. */
	double Spray = 0.0;
	double SprayHeight = 0.0;

	/** Where the models stand. */
	FTransform GetTransform() const;
	void Draw(UMaterialInstanceDynamic& Material) const;
};

/**
 * The wave at the bow: a sheet of water climbs the hull, tips over and runs along the ship as a ridge of foam. Its height follows from speed, draft and the
 * angle of the bow. Where the bow hits a wave, that side rises, foams and throws spray. One model with two sides, all of its shape is made on the graphics card.
 */
UCLASS(ClassGroup=(BCS), meta=(DisplayName="Bugwelle"))
class BCSLIVINGWORLD_API UBcsLivingBowWave : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	UBcsLivingBowWave();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave", meta=(DisplayName="Höhe der Bugwelle", ToolTip="Wie hoch das Wasser am Bug steigt. Bei 1 so hoch wie in Wirklichkeit, je nach Tempo, Tiefgang und Form des Bugs.\n\nÄndert sich mit: Wie hoch die Gischt fliegt\nBleibt gleich: Wellen hinter dem Schiff (Schiff im Wasser); Wie dein Schiff schwimmt, die Bugwelle ist nur zu sehen", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double BowHeight = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave", meta=(DisplayName="Schaum der Bugwelle", ToolTip="Wie weiß die Bugwelle hinter dem Kamm wird. Bei 0 bleibt sie klares Wasser.\n\nÄndert sich mit: Neuer Schaum am Rumpf, so viel „Schaum am Rumpf“ erlaubt\nBleibt gleich: Höhe der Bugwelle; Schaumspur hinter dem Heck (Schiff im Wasser)", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1"))
	double BowFoam = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave", meta=(DisplayName="Gischt", ToolTip="Wie viele Tropfen am Bug fliegen, über 1 fliegen sie höher. Der Wind trägt sie mit.\n\nÄndert sich mit: Gischt in Fahrt und beim Einschlag\nBleibt gleich: Höhe der Bugwelle; Schaum", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double SprayAmount = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave", meta=(DisplayName="Einschläge", ToolTip="Wie stark Wasser und Schaum hochgehen, wenn der Bug in eine Welle taucht. Links und rechts getrennt.\n\nÄndert sich mit: Bugwelle, Schaum und Gischt für einen Moment\nBleibt gleich: Wie oft der Bug einschlägt; Wie dein Schiff schwimmt", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double ImpactStrength = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Details", meta=(DisplayName="Schwelle für Einschläge", ToolTip="So schnell müssen Bug und Wasser aufeinandertreffen, damit es ein Einschlag ist. 3 m/s darüber ist er am stärksten.\n\nÄndert sich mit: Wie oft der Bug einschlägt; Wie stark ein Einschlag ist\nBleibt gleich: Bugwelle in ruhiger Fahrt", ClampMin="0.2", ClampMax="8", UIMin="0.2", UIMax="8"))
	double ImpactThreshold = 1.2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Details", meta=(DisplayName="Pause nach einem Einschlag", ToolTip="So lange schlägt dieselbe Seite danach nicht noch einmal ein.\n\nÄndert sich mit: Wie oft der Bug einschlägt\nBleibt gleich: Stärke eines Einschlags; Die andere Seite", ClampMin="0", ClampMax="10", UIMin="0", UIMax="10"))
	double ImpactCooldown = 1.5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Details", meta=(DisplayName="Laufzeit der Gischt", ToolTip="So lange läuft die Gischt in Fahrt, danach klingt sie aus und beginnt neu. 0 heißt, solange das Schiff fährt.\n\nÄndert sich mit: Der Blueprint unter „Gischt in Fahrt“\nBleibt gleich: Gischt beim Einschlag", ClampMin="0", ClampMax="60", UIMin="0", UIMax="60"))
	double SprayLifeSpan = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Details", meta=(DisplayName="Nachlaufzeit der Gischt", ToolTip="So lange klingt die Gischt aus, wenn das Schiff langsam wird. Gilt auch, wenn die Bugwelle schon ausgeschaltet ist.\n\nÄndert sich mit: Der Blueprint unter „Gischt in Fahrt“\nBleibt gleich: Gischt beim Einschlag", ClampMin="0", ClampMax="20", UIMin="0", UIMax="20"))
	double SprayLingerTime = 2.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Details", meta=(DisplayName="Laufzeit beim Einschlag", ToolTip="So lange läuft der Effekt eines Einschlags.\n\nÄndert sich mit: Die drei Blueprints für leichte, mittlere und harte Einschläge\nBleibt gleich: Gischt in Fahrt; Wie lange die Bugwelle danach höher ist", ClampMin="0.1", ClampMax="20", UIMin="0.1", UIMax="20"))
	double ImpactLifeSpan = 3.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Details", meta=(DisplayName="Nachlaufzeit beim Einschlag", ToolTip="So lange klingt der Effekt danach aus, auch wenn die Bugwelle schon ausgeschaltet ist.\n\nÄndert sich mit: Die drei Blueprints für leichte, mittlere und harte Einschläge\nBleibt gleich: Gischt in Fahrt", ClampMin="0", ClampMax="20", UIMin="0", UIMax="20"))
	double ImpactLingerTime = 1.5;

	/** Blueprint actor for the spray while the ship sails, attached at the bow. Empty: none. A blueprint can have an event OnEffectStop, it runs when the spray ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Effects", meta=(DisplayName="Gischt in Fahrt"))
	TSubclassOf<AActor> SprayEffect;

	/** Blueprint actors for the spray of an impact by its strength: up to a third, up to two thirds, above. Empty: none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Effects", meta=(DisplayName="Einschlag leicht"))
	TSubclassOf<AActor> ImpactEffectLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Effects", meta=(DisplayName="Einschlag mittel"))
	TSubclassOf<AActor> ImpactEffectMedium;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="BowWave|Effects", meta=(DisplayName="Einschlag hart"))
	TSubclassOf<AActor> ImpactEffectHard;

	/** The bow has hit the water, e.g. for sounds or a shaking camera. */
	UPROPERTY(BlueprintAssignable, Category="BowWave")
	FBcsBowImpactEvent OnBowImpact;

	/** Lets the bow hit the water now, 0 to 1 for each side. */
	UFUNCTION(BlueprintCallable, Category="BowWave")
	void TriggerImpact(double Left, double Right);

	UFUNCTION(BlueprintPure, Category="BowWave")
	FBcsBowImpact GetLastImpact() const { return LastImpact; }

	/** Height of the crest above the calm sea in m, the higher side. */
	UFUNCTION(BlueprintPure, Category="BowWave")
	double GetBowWaveHeight() const;

	/** Writes the wave, what it is made from and both sides of the bow to the log. */
	UFUNCTION(BlueprintCallable, Category="BowWave")
	void LogBowWave() const;

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	const FBcsBowLook& GetLook() const { return Look; }

	// Called by the living world
	void StopBowWave();
	void UpdateBowWave(float DeltaSeconds);
	void DrawBowWaveDebug() const;

	/** For the console: the wave looks as if the ship had this speed in m/s, negative is off. */
	double TestSpeed = -1.0;
	/** For the console: the wave looks as if the ship turned, -1 to 1, 0 is off. */
	double TestTurn = 0.0;

private:
	FBcsBowLook Look;
	FBcsBowImpact LastImpact;
	/** Right and left. */
	BcsLiving::FBowSide Sides[2];
	BcsLiving::FBowShape Shape;
	TWeakObjectPtr<AActor> SeenShip;
	FVector SeenPlace = FVector::ZeroVector;
	double SeenCourse = 0.0;
	/** How fast the ship turns in radians per second, smoothed. */
	double Turn = 0.0;
	/** How hard it turns, see BowTurn. */
	double Curve = 0.0;
	/** Height of the crest in cm and how far it goes outward, right and left. */
	double Tall[2] = { 0.0, 0.0 };
	double Spread[2] = { 1.0, 1.0 };
	/** Angle between a side of the bow and the course, from the measured hull. */
	double BowAngle = 0.2;
	double Draft = 300.0;
	double Speed = 0.0;
	/** Way through the water in cm, the pattern of the foam lies still in it. */
	double Sailed = 0.0;
	double NextSpray = 0.0;
	int32 ImpactCount = 0;
	bool bNoModel = false;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Sheet;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SheetMaterial;
	TWeakObjectPtr<AActor> Spray;

	void Hide();
	void StopSpray();
	void UpdateSpray();
	void DrawSheet(bool bShow);
	void HitWater(double Right, double Left, double Closing);
	AActor* SpawnEffect(TSubclassOf<AActor> Kind, const FTransform& At, double LifeSpan, double LingerTime);
};
