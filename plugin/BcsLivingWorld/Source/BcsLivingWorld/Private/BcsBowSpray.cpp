#include "BcsBowSpray.h"

#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

ABcsBowSpray::ABcsBowSpray()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the bow wave has looked at ship and water
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Drops = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Drops"));
	SetRootComponent(Drops);
	Drops->SetMobility(EComponentMobility::Movable);
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetGenerateOverlapEvents(false);
	Drops->SetCanEverAffectNavigation(false);
	Drops->SetCastShadow(false);
	Drops->bReceivesDecals = false;
	Drops->bAffectDynamicIndirectLighting = false;
	Drops->bAffectDistanceFieldLighting = false;
	Drops->bVisibleInRayTracing = false;
	// The drops fly further than the model is large
	Drops->SetBoundsScale(4.f);
}

bool ABcsBowSpray::Start(UBcsLivingBowWave* From)
{
	ABcsLivingWorldActor* Living = From ? Cast<ABcsLivingWorldActor>(From->GetOwner()) : nullptr;
	if (!Living)
	{
		return false;
	}
	Source = From;
	AddTickPrerequisiteActor(Living);
	Look = From->GetLook();
	UMaterialInterface* Parent = Living->LoadMaterial(TEXT("M_LW_BowSpray"));
	UStaticMesh* Mesh = Living->LoadMesh(TEXT("SM_LW_BowSpray"));
	if (!Parent || !Mesh)
	{
		return false;
	}
	// Belongs to this actor, so it is still there when the living world has gone
	Material = UMaterialInstanceDynamic::Create(Parent, this);
	Drops->SetStaticMesh(Mesh);
	Drops->SetMaterial(0, Material);
	return Material != nullptr;
}

void ABcsBowSpray::StartSailing(UBcsLivingBowWave* From)
{
	if (Start(From))
	{
		bOnce = false;
		Height = Look.SprayHeight;
		Amount = 0.0;
		Draw();
	}
}

void ABcsBowSpray::StartImpact(UBcsLivingBowWave* From, double InRight, double InLeft)
{
	if (Start(From))
	{
		bOnce = true;
		const double Hard = FMath::Max(InRight, InLeft);
		Height = BcsLiving::Mix(180.0, 1000.0, Hard) + Look.SprayHeight * 0.5;
		Amount = BcsLiving::Mix(0.35, 1.0, Hard) * FMath::Min(From->SprayAmount, 1.0);
		Height *= FMath::Max(From->SprayAmount, 1.0);
		Right = InRight / FMath::Max(Hard, 0.01);
		Left = InLeft / FMath::Max(Hard, 0.01);
		Draw();
	}
}

void ABcsBowSpray::FadeOut(float Time)
{
	FadeTime = FMath::Max(Time, 0.05f);
}

void ABcsBowSpray::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Material)
	{
		return;
	}
	const UBcsLivingBowWave* From = Source.Get();
	if (From && From->IsSystemOn() && From->GetLook().bReady)
	{
		Look = From->GetLook();
	}
	else if (!bOnce && FadeTime <= 0.0)
	{
		FadeOut(1.f);
	}
	if (FadeTime > 0.0)
	{
		Rest = FMath::Max(Rest - DeltaSeconds / FadeTime, 0.0);
	}
	if (bOnce)
	{
		Clock += DeltaSeconds;
	}
	else
	{
		const double Follow = 1.0 - FMath::Exp(-DeltaSeconds * 2.0);
		Height += (Look.SprayHeight - Height) * Follow;
		Amount += (Look.Spray - Amount) * Follow;
		// Counted in flights, so the drops do not jump when the height changes
		Clock += DeltaSeconds / BcsLiving::SprayFlight(Height);
	}
	Draw();
}

void ABcsBowSpray::Draw()
{
	SetActorTransform(Look.GetTransform());
	Look.Draw(*Material);
	const APlayerCameraManager* Camera = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->PlayerCameraManager : nullptr;
	const FVector Eye = Camera ? FTransform(FRotator(0.0, FMath::RadiansToDegrees(Look.Course), 0.0), Look.Place).InverseTransformPosition(Camera->GetCameraLocation()) : FVector::ZeroVector;
	Material->SetVectorParameterValue(TEXT("SprayEye"), FLinearColor(Eye));
	Material->SetScalarParameterValue(TEXT("SprayWater"), static_cast<float>(Look.Water));
	// An impact is thrown at once, only spray that goes on gets less while it ends
	Material->SetVectorParameterValue(TEXT("SprayFly"), FLinearColor(static_cast<float>(Clock), static_cast<float>(Height), static_cast<float>(bOnce ? Amount : Amount * Rest), bOnce ? 1.f : 0.f));
	Material->SetVectorParameterValue(TEXT("SprayAir"), FLinearColor(static_cast<float>(Look.Air.X), static_cast<float>(Look.Air.Y), static_cast<float>(Right), static_cast<float>(Left)));
}

void ABcsBowSpray::LogBowSpray() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: %s, clock %.1f, drops fly up to %.1f m, amount %.2f, right %.2f, left %.2f, %s"), *GetName(), bOnce ? TEXT("impact") : TEXT("sailing"), Clock, Height / 100.0, Amount * (bOnce ? 1.0 : Rest), Right, Left, FadeTime > 0.0 ? TEXT("ends") : TEXT("runs"));
#endif
}
