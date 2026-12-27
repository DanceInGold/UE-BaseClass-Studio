#pragma once
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineTypes.h"
class AActor;
class USoundBase;
class USceneComponent;
class UAudioComponent;
class USoundAttenuation;
class USoundConcurrency;
class AController;
class UDamageType;
struct FHitResult;
class USaveGame;
class UGameplayStatics
{
public:
	static USaveGame* CreateSaveGameObject(TSubclassOf<USaveGame> SaveGameClass) { return nullptr; }
	static bool SaveGameToSlot(USaveGame* SaveGameObject, const FString& SlotName, const int32 UserIndex) { return true; }
	static USaveGame* LoadGameFromSlot(const FString& SlotName, const int32 UserIndex) { return nullptr; }
	static bool DoesSaveGameExist(const FString& SlotName, const int32 UserIndex) { return false; }
	static bool DeleteGameInSlot(const FString& SlotName, const int32 UserIndex) { return true; }
	static FString GetCurrentLevelName(const UObject* WorldContextObject, bool bRemovePrefixString = true) { return FString(); }
	static void OpenLevel(const UObject* WorldContextObject, FName LevelName, bool bAbsolute = true, FString Options = FString()) {}
	static void GetAllActorsWithTag(const UObject* WorldContextObject, FName Tag, TArray<AActor*>& OutActors) {}
	static UAudioComponent* SpawnSoundAttached(USoundBase* Sound, USceneComponent* AttachToComponent, FName AttachPointName = NAME_None, FVector Location = FVector(), EAttachLocation::Type LocationType = EAttachLocation::KeepRelativeOffset, bool bStopWhenAttachedToDestroyed = false, float VolumeMultiplier = 1.f, float PitchMultiplier = 1.f, float StartTime = 0.f, USoundAttenuation* AttenuationSettings = nullptr, USoundConcurrency* ConcurrencySettings = nullptr, bool bAutoDestroy = true) { return nullptr; }
	static void PlaySoundAtLocation(const UObject* WorldContextObject, USoundBase* Sound, FVector Location, float VolumeMultiplier = 1.f, float PitchMultiplier = 1.f) {}
	static float ApplyPointDamage(AActor* DamagedActor, float BaseDamage, const FVector& HitFromDirection, const FHitResult& HitInfo, AController* EventInstigator, AActor* DamageCauser, TSubclassOf<UDamageType> DamageTypeClass) { return BaseDamage; }
	static AActor* GetActorOfClass(const UObject* WorldContextObject, TSubclassOf<AActor> ActorClass) { return nullptr; }
};
