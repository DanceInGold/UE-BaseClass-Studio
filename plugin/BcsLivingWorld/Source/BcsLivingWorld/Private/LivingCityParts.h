// Small helpers that BcsLivingRealHouses.cpp and BcsLivingCities.cpp share
#pragma once

#include "BcsLivingTowns.h"
#include "CoreMinimal.h"
#include "Misc/Compression.h"

#include <algorithm>
#include <string>
#include <vector>

namespace BcsLivingCityParts
{
	inline std::string ToKey(const FName Name)
	{
		return TCHAR_TO_UTF8(*Name.ToString().ToUpper());
	}
	inline FString FromUtf8(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	/** Names from CityPlanner.h: city, district and block in two numbers each, house. */
	inline bool IsMadeUp(const std::string& Key)
	{
		return std::count(Key.begin(), Key.end(), '_') == 5;
	}

	/** Names of houses from TownPlanner.h: town, T and the way from its middle in metres to the north and east. */
	inline bool IsInTown(const std::string& Key)
	{
		return std::count(Key.begin(), Key.end(), '_') == 3 && Key.find("_T_") != std::string::npos;
	}

	/** Names from a file of real houses. */
	inline bool IsReal(const std::string& Key)
	{
		return !IsMadeUp(Key) && !IsInTown(Key);
	}

	/** A place in the units of the file. */
	inline void ToFile(const FBcsCity& City, double X, double Y, double& OutNorth, double& OutEast)
	{
		OutNorth = (X - City.Offset.X) / City.Stretch;
		OutEast = (Y - City.Offset.Y) / City.Stretch;
	}

	/** The houses of a tile of a file. Safe in the background. Empty: the tile is damaged. */
	inline TSharedPtr<std::vector<BcsLiving::FRealHouse>> ReadTile(const FBcsCity& City, int32 Index)
	{
		const BcsLiving::FCityTile& Wanted = City.File.Tiles[static_cast<size_t>(Index)];
		TArray<uint8> Raw;
		Raw.SetNumUninitialized(static_cast<int32>(Wanted.Raw));
		const TSharedPtr<std::vector<BcsLiving::FRealHouse>> Houses = MakeShared<std::vector<BcsLiving::FRealHouse>>();
		if (!FCompression::UncompressMemory(NAME_Zlib, Raw.GetData(), Raw.Num(), City.Bytes.GetData() + Wanted.Offset, static_cast<int32>(Wanted.Packed)) || !BcsLiving::ReadCityTile(Raw.GetData(), static_cast<size_t>(Raw.Num()), Wanted.Houses, *Houses))
		{
			Houses->clear();
		}
		return Houses;
	}
}
