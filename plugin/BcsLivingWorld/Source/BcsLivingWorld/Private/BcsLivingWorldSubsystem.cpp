#include "BcsLivingWorldSubsystem.h"

#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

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
	InWorld.GetTimerManager().SetTimer(StartTimer, this, &UBcsLivingWorldSubsystem::TryStart, 0.5f, true, 0.05f);
}

void UBcsLivingWorldSubsystem::TryStart()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const auto Stop = [this, World]() { World->GetTimerManager().ClearTimer(StartTimer); };
	for (TActorIterator<ABcsLivingWorldActor> It(World); It; ++It)
	{
		LivingWorld = *It;
		Stop();
		return;
	}
	if (CVarLivingWorldAutoSpawn.GetValueOnGameThread() == 0)
	{
		Stop();
		return;
	}
	bool bFits = false;
	for (TActorIterator<AActor> It(World); It && !bFits; ++It)
	{
		bFits = ABcsLivingWorldActor::IsWorldSystem(*It) || ABcsLivingWorldActor::IsOcean(*It);
	}
	if (!bFits)
	{
		if (--TriesLeft <= 0)
		{
			Stop();
			UE_LOG(LogBcsLivingWorld, Display, TEXT("No world system and no ocean in this level, the living world stays off."));
		}
		return;
	}
	Stop();
	FActorSpawnParameters Parameters;
	Parameters.ObjectFlags |= RF_Transient;
	LivingWorld = World->SpawnActor<ABcsLivingWorldActor>(Parameters);
}
