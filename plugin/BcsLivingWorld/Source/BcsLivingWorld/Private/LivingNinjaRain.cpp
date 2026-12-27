// Dense rain of FluidNinja LIVE in front of the camera, in addition to the drops that know roofs. Only if the project has it, found by path
#include "BcsLivingWorldActor.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectGlobals.h"

void ABcsLivingWorldActor::LoadNinjaRain()
{
	NinjaDrops = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FluidNinjaLive/OutputNiagara/PassiveDecorSystems/NS_PASSIVE_Rain_Translucent.NS_PASSIVE_Rain_Translucent"), nullptr, LOAD_NoWarn | LOAD_Quiet);
#if WITH_EDITORONLY_DATA
	// The editor would compile it when it starts, in the middle of the game
	if (NinjaDrops && NinjaDrops->RequestCompile(false))
	{
		NinjaDrops->WaitForCompilationComplete(true, false);
	}
#endif
}

void ABcsLivingWorldActor::StopNinjaRain()
{
	if (NinjaRain)
	{
		NinjaRain->DestroyComponent();
		NinjaRain = nullptr;
	}
}

void ABcsLivingWorldActor::UpdateNinjaRain()
{
	if (!NinjaDrops || LivingQuality == 0)
	{
		StopNinjaRain();
		return;
	}
	// Only in the open: this rain knows no roofs
	const double Wanted = FMath::Max(0.0, Weather.Rain - 0.15) / 0.85 * NinjaRainAmount;
	const double Amount = Wanted > 0.01 && !CoverAbove() ? Wanted : 0.0;
	if (!NinjaRain)
	{
		if (Amount <= 0.01)
		{
			return;
		}
		NinjaRain = NewObject<UNiagaraComponent>(this, NAME_None, RF_Transient);
		NinjaRain->SetupAttachment(SceneRoot);
		NinjaRain->SetAsset(NinjaDrops);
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

bool ABcsLivingWorldActor::CoverAbove() const
{
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("BcsLivingRain")), false, this);
	return GetWorld()->LineTraceSingleByChannel(Hit, CameraLocation, CameraLocation + FVector(0.0, 0.0, 3000.0), ECC_Visibility, Query);
}
