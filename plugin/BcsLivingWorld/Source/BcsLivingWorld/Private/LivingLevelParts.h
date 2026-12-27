#pragma once

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

/** What sky and air take over from the level instead of adding a second one. */
namespace BcsLivingLevel
{
	template <typename ComponentType>
	ComponentType* FindInLevel(UWorld* World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (ComponentType* Component = It->FindComponentByClass<ComponentType>())
			{
				return Component;
			}
		}
		return nullptr;
	}
}
