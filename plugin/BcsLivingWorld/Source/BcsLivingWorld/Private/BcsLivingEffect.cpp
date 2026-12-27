#include "BcsLivingEffect.h"

#include "TimerManager.h"
#include "UObject/UObjectGlobals.h"

void BcsLivingEffects::Stop(AActor* Effect, float LingerTime)
{
	if (!IsValid(Effect) || Effect->IsActorBeingDestroyed())
	{
		return;
	}
	if (LingerTime <= 0.f)
	{
		Effect->Destroy();
		return;
	}
	const UClass* ParticleClass = FindObject<UClass>(nullptr, TEXT("/Script/Engine.FXSystemComponent"));
	TInlineComponentArray<UActorComponent*> Components(Effect);
	for (UActorComponent* Component : Components)
	{
		if (Component && ParticleClass && Component->IsA(ParticleClass))
		{
			Component->Deactivate();
		}
	}
	Effect->SetLifeSpan(LingerTime);
	UFunction* StopEvent = Effect->FindFunction(TEXT("OnEffectStop"));
	if (StopEvent && StopEvent->ParmsSize == 0)
	{
		Effect->ProcessEvent(StopEvent, nullptr);
	}
}

AActor* BcsLivingEffects::Spawn(UWorld* World, const FBcsLivingEffect& Effect, const FTransform& At, AActor* Owner)
{
	if (!World || !Effect.EffectActor)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = Owner;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Spawned = World->SpawnActor<AActor>(Effect.EffectActor, At, Parameters);
	if (Spawned && Effect.EffectActorLifeSpan > 0.f)
	{
		const float LingerTime = FMath::Max(Effect.EffectLingerTime, 0.f);
		Spawned->SetLifeSpan(Effect.EffectActorLifeSpan + LingerTime);
		if (LingerTime > 0.f)
		{
			FTimerHandle StopTimer;
			World->GetTimerManager().SetTimer(StopTimer, FTimerDelegate::CreateWeakLambda(Spawned, [Spawned, LingerTime]() { Stop(Spawned, LingerTime); }), Effect.EffectActorLifeSpan, false);
		}
	}
	return Spawned;
}
