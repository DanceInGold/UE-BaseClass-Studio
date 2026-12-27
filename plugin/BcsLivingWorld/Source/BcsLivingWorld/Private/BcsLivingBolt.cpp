// One stroke of lightning: the bolt itself and its light on ship and sea
#include "BcsLivingBolt.h"

#include "BcsLivingSky.h"
#include "BcsLivingWorldActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

ABcsLivingBolt::ABcsLivingBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot")));
	GetRootComponent()->SetMobility(EComponentMobility::Movable);
	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(GetRootComponent());
	FlashLight->SetMobility(EComponentMobility::Movable);
	// Up where the cloud is
	FlashLight->SetRelativeLocation(FVector(0.0, 0.0, 120000.0));
	FlashLight->IntensityUnits = ELightUnits::Candelas;
	FlashLight->AttenuationRadius = 1600000.f;
	FlashLight->LightColor = FColor(190, 205, 255);
	FlashLight->CastShadows = false;
	FlashLight->Intensity = 0.f;
}

void ABcsLivingBolt::BeginPlay()
{
	Super::BeginPlay();
	Living = ABcsLivingWorldActor::Find(GetWorld());
	if (!Living.IsValid())
	{
		return;
	}
	BoltMaterial = Living->MakeMaterial(TEXT("M_LW_Bolt"));
	const FString Name = FMath::RandRange(0, 1) == 0 ? FString(TEXT("SM_LW_Bolt_A")) : FString(TEXT("SM_LW_Bolt_B"));
	if (UStaticMeshComponent* Bolt = Living->AddMesh(Name, BoltMaterial, false, this))
	{
		Bolt->SetWorldLocationAndRotation(GetActorLocation(), GetActorRotation());
	}
	ShowPulse(0.0);
}

void ABcsLivingBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	ShowPulse(Age);
}

void ABcsLivingBolt::ShowPulse(double Time)
{
	if (!Living.IsValid())
	{
		return;
	}
	const double SunIntensity = Living->GetSkySystem()->GetSunIntensity();
	// Two or three pulses, as real lightning does
	const double Pulse = FMath::Exp(-Time * 9.0) + 0.8 * FMath::Exp(-FMath::Abs(Time - 0.16) * 30.0) + 0.5 * FMath::Exp(-FMath::Abs(Time - 0.33) * 24.0);
	if (BoltMaterial)
	{
		BoltMaterial->SetScalarParameterValue(TEXT("Glow"), static_cast<float>(Pulse * SunIntensity * 60.0));
	}
	// Brightens a deck at 4 km about as much as a third of the sun
	FlashLight->SetIntensity(static_cast<float>(Pulse * SunIntensity * 5000000.0));
}
