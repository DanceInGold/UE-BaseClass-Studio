// Rain and snow around the camera. Knows roofs and decks. With FluidNinja LIVE in the project a denser rain is added in the open
#include "BcsLivingRain.h"

#include "BcsLivingAir.h"
#include "BcsLivingSky.h"
#include "BcsLivingWorldActor.h"
#include "CollisionQueryParams.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TextureResource.h"

namespace BcsLivingRainParts
{
	constexpr int32 CoverCells = 24;
	constexpr double CoverCell = 150.0;
	constexpr float OpenSky = -100000.f;
}

ABcsLivingRain::ABcsLivingRain()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot")));
	GetRootComponent()->SetMobility(EComponentMobility::Movable);
}

void ABcsLivingRain::BeginPlay()
{
	Super::BeginPlay();
	Living = ABcsLivingWorldActor::Find(GetWorld());
	if (!Living.IsValid())
	{
		return;
	}
	RainMaterial = Living->MakeMaterial(TEXT("M_LW_Rain"));
	RainMesh = Living->AddMesh(TEXT("SM_LW_Rain"), RainMaterial, false, this);
	if (RainMesh)
	{
		RainMesh->SetBoundsScale(3.f);
		CoverHeights.Init(BcsLivingRainParts::OpenSky, BcsLivingRainParts::CoverCells * BcsLivingRainParts::CoverCells);
		CoverTexture = UTexture2D::CreateTransient(BcsLivingRainParts::CoverCells, BcsLivingRainParts::CoverCells, PF_R32_FLOAT);
		CoverTexture->SRGB = false;
		CoverTexture->Filter = TF_Nearest;
		CoverTexture->AddressX = TA_Clamp;
		CoverTexture->AddressY = TA_Clamp;
		RainMaterial->SetTextureParameterValue(TEXT("Cover"), CoverTexture);
	}
}

void ABcsLivingRain::OnEffectStop_Implementation()
{
	StoppedAt = GetWorld()->GetTimeSeconds();
}

void ABcsLivingRain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Living.IsValid())
	{
		return;
	}
	CameraLocation = Living->GetCameraLocation();
	CameraRotation = Living->GetCameraRotation();
	SeaLevel = Living->GetSeaLevel();
	Weather = Living->GetWeather();
	Sky = Living->GetSky();
	// Thins out within the time that is left after the end
	const double Left = GetLifeSpan();
	const double Since = GetWorld()->GetTimeSeconds() - StoppedAt;
	Fade = StoppedAt < 0.0 ? 1.0 : FMath::Clamp(Left / FMath::Max(Left + Since, 0.01), 0.0, 1.0);
	UpdateRain(DeltaSeconds);
	UpdateNinjaRain();
}

void ABcsLivingRain::UpdateRain(float DeltaSeconds)
{
	if (!RainMesh || !RainMaterial)
	{
		return;
	}
	const double Amount = FMath::Max(Weather.Rain, Weather.Snow) * Fade;
	RainMesh->SetWorldLocation(CameraLocation);
	UpdateCover();
	const double SnowPart = Weather.Snow / FMath::Max(Weather.Rain + Weather.Snow, 0.001);
	const FVector Origin = Living->GetMaterialOrigin();
	const FVector Wind(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection), 0.0);
	const double Fall = BcsLiving::Mix(900.0, 130.0, SnowPart);
	const FVector Velocity = Wind * Weather.Wind * 100.0 * BcsLiving::Mix(0.55, 0.8, SnowPart) + FVector(0.0, 0.0, -Fall);
	// The box repeats every 20 m, only the rest of the way counts
	Way += Velocity * DeltaSeconds;
	Way = FVector(BcsLiving::Wrap(Way.X, 2000.0), BcsLiving::Wrap(Way.Y, 2000.0), BcsLiving::Wrap(Way.Z, 2000.0));
	// The drops hang around the camera, but every single one stays where it is in the world
	const FVector Shift(BcsLiving::Wrap(Way.X - CameraLocation.X, 2000.0), BcsLiving::Wrap(Way.Y - CameraLocation.Y, 2000.0), BcsLiving::Wrap(Way.Z - CameraLocation.Z, 2000.0));
	RainMaterial->SetVectorParameterValue(TEXT("RainWay"), FLinearColor(Shift));
	RainMaterial->SetVectorParameterValue(TEXT("RainCamera"), FLinearColor(CameraLocation - Origin));
	RainMaterial->SetVectorParameterValue(TEXT("RainVelocity"), FLinearColor(Velocity));
	RainMaterial->SetVectorParameterValue(TEXT("RainState"), FLinearColor(static_cast<float>(Amount), static_cast<float>(SnowPart), static_cast<float>(BcsLiving::Smooth(-10.0, 4.0, Sky.SunHeight)), static_cast<float>(GetWorld()->GetTimeSeconds())));
}

void ABcsLivingRain::UpdateCover()
{
	// Looks from above where a roof or deck keeps the rain off, in the space of the ship so that it sails along
	const TWeakObjectPtr<AActor> Ship = Living->GetShipView().Ship;
	const FTransform Space = Ship.IsValid() ? FTransform(FRotator(0.0, Ship->GetActorRotation().Yaw, 0.0), Ship->GetActorLocation()) : FTransform(FVector(0.0, 0.0, SeaLevel));
	constexpr int32 Cells = BcsLivingRainParts::CoverCells;
	constexpr double Cell = BcsLivingRainParts::CoverCell;
	if (CoverRow == 0)
	{
		const FVector Local = Space.InverseTransformPosition(CameraLocation);
		CoverCenter = FVector(FMath::RoundToDouble(Local.X / Cell) * Cell, FMath::RoundToDouble(Local.Y / Cell) * Cell, 0.0);
	}
	FCollisionQueryParams Query(FName(TEXT("BcsLivingRain")), false, Living.Get());
	if (const AActor* Pawn = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr)
	{
		if (Pawn != Ship.Get())
		{
			Query.AddIgnoredActor(Pawn);
		}
	}
	for (int32 Step = 0; Step < 3; ++Step, ++CoverRow)
	{
		for (int32 Column = 0; Column < Cells; ++Column)
		{
			const FVector Local = CoverCenter + FVector((Column + 0.5 - Cells * 0.5) * Cell, (CoverRow + 0.5 - Cells * 0.5) * Cell, 0.0);
			const FVector Place = Space.TransformPosition(Local);
			FHitResult Hit;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, FVector(Place.X, Place.Y, CameraLocation.Z + 4000.0), FVector(Place.X, Place.Y, CameraLocation.Z - 1500.0), ECC_Visibility, Query);
			CoverHeights[CoverRow * Cells + Column] = bHit ? static_cast<float>(Hit.ImpactPoint.Z - Space.GetLocation().Z) : BcsLivingRainParts::OpenSky;
		}
	}
	if (CoverRow >= Cells)
	{
		CoverRow = 0;
		if (CoverTexture && CoverTexture->GetPlatformData() && CoverTexture->GetPlatformData()->Mips.Num() > 0)
		{
			FTexture2DMipMap& Mip = CoverTexture->GetPlatformData()->Mips[0];
			if (void* Target = Mip.BulkData.Lock(LOCK_READ_WRITE))
			{
				FMemory::Memcpy(Target, CoverHeights.GetData(), CoverHeights.Num() * sizeof(float));
			}
			Mip.BulkData.Unlock();
			CoverTexture->UpdateResource();
		}
		RainMaterial->SetVectorParameterValue(TEXT("CoverGrid"), FLinearColor(static_cast<float>(CoverCenter.X), static_cast<float>(CoverCenter.Y), static_cast<float>(1.0 / (Cells * Cell)), 1.f));
	}
	const FVector Rest = Space.GetLocation() - Living->GetMaterialOrigin();
	const double Yaw = FMath::DegreesToRadians(Space.Rotator().Yaw);
	RainMaterial->SetVectorParameterValue(TEXT("CoverSpace"), FLinearColor(static_cast<float>(Rest.X), static_cast<float>(Rest.Y), static_cast<float>(FMath::Cos(Yaw)), static_cast<float>(FMath::Sin(Yaw))));
	RainMaterial->SetScalarParameterValue(TEXT("CoverHeight"), static_cast<float>(Rest.Z));
}

void ABcsLivingRain::StopNinjaRain()
{
	if (NinjaRain)
	{
		NinjaRain->DestroyComponent();
		NinjaRain = nullptr;
	}
}

void ABcsLivingRain::UpdateNinjaRain()
{
	UNiagaraSystem* Drops = Living->GetAirSystem()->GetNinjaDrops();
	if (!Drops || Living->GetLivingQuality() == 0)
	{
		StopNinjaRain();
		return;
	}
	// Only in the open: this rain knows no roofs
	const double Wanted = FMath::Max(0.0, Weather.Rain - 0.15) / 0.85 * Living->GetAirSystem()->NinjaRainAmount * Fade;
	const double Amount = Wanted > 0.01 && !CoverAbove() ? Wanted : 0.0;
	if (!NinjaRain)
	{
		if (Amount <= 0.01)
		{
			return;
		}
		NinjaRain = NewObject<UNiagaraComponent>(this, NAME_None, RF_Transient);
		NinjaRain->SetupAttachment(GetRootComponent());
		NinjaRain->SetAsset(Drops);
		NinjaRain->SetAutoActivate(false);
		NinjaRain->RegisterComponent();
	}
	NinjaRain->SetWorldLocation(CameraLocation + CameraRotation.Vector() * 600.0);
	if ((Amount > 0.01) != NinjaRain->IsActive())
	{
		NinjaRain->SetActive(Amount > 0.01);
	}
	if (Amount > 0.01)
	{
		const double Day = BcsLiving::Mix(0.02, 1.0, BcsLiving::Smooth(-10.0, 8.0, Sky.SunHeight));
		NinjaRain->SetVariableFloat(TEXT("SpawnRate"), static_cast<float>(50000.0 * Amount));
		NinjaRain->SetVariableVec3(TEXT("ParticleVelocity"), FVector(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection), 0.0) * Weather.Wind * 30.0 + FVector(0.0, 0.0, -120.0));
		NinjaRain->SetVariableLinearColor(TEXT("ParticleInitColor"), FLinearColor(static_cast<float>(0.60 * Day), static_cast<float>(0.70 * Day), static_cast<float>(0.75 * Day), 0.45f));
	}
}

bool ABcsLivingRain::CoverAbove() const
{
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("BcsLivingRain")), false, Living.Get());
	return GetWorld()->LineTraceSingleByChannel(Hit, CameraLocation, CameraLocation + FVector(0.0, 0.0, 3000.0), ECC_Visibility, Query);
}
