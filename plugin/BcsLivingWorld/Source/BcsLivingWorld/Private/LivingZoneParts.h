// What the files about zones share: LivingZones.cpp and LivingQuays.cpp
#pragma once

#include "BcsLivingTowns.h"

namespace BcsLivingZoneParts
{
	inline const FName Dock(TEXT("Dock"));
	inline const FName Quay(TEXT("Quay"));
	inline const FName Harbour(TEXT("Harbour"));
	inline const FName Pier(TEXT("Pier"));

	/** So many people that the town is as long as the zone. The other way round than TownExtent. */
	inline double PeopleFor(double Radius)
	{
		return FMath::Clamp(FMath::Pow(Radius / 900.0, 1.0 / 0.38), 60.0, 500000.0);
	}

	/** Zones never get in the way of what others have ordered under their own names. */
	inline FName SourceOf(FName Zone)
	{
		return FName(*(FString(TEXT("Zone_")) + Zone.ToString()));
	}

	/** The look of buildings that fits the landscape. */
	inline EBcsTownStyle StyleOf(BcsLiving::EBiome Biome)
	{
		switch (Biome)
		{
		case BcsLiving::EBiome::Polar:
		case BcsLiving::EBiome::Tundra:
		case BcsLiving::EBiome::Boreal:
			return EBcsTownStyle::Nordic;
		case BcsLiving::EBiome::Mediterranean:
			return EBcsTownStyle::Med;
		case BcsLiving::EBiome::Desert:
			return EBcsTownStyle::Orient;
		case BcsLiving::EBiome::Savanna:
		case BcsLiving::EBiome::Rainforest:
		case BcsLiving::EBiome::Atoll:
			return EBcsTownStyle::Tropic;
		case BcsLiving::EBiome::EastAsia:
			return EBcsTownStyle::Asia;
		default:
			return EBcsTownStyle::North;
		}
	}
}
