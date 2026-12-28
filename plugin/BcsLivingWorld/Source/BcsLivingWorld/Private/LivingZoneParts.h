// What the files about zones share: LivingZones.cpp and LivingQuays.cpp
#pragma once

#include "BcsLivingTowns.h"

namespace BcsLivingZoneParts
{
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
