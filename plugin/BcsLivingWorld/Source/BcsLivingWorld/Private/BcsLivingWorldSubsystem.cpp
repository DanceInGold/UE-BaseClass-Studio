#include "BcsLivingWorldSubsystem.h"

#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarLivingWorldAutoSpawn(
	TEXT("bcs.LivingWorld.AutoSpawn"),
	1,
	TEXT("1 = the living world starts with every level that has a world system or an ocean. 0 = only where the actor stands in the level."));

bool UBcsLivingWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBcsLivingWorldSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Only decoration, a dedicated server has nobody to look at it
	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (TActorIterator<ABcsLivingWorldActor> It(&InWorld); It; ++It)
	{
		LivingWorld = *It;
		return;
	}
	if (CVarLivingWorldAutoSpawn.GetValueOnGameThread() == 0)
	{
		return;
	}
	bool bFits = false;
	for (TActorIterator<AActor> It(&InWorld); It && !bFits; ++It)
	{
		bFits = ABcsLivingWorldActor::IsWorldSystem(*It) || ABcsLivingWorldActor::IsOcean(*It);
	}
	if (!bFits)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("No world system and no ocean in this level, the living world stays off."));
		return;
	}
	FActorSpawnParameters Parameters;
	Parameters.ObjectFlags |= RF_Transient;
	LivingWorld = InWorld.SpawnActor<ABcsLivingWorldActor>(Parameters);
}
