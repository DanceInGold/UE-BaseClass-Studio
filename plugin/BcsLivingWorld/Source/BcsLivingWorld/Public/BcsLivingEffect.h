#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Templates/SubclassOf.h"
#include "BcsLivingEffect.generated.h"

/** One effect: an actor that holds everything it shows and plays, usually a Blueprint. The system only knows when, where and how long. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsLivingEffect
{
	GENERATED_BODY()

	/** Blueprint actor with the whole effect. It starts by itself when it is spawned. Empty: no effect. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effect")
	TSubclassOf<AActor> EffectActor;

	/** Seconds the effect plays. 0 = until it is stopped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effect", meta=(ClampMin="0", Units="s"))
	float EffectActorLifeSpan = 0.f;

	/** Seconds the effect stays after it stopped, also when the system is off by then: no more particles, the event OnEffectStop of the Blueprint runs. 0 = gone at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effect", meta=(ClampMin="0", Units="s"))
	float EffectLingerTime = 2.f;
};

/** Starts effect actors and lets them end. The life span belongs to the effect itself, so it goes on without the system. */
namespace BcsLivingEffects
{
	BCSLIVINGWORLD_API void Stop(AActor* Effect, float LingerTime);
	BCSLIVINGWORLD_API AActor* Spawn(UWorld* World, const FBcsLivingEffect& Effect, const FTransform& At, AActor* Owner);
}
