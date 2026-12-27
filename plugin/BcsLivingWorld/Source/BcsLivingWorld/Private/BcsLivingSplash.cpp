// One splash of a jump or the breath of a whale
#include "BcsLivingSplash.h"

#include "BcsLivingWorldActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

ABcsLivingSplash::ABcsLivingSplash()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot")));
	GetRootComponent()->SetMobility(EComponentMobility::Movable);
}

void ABcsLivingSplash::StartSplash(double InSize, double InHeight, double InDuration, bool bInBreath)
{
	Size = InSize;
	Height = InHeight;
	Duration = FMath::Max(InDuration, 0.1);
	bBreath = bInBreath;
	// The mesh has its own size, width and height grow at different speeds
	SetActorScale3D(FVector::OneVector);
	Living = ABcsLivingWorldActor::Find(GetWorld());
	if (!Living.IsValid())
	{
		return;
	}
	SplashMaterial = Living->MakeMaterial(TEXT("M_LW_Splash"));
	const TArray<FTransform> Places = { FTransform::Identity };
	const TArray<float> Data = { 0.f, bBreath ? 1.f : 0.f };
	// The material reads age and kind from the data of an instance
	SplashMesh = Living->AddInstances(TEXT("SM_LW_Splash"), SplashMaterial, GetActorLocation(), Places, &Data, 2, this);
	if (SplashMesh)
	{
		SplashMesh->SetCastShadow(false);
		SplashMesh->RegisterComponent();
	}
	ShowAge();
}

void ABcsLivingSplash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Living.IsValid())
	{
		const BcsLiving::FWeather& Weather = Living->GetWeather();
		const FVector Drift(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection), 0.0);
		AddActorWorldOffset(Drift * Weather.Wind * 60.0 * (bBreath ? 1.0 : 0.25) * DeltaSeconds);
	}
	ShowAge();
}

void ABcsLivingSplash::ShowAge()
{
	if (!SplashMesh)
	{
		return;
	}
	const double Part = FMath::Min(Age / Duration, 1.0);
	SplashMesh->SetVisibility(Part < 1.0);
	const double Grow = 0.35 + 0.65 * FMath::Sqrt(Part);
	const double Up = bBreath ? Grow : FMath::Sin(FMath::Min(0.15 + Part, 1.0) * UE_DOUBLE_PI);
	SplashMesh->SetRelativeLocation(FVector(0.0, 0.0, -15.0));
	SplashMesh->SetRelativeScale3D(FVector(Size * Grow, Size * Grow, FMath::Max(Height * Up, 0.001)));
	SplashMesh->SetCustomDataValue(0, 0, static_cast<float>(Part), true);
}
