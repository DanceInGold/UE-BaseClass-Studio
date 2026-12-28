// Large cities without data and single real houses: the part of the towns that decides which cities, tiles and houses are wanted. The
// streets and blocks come from CityPlanner.h, BcsLivingRealHouses.cpp builds both
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "LivingCityParts.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include <algorithm>

// Made up cities

double UBcsLivingTowns::GetCityPeople(double Population) const
{
	return Population * TownSize;
}

TArray<UBcsLivingTowns::FWantedCity> UBcsLivingTowns::FindBigPlaces(const FVector& Location, double Reach) const
{
	TArray<FWantedCity> Found;
	const auto Add = [this, &Found, &Location, Reach](const FString& Name, const FString& Number, const FVector& Middle, double People, int32 Style)
	{
		FWantedCity City;
		City.Middle = GetLivingWorld()->ToNearest(Middle);
		City.Area.Population = FMath::Min(People, 40000000.0);
		City.Area.Radius = BcsLiving::CityRadius(City.Area.Population);
		if (FVector::Dist2D(City.Middle, Location) > City.Area.Radius + Reach)
		{
			return;
		}
		// Letters and digits only, the name of a house also becomes a file name
		const std::string Whole = TCHAR_TO_UTF8(*Name.ToUpper());
		std::string Plain;
		for (const char Letter : Whole)
		{
			if (Plain.size() < 20 && ((Letter >= 'A' && Letter <= 'Z') || (Letter >= '0' && Letter <= '9')))
			{
				Plain.push_back(Letter);
			}
		}
		City.Name = Name;
		City.Area.Name = Plain + TCHAR_TO_UTF8(*Number);
		City.Area.Style = Style;
		uint32_t Seed = 2166136261u;
		for (const char Letter : City.Area.Name)
		{
			Seed = (Seed ^ static_cast<uint8_t>(Letter)) * 16777619u;
		}
		City.Area.Seed = Seed % 1000003u;
		Found.Add(MoveTemp(City));
	};
	for (const FNamedOrder& Named : Orders)
	{
		const double People = GetCityPeople(FMath::Min(Named.Order.Population, 5000000.0));
		if (People >= BcsLiving::CityPeople)
		{
			Add(Named.Order.Name.IsEmpty() ? Named.Source.ToString() : Named.Order.Name, TEXT("0"), Named.Order.Location, People, static_cast<int32>(Named.Order.Style));
		}
	}
	double Latitude = 0.0;
	double Longitude = 0.0;
	if (!GetLivingWorld()->ToLatLon(Location, Latitude, Longitude))
	{
		return Found;
	}
	const double Lat = (Reach + 1800000.0) / 100000.0 / 111.0 * 1.2;
	const double Shrink = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(Latitude)));
	for (const FBcsSettlement& Place : Settlements)
	{
		const double People = GetCityPeople(Place.Population);
		if (People < BcsLiving::CityPeople || FMath::Abs(Place.Latitude - Latitude) > Lat || FMath::Abs(std::remainder(Place.Longitude - Longitude, 360.0)) * Shrink > Lat)
		{
			continue;
		}
		FVector Middle;
		if (GetLivingWorld()->ToWorld(Place.Latitude, Place.Longitude, Middle))
		{
			Add(Place.Name, FString::Printf(TEXT("%d%d"), FMath::Abs(FMath::RoundToInt(Place.Latitude * 10.0)), FMath::Abs(FMath::RoundToInt(Place.Longitude * 10.0))), Middle, People, Place.Style);
		}
	}
	return Found;
}

void UBcsLivingTowns::CollectMadeCities()
{
	TArray<FWantedCity> Wanted;
	if (bCityBlocks)
	{
		Wanted = FindBigPlaces(ShipLocation, RealHouseRange * 100000.0);
	}
	for (int32 Index = Cities.Num() - 1; Index >= 0; --Index)
	{
		const TSharedPtr<FBcsCity> City = Cities[Index];
		if (!City->bMade || Wanted.ContainsByPredicate([&City](const FWantedCity& Known) { return Known.Area.Name == City->Area.Name; }))
		{
			continue;
		}
		for (int32 Tile = CityTiles.Num() - 1; Tile >= 0; --Tile)
		{
			if (CityTiles[Tile]->City.Get() == City.Get())
			{
				TearDown(*CityTiles[Tile]);
				CityTiles.RemoveAtSwap(Tile);
			}
		}
		Cities.RemoveAt(Index);
	}
	for (const FWantedCity& Known : Wanted)
	{
		const TSharedPtr<FBcsCity>* There = Cities.FindByPredicate([&Known](const TSharedPtr<FBcsCity>& City) { return City->bMade && City->Area.Name == Known.Area.Name; });
		const TSharedPtr<FBcsCity> City = There ? *There : MakeShared<FBcsCity>();
		City->Offset = FVector2D(Known.Middle.X, Known.Middle.Y);
		if (There)
		{
			continue;
		}
		City->bMade = true;
		City->Name = Known.Name;
		City->Area = Known.Area;
		City->Number = ++LastCity;
		City->File.TileSize = BcsLiving::CityTileSize;
		for (const FWantedCity& Other : FindBigPlaces(Known.Middle, Known.Area.Radius))
		{
			if (Other.Area.Name != Known.Area.Name)
			{
				BcsLiving::FCityArea Area = Other.Area;
				Area.X = Other.Middle.X - Known.Middle.X;
				Area.Y = Other.Middle.Y - Known.Middle.Y;
				City->Others.push_back(Area);
			}
		}
		Cities.Add(City);
	}
}

bool UBcsLivingTowns::IsMadeCity(double X, double Y) const
{
	return Cities.ContainsByPredicate([X, Y](const TSharedPtr<FBcsCity>& City) { return City->bMade && City->Area.Rank(X - City->Offset.X, Y - City->Offset.Y) > 0.0; });
}

bool UBcsLivingTowns::IsNearFile() const
{
	return Cities.ContainsByPredicate([this](const TSharedPtr<FBcsCity>& City)
	{
		double North = 0.0;
		double East = 0.0;
		BcsLivingCityParts::ToFile(*City, ShipLocation.X, ShipLocation.Y, North, East);
		return !City->bMade && City->File.Covers(North, East);
	});
}

bool UBcsLivingTowns::ReadDistricts(FBcsCityTile& Tile, bool bGuess)
{
	FBcsCity& City = *Tile.City;
	for (const std::pair<int, int>& District : BcsLiving::FCityPlanner::DistrictsOf(City.Area, Tile.North, Tile.East))
	{
		const uint64_t Key = BcsLiving::FCityPlanner::DistrictKey(District.first, District.second);
		if (City.Grounds.count(Key))
		{
			continue;
		}
		const BcsLiving::FVec3 Middle = BcsLiving::FCityPlanner::DistrictMiddle(City.Area, District.first, District.second);
		const FVector Place(City.Offset.X + Middle.X, City.Offset.Y + Middle.Y, SeaLevel);
		BcsLiving::FDistrictGround Ground;
		Ground.Yaw = BcsLiving::Hash01(District.first, District.second, City.Area.Seed + 15) * UE_DOUBLE_HALF_PI;
		double Height = 0.0;
		double Shore = 0.0;
		double North = 0.0;
		double South = 0.0;
		double East = 0.0;
		double West = 0.0;
		constexpr double Step = 4000.0;
		const ABcsLivingWorldActor* Living = GetLivingWorld();
		if (Living->ReadGround(Place, Height, Shore) && Living->ReadGround(Place + FVector(Step, 0.0, 0.0), Height, North) && Living->ReadGround(Place - FVector(Step, 0.0, 0.0), Height, South)
			&& Living->ReadGround(Place + FVector(0.0, Step, 0.0), Height, East) && Living->ReadGround(Place - FVector(0.0, Step, 0.0), Height, West))
		{
			Ground.Shore = Shore;
			// The distance to the shore is only known up to 600 m
			if (FMath::Abs(Shore) < 57000.0 && FMath::Square(North - South) + FMath::Square(East - West) > Step * Step)
			{
				Ground.Yaw = FMath::Atan2(East - West, North - South) + UE_DOUBLE_HALF_PI;
			}
		}
		else if (!bGuess)
		{
			return false;
		}
		City.Grounds.emplace(Key, Ground);
	}
	return true;
}

TSharedPtr<BcsLiving::FCityPlanInput> UBcsLivingTowns::MakePlanInput(const FBcsCityTile& Tile) const
{
	const TSharedPtr<BcsLiving::FCityPlanInput> Input = MakeShared<BcsLiving::FCityPlanInput>();
	Input->City = Tile.City->Area;
	Input->Others = Tile.City->Others;
	Input->bCoarse = Tile.bCoarse;
	for (const std::pair<int, int>& District : BcsLiving::FCityPlanner::DistrictsOf(Tile.City->Area, Tile.North, Tile.East))
	{
		const uint64_t Key = BcsLiving::FCityPlanner::DistrictKey(District.first, District.second);
		const auto Found = Tile.City->Grounds.find(Key);
		if (Found != Tile.City->Grounds.end())
		{
			Input->Grounds.emplace(Key, Found->second);
		}
	}
	const auto Keep = [&Input](FName Building)
	{
		const std::string Key = BcsLivingCityParts::ToKey(Building);
		if (BcsLivingCityParts::IsMadeUp(Key))
		{
			Input->Keep.insert(BcsLiving::FCityPlanner::BlockOf(Key));
		}
	};
	for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
	{
		if (Asset)
		{
			Keep(Asset->Building);
		}
	}
	for (const TPair<FName, FBcsOwnHouse>& Pair : OwnHouses)
	{
		Keep(Pair.Key);
	}
	return Input;
}

// Single real houses

void UBcsLivingTowns::ReadCityList(FBcsCity& City, const FString& File)
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	const TArray<TSharedPtr<FJsonValue>>* Houses = nullptr;
	if (!FFileHelper::LoadFileToString(Text, *File))
	{
		return;
	}
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !Root->TryGetArrayField(TEXT("houses"), Houses))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("%s cannot be read, no single real houses are built there."), *File);
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : *Houses)
	{
		const TArray<TSharedPtr<FJsonValue>>& Fields = Value->AsArray();
		if (Fields.Num() >= 3)
		{
			FBcsCity::FListed& Listed = City.Listed.AddDefaulted_GetRef();
			Listed.Building = FName(*Fields[0]->AsString());
			Listed.Latitude = Fields[1]->AsNumber();
			Listed.Longitude = Fields[2]->AsNumber();
		}
	}
}

void UBcsLivingTowns::FindSingles()
{
	bSinglesFound = true;
	const auto World = [this](double Latitude, double Longitude, FVector& OutPlace)
	{
		if ((Latitude == 0.0 && Longitude == 0.0) || !GetLivingWorld()->ToWorld(Latitude, Longitude, OutPlace))
		{
			return false;
		}
		OutPlace = GetLivingWorld()->ToNearest(OutPlace);
		return true;
	};
	const TSharedPtr<std::unordered_set<uint64>> Ground = MakeShared<std::unordered_set<uint64>>();
	const auto Cover = [&Ground](double X, double Y)
	{
		// Streets are wide, so is the place around a single house
		for (const double Off : { -900.0, 0.0, 900.0 })
		{
			for (const double Aside : { -900.0, 0.0, 900.0 })
			{
				Ground->insert(BcsLiving::FTownPlan::Cell(X + Off, Y + Aside));
			}
		}
	};
	const auto CoverModel = [&Cover](const FBcsOwnHouse& Own, const FVector& Place)
	{
		if (!Own.Mesh)
		{
			return;
		}
		const FRotator Turn(0.0, Own.Yaw, 0.0);
		const FBoxSphereBounds Bounds = Own.Mesh->GetBounds();
		const double Scale = FMath::Clamp(Own.Scale, 0.01, 100.0);
		const FVector Origin = Own.bCenter ? FVector::ZeroVector : Bounds.Origin * Scale;
		const FVector Half = Bounds.BoxExtent * Scale;
		for (double X = -Half.X; X <= Half.X + 399.0; X += 400.0)
		{
			for (double Y = -Half.Y; Y <= Half.Y + 399.0; Y += 400.0)
			{
				const FVector At = Place + Own.Offset + Turn.Quaternion().RotateVector(Origin + FVector(FMath::Min(X, Half.X), FMath::Min(Y, Half.Y), 0.0));
				Cover(At.X, At.Y);
			}
		}
	};

	for (const TSharedPtr<FBcsCity>& City : Cities)
	{
		City->Singles.Reset();
		if (City->bMade || !bRealHouses)
		{
			continue;
		}
		TMap<int32, TSharedPtr<std::vector<BcsLiving::FRealHouse>>> Read;
		const auto Tile = [&Read, &City](int32 Index) -> const std::vector<BcsLiving::FRealHouse>&
		{
			TSharedPtr<std::vector<BcsLiving::FRealHouse>>& Houses = Read.FindOrAdd(Index);
			if (!Houses.IsValid())
			{
				Houses = BcsLivingCityParts::ReadTile(*City, Index);
			}
			return *Houses;
		};
		const auto Find = [&](FName Building, bool bPlace, const FVector& Place, const FBcsOwnHouse* Own)
		{
			const std::string Key = BcsLivingCityParts::ToKey(Building);
			int32 Best = INDEX_NONE;
			const BcsLiving::FRealHouse* House = nullptr;
			double North = 0.0;
			double East = 0.0;
			TArray<int32> Looks;
			if (bPlace)
			{
				BcsLivingCityParts::ToFile(*City, Place.X, Place.Y, North, East);
				const int32 N = static_cast<int32>(FMath::FloorToDouble(North / City->File.TileSize));
				const int32 E = static_cast<int32>(FMath::FloorToDouble(East / City->File.TileSize));
				for (int32 Look = 0; Look < 9; ++Look)
				{
					const auto Known = City->File.Index.find(BcsLiving::FCityFile::Key(N + Look / 3 - 1, E + Look % 3 - 1));
					if (Known != City->File.Index.end())
					{
						Looks.Add(Known->second);
					}
				}
			}
			else if (const int32* Known = City->Places.Find(Building))
			{
				Looks.Add(*Known);
			}
			else
			{
				// Only a name: the whole city has to be read once
				for (int32 Index = 0; Index < static_cast<int32>(City->File.Tiles.size()); ++Index)
				{
					Looks.Add(Index);
				}
			}
			for (const int32 Index : Looks)
			{
				const std::vector<BcsLiving::FRealHouse>& Houses = Tile(Index);
				for (const BcsLiving::FRealHouse& Real : Houses)
				{
					if (Real.Id == Key)
					{
						Best = Index;
						House = &Real;
						break;
					}
				}
				if (House)
				{
					break;
				}
			}
			// Newer data may have given the house another name. Then the one that stands there now is meant
			for (int32 Look = 0; Look < Looks.Num() && !House && bPlace; ++Look)
			{
				const BcsLiving::FCityTile& Entry = City->File.Tiles[static_cast<size_t>(Looks[Look])];
				for (const BcsLiving::FRealHouse& Real : Tile(Looks[Look]))
				{
					if (Real.Contains(North - Entry.North * City->File.TileSize, East - Entry.East * City->File.TileSize))
					{
						Best = Looks[Look];
						House = &Real;
						break;
					}
				}
			}
			if (!House)
			{
				return;
			}
			City->Places.Add(Building, Best);
			City->Singles.FindOrAdd(Best).insert(House->Id);
			const BcsLiving::FCityTile& Entry = City->File.Tiles[static_cast<size_t>(Best)];
			const double S = City->Stretch;
			const FVector Corner(City->Offset.X + Entry.North * City->File.TileSize * S, City->Offset.Y + Entry.East * City->File.TileSize * S, SeaLevel);
			for (double X = House->Low.X; X <= House->High.X + 299.0; X += 300.0)
			{
				for (double Y = House->Low.Y; Y <= House->High.Y + 299.0; Y += 300.0)
				{
					if (House->Contains(X, Y))
					{
						Cover(Corner.X + X * S, Corner.Y + Y * S);
					}
				}
			}
			if (Own)
			{
				CoverModel(*Own, Corner + FVector((House->Low.X + House->High.X) * 0.5 * S, (House->Low.Y + House->High.Y) * 0.5 * S, 0.0));
			}
		};
		FVector Place = FVector::ZeroVector;
		for (const FBcsCity::FListed& Listed : City->Listed)
		{
			if (World(Listed.Latitude, Listed.Longitude, Place))
			{
				Find(Listed.Building, true, Place, nullptr);
			}
		}
		for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
		{
			if (Asset && BcsLivingCityParts::IsReal(BcsLivingCityParts::ToKey(Asset->Building)))
			{
				const bool bPlace = World(Asset->Latitude, Asset->Longitude, Place);
				Find(Asset->Building, bPlace, Place, &Asset->House);
			}
		}
		for (const TPair<FName, FBcsOwnHouse>& Pair : OwnHouses)
		{
			if (BcsLivingCityParts::IsReal(BcsLivingCityParts::ToKey(Pair.Key)))
			{
				Find(Pair.Key, false, Place, &Pair.Value);
			}
		}
	}

	// Models in a made up city are often larger than the house they replace
	const TSharedPtr<std::vector<BcsLiving::FModelGround>> Models = MakeShared<std::vector<BcsLiving::FModelGround>>();
	const auto AddModel = [&Models](const FBcsOwnHouse& Own, const FVector& Place)
	{
		if (!Own.Mesh)
		{
			return;
		}
		const FBoxSphereBounds Bounds = Own.Mesh->GetBounds();
		const double Scale = FMath::Clamp(Own.Scale, 0.01, 100.0);
		const FVector Middle = Place + Own.Offset + FRotator(0.0, Own.Yaw, 0.0).Quaternion().RotateVector(Own.bCenter ? FVector::ZeroVector : Bounds.Origin * Scale);
		BcsLiving::FModelGround Model;
		Model.X = Middle.X;
		Model.Y = Middle.Y;
		Model.Yaw = FMath::DegreesToRadians(Own.Yaw);
		Model.HalfX = Bounds.BoxExtent.X * Scale;
		Model.HalfY = Bounds.BoxExtent.Y * Scale;
		Models->push_back(Model);
	};
	for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
	{
		FVector Place = FVector::ZeroVector;
		if (Asset && BcsLivingCityParts::IsMadeUp(BcsLivingCityParts::ToKey(Asset->Building)) && World(Asset->Latitude, Asset->Longitude, Place))
		{
			AddModel(Asset->House, Place);
		}
	}
	for (const TPair<FName, FBcsOwnHouse>& Pair : OwnHouses)
	{
		FVector Place = FVector::ZeroVector;
		if (BcsLivingCityParts::IsMadeUp(BcsLivingCityParts::ToKey(Pair.Key)) && FindHousePlace(Pair.Key, Place))
		{
			AddModel(Pair.Value, Place);
		}
	}
	// Only what stands near a change is built once more
	FBox Changed(ForceInit);
	const auto Compare = [&Changed](const std::unordered_set<uint64>& One, const std::unordered_set<uint64>* Other)
	{
		for (const uint64 Cell : One)
		{
			if (!Other || !Other->count(Cell))
			{
				Changed += FVector(static_cast<int32>(static_cast<uint32>(Cell >> 32)) * 500.0 + 250.0, static_cast<int32>(static_cast<uint32>(Cell)) * 500.0 + 250.0, 0.0);
			}
		}
	};
	Compare(*Ground, SingleGround.Get());
	if (SingleGround.IsValid())
	{
		Compare(*SingleGround, Ground.Get());
	}
	SingleGround = Ground;
	const auto CompareModels = [&Changed](const std::vector<BcsLiving::FModelGround>& One, const std::vector<BcsLiving::FModelGround>* Other)
	{
		for (const BcsLiving::FModelGround& Model : One)
		{
			const auto Same = [&Model](const BcsLiving::FModelGround& Old)
			{
				return FMath::Abs(Old.X - Model.X) + FMath::Abs(Old.Y - Model.Y) + FMath::Abs(Old.HalfX - Model.HalfX) + FMath::Abs(Old.HalfY - Model.HalfY) < 10.0 && FMath::Abs(Old.Yaw - Model.Yaw) < 0.001;
			};
			if (!Other || std::none_of(Other->begin(), Other->end(), Same))
			{
				const FVector Reach(Model.HalfX + Model.HalfY, Model.HalfX + Model.HalfY, 0.0);
				Changed += FBox(FVector(Model.X, Model.Y, 0.0) - Reach, FVector(Model.X, Model.Y, 0.0) + Reach);
			}
		}
	};
	CompareModels(*Models, ModelGround.Get());
	if (ModelGround.IsValid())
	{
		CompareModels(*ModelGround, Models.Get());
	}
	ModelGround = Models;
	if (Changed.IsValid)
	{
		RenewCities(Changed.GetCenter(), Changed.GetExtent().Size2D());
		for (const TSharedPtr<FBcsTown>& Town : Towns)
		{
			Town->bRenew = Town->bRenew || FVector::Dist2D(Town->Center, Changed.GetCenter()) < Changed.GetExtent().Size2D() + BcsLiving::TownExtent(Town->Input.Population) + 100000.0;
		}
	}
}

bool UBcsLivingTowns::FindHousePlace(FName Building, FVector& OutPlace) const
{
	const std::string Key = BcsLivingCityParts::ToKey(Building);
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		if (!Tile->Plan.IsValid())
		{
			continue;
		}
		for (const BcsLiving::FPlacedHouse& Placed : Tile->Plan->Real.Houses)
		{
			if ((*Tile->Plan->Houses)[static_cast<size_t>(Placed.Index)].Id == Key)
			{
				OutPlace = FVector(Placed.X, Placed.Y, SeaLevel);
				return true;
			}
		}
	}
	return false;
}
