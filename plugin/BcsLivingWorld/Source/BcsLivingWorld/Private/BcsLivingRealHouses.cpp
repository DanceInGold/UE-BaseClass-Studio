// Real houses of cities: the part of the towns that builds Resources/cities/*.bcscity. Far away a tile is one mesh with painted windows,
// near the camera modules stand before the walls. What goes where comes from RealHouses.h
#include "Async/Async.h"
#include "BcsLivingForests.h"
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/IPluginManager.h"
#include "LivingCityParts.h"
#include "LivingLandParts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UObject/UObjectGlobals.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#endif

#include <algorithm>

namespace BcsLivingCityParts
{
	constexpr double GroundStep = 2000.0;
	constexpr int32 MostWork = 3;
	constexpr int32 PartsPerStep = 4000;

	void AddShell(FBcsCityPlan& Plan, const BcsLiving::FShell& Shell, int32 Kit, int32 Style)
	{
		if (Shell.Triangles.empty())
		{
			return;
		}
		FBcsShellMesh& Mesh = Plan.Shells.AddDefaulted_GetRef();
		Mesh.Kit = Kit;
		const int32 Count = static_cast<int32>(Shell.Points.size());
		Mesh.Points.Reserve(Count);
		Mesh.Normals.Reserve(Count);
		Mesh.Uv.Reserve(Count);
		Mesh.Info.Reserve(Count);
		Mesh.Part.Reserve(Count);
		Mesh.Panel.Reserve(Count);
		Mesh.Data.Reserve(Count);
		for (size_t Index = 0; Index < Shell.Points.size(); ++Index)
		{
			Mesh.Points.Emplace(Shell.Points[Index].X, Shell.Points[Index].Y, Shell.Points[Index].Z);
			Mesh.Normals.Emplace(Shell.Normals[Index].X, Shell.Normals[Index].Y, Shell.Normals[Index].Z);
			Mesh.Uv.Emplace(Shell.Uv[Index][0], Shell.Uv[Index][1]);
			Mesh.Info.Emplace(Shell.Info[Index][0], Shell.Info[Index][1]);
			Mesh.Part.Emplace(Shell.Part[Index][0], Shell.Part[Index][1]);
			Mesh.Panel.Emplace(Shell.Panel[Index][0], Shell.Panel[Index][1]);
			Mesh.Data.Emplace(Shell.Data[Index][0], Shell.Data[Index][1], Shell.Data[Index][2], static_cast<float>(Style + 1) / 255.f);
		}
		Mesh.Triangles.Append(Shell.Triangles.data(), static_cast<int32>(Shell.Triangles.size()));
	}

	/** In the background. */
	TSharedPtr<FBcsCityPlan> MakePlan(const BcsLiving::FRealInput& Input, const TSharedPtr<std::vector<BcsLiving::FRealHouse>>& Houses)
	{
		const TSharedPtr<FBcsCityPlan> Plan = MakeShared<FBcsCityPlan>();
		Plan->Houses = Houses;
		Plan->Real = BcsLiving::FRealBuilder(Input).Build();
		AddShell(*Plan, Plan->Real.Shell, -1, Input.Style);
		for (size_t Kit = 0; Kit < Plan->Real.Roofs.size(); ++Kit)
		{
			AddShell(*Plan, Plan->Real.Roofs[Kit], static_cast<int32>(Kit), Input.Style);
		}
		BcsLiving::FTownPlan& Modules = Plan->Real.Modules;
		Plan->Transforms.SetNum(static_cast<int32>(Modules.Names.size()));
		Plan->Data.SetNum(static_cast<int32>(Modules.Names.size()));
		for (const BcsLiving::FPart& Part : Modules.Parts)
		{
			Plan->Transforms[Part.Name].Emplace(FRotator(0.0, FMath::RadiansToDegrees(Part.Yaw), 0.0), FVector(Part.X - Input.X, Part.Y - Input.Y, Part.Z), FVector(Part.Scale, Part.Scale * Part.ScaleY, Part.Scale * Part.ScaleZ));
			Plan->Data[Part.Name].Append({ Part.House, Part.Light, BcsLiving::PackRegion(Input.Style, Part.Wear) });
		}
		// Only what is asked for later stays
		Plan->Real.Shell = BcsLiving::FShell();
		Plan->Real.Roofs.clear();
		Modules.Parts.clear();
		Modules.Parts.shrink_to_fit();
		return Plan;
	}

	void ShowAll(const TArray<TWeakObjectPtr<UProceduralMeshComponent>>& Meshes, bool bVisible)
	{
		for (const TWeakObjectPtr<UProceduralMeshComponent>& Mesh : Meshes)
		{
			if (Mesh.IsValid())
			{
				Mesh->SetVisibility(bVisible);
			}
		}
	}
}

// Files and places

void UBcsLivingTowns::LoadCities()
{
	Cities.Reset();
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BcsLivingWorld"));
	if (!Plugin.IsValid())
	{
		return;
	}
	const FString Folder = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), TEXT("cities"));
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *FPaths::Combine(Folder, TEXT("*.bcscity")), true, false);
	Files.Sort();
	for (const FString& File : Files)
	{
		const TSharedPtr<FBcsCity> City = MakeShared<FBcsCity>();
		City->Name = FPaths::GetBaseFilename(File);
		City->Number = ++LastCity;
		if (!FFileHelper::LoadFileToArray(City->Bytes, *FPaths::Combine(Folder, File)) || !City->File.Read(City->Bytes.GetData(), static_cast<size_t>(City->Bytes.Num())))
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("The real houses in %s cannot be read, made up ones are built there."), *File);
			continue;
		}
		ReadCityList(*City, FPaths::Combine(Folder, City->Name + TEXT(".json")));
		Cities.Add(City);
	}
}

void UBcsLivingTowns::PlaceCities()
{
	CollectMadeCities();
	for (const TSharedPtr<FBcsCity>& City : Cities)
	{
		if (City->bMade)
		{
			continue;
		}
		// The game world is the same Mercator map, only longer
		City->Stretch = WorldWidth / City->File.Equator;
		FVector Zero;
		if (City->File.Tiles.empty() || !GetLivingWorld()->ToWorld(0.0, 0.0, Zero))
		{
			continue;
		}
		const BcsLiving::FCityTile& First = City->File.Tiles.front();
		const FVector There(Zero.X + First.North * City->File.TileSize * City->Stretch, Zero.Y + First.East * City->File.TileSize * City->Stretch, SeaLevel);
		const FVector Near = GetLivingWorld()->ToNearest(There);
		City->Offset = FVector2D(Zero.X + Near.X - There.X, Zero.Y + Near.Y - There.Y);
	}
}

bool UBcsLivingTowns::IsRealCity(double X, double Y) const
{
	return IsMadeCity(X, Y) || GetCityArea()(X, Y);
}

TFunction<bool(double, double)> UBcsLivingTowns::GetCityArea() const
{
	struct FPlace
	{
		TSharedPtr<FBcsCity> City;
		double Stretch = 1.0;
		FVector2D Offset = FVector2D::ZeroVector;
	};
	TArray<FPlace> Places;
	for (const TSharedPtr<FBcsCity>& City : Cities)
	{
		if (!City->bMade && bRealHouses && bAllRealHouses && CityMaterial && WorldWidth > 0.0)
		{
			FPlace& Place = Places.AddDefaulted_GetRef();
			Place.City = City;
			Place.Stretch = City->Stretch;
			Place.Offset = City->Offset;
		}
	}
	return [Places, Single = SingleGround](double X, double Y)
	{
		if (Single.IsValid() && Single->count(BcsLiving::FTownPlan::Cell(X, Y)) > 0)
		{
			return true;
		}
		for (const FPlace& Place : Places)
		{
			if (Place.City->File.Covers((X - Place.Offset.X) / Place.Stretch, (Y - Place.Offset.Y) / Place.Stretch))
			{
				return true;
			}
		}
		return false;
	};
}

TFunction<bool(double, double)> UBcsLivingTowns::GetCityGround() const
{
	struct FPlace
	{
		FVector2D Corner = FVector2D::ZeroVector;
		double Size = 0.0;
		TSharedPtr<FBcsCityPlan> Plan;
		TSharedPtr<std::vector<BcsLiving::FBlockGround>> Blocks;
		FVector2D Middle = FVector2D::ZeroVector;
	};
	TArray<FPlace> Places;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		if (Tile->Plan.IsValid())
		{
			FPlace& Place = Places.AddDefaulted_GetRef();
			Place.Corner = FVector2D(Tile->Corner.X, Tile->Corner.Y);
			Place.Size = Tile->City->File.TileSize * Tile->City->Stretch;
			Place.Plan = Tile->Plan;
			Place.Blocks = Tile->Blocks;
			Place.Middle = FVector2D(Tile->City->Offset.X, Tile->City->Offset.Y);
		}
	}
	return [Places](double X, double Y)
	{
		const uint64 Cell = BcsLiving::FTownPlan::Cell(X, Y);
		// A house may reach over the edge of its tile
		constexpr double Beyond = 15000.0;
		for (const FPlace& Place : Places)
		{
			if (X > Place.Corner.X - Beyond && Y > Place.Corner.Y - Beyond && X < Place.Corner.X + Place.Size + Beyond && Y < Place.Corner.Y + Place.Size + Beyond &&
				(Place.Plan->Real.Modules.Taken.count(Cell) > 0 || (Place.Blocks.IsValid() && BcsLiving::IsBare(*Place.Blocks, X - Place.Middle.X, Y - Place.Middle.Y))))
			{
				return true;
			}
		}
		return false;
	};
}

double UBcsLivingTowns::GetTileDistance(const FBcsCityTile& Tile, const FVector& Location, bool bWithHeight) const
{
	const double Size = Tile.City->File.TileSize * Tile.City->Stretch;
	const double X = FMath::Max3(Tile.Corner.X - Location.X, 0.0, Location.X - Tile.Corner.X - Size);
	const double Y = FMath::Max3(Tile.Corner.Y - Location.Y, 0.0, Location.Y - Tile.Corner.Y - Size);
	const double Z = bWithHeight ? FMath::Max(Location.Z - SeaLevel - 5000.0, 0.0) : 0.0;
	return FMath::Sqrt(X * X + Y * Y + Z * Z);
}

void UBcsLivingTowns::CollectFreeAreas(std::vector<BcsLiving::FFreeArea>& OutAreas)
{
	for (const FNamedArea& Area : FreeAreas)
	{
		const FVector Middle = GetLivingWorld()->ToNearest(Area.Location);
		OutAreas.push_back({ Middle.X, Middle.Y, Area.Radius });
	}
	for (const FNamedBuilding& Named : BuildingOrders)
	{
		const FVector Middle = GetLivingWorld()->ToNearest(Named.Order.Location);
		UBcsBuildingKit* Kit = nullptr;
		const BcsLiving::FBuildingInput House = MakeBuilding(Named.Source, Named.Order, Kit);
		OutAreas.push_back({ Middle.X, Middle.Y, GetBuildingRadius(House, Kit) });
	}
}

// Own models

TMap<FName, FBcsOwnHouse> UBcsLivingTowns::CollectOwnHouses(const FBcsCityTile& Tile) const
{
	TMap<FName, FBcsOwnHouse> Own;
	const bool bMade = Tile.City->bMade;
	for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
	{
		const std::string Key = Asset ? BcsLivingCityParts::ToKey(Asset->Building) : std::string();
		// Real houses belong to the file, all others to the made up city
		if (!Asset || BcsLivingCityParts::IsMadeUp(Key) != bMade)
		{
			continue;
		}
		FName Building = Asset->Building;
		FVector Place;
		// Newer data may have given the house another name. Then the one that stands there now is meant
		if (!Tile.bCoarse && (Asset->Latitude != 0.0 || Asset->Longitude != 0.0) && Tile.Houses.IsValid() && GetLivingWorld()->ToWorld(Asset->Latitude, Asset->Longitude, Place))
		{
			Place = GetLivingWorld()->ToNearest(Place);
			const bool bKnown = GetTileDistance(Tile, Place, false) > 15000.0 || std::any_of(Tile.Houses->begin(), Tile.Houses->end(), [&Key](const BcsLiving::FRealHouse& Real) { return Real.Id == Key; });
			for (const BcsLiving::FRealHouse& Real : *Tile.Houses)
			{
				if (!bKnown && Real.Contains((Place.X - Tile.Corner.X) / Tile.City->Stretch, (Place.Y - Tile.Corner.Y) / Tile.City->Stretch))
				{
					Building = FName(*BcsLivingCityParts::FromUtf8(Real.Id));
				}
			}
		}
		Own.Add(Building, Asset->House);
	}
	for (const TPair<FName, FBcsOwnHouse>& Pair : OwnHouses)
	{
		if (BcsLivingCityParts::IsMadeUp(BcsLivingCityParts::ToKey(Pair.Key)) == bMade)
		{
			Own.Add(Pair.Key, Pair.Value);
		}
	}
	return Own;
}

void UBcsLivingTowns::SetOwnHouse(FName Building, const FBcsOwnHouse& House)
{
	OwnHouses.Add(Building, House);
	bSinglesFound = false;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		// The covered houses may stand in the next tile
		Tile->bRenew = Tile->bRenew || House.Others.Num() > 0 || (Tile->Houses.IsValid() && std::any_of(Tile->Houses->begin(), Tile->Houses->end(), [Building](const BcsLiving::FRealHouse& Real) { return BcsLivingCityParts::FromUtf8(Real.Id) == Building.ToString(); }));
	}
}

void UBcsLivingTowns::RemoveOwnHouse(FName Building)
{
	// An asset would bring the model back at once, an empty entry would take the house away
	OwnBuildings.RemoveAll([Building](const TObjectPtr<UBcsOwnBuilding>& Asset) { return Asset && Asset->Building == Building; });
	OwnHouses.Remove(Building);
	bSinglesFound = false;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		Tile->bRenew = true;
	}
}

// Tiles

void UBcsLivingTowns::ClearCities()
{
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		TearDown(*Tile);
	}
	CityTiles.Reset();
	Cities.RemoveAll([](const TSharedPtr<FBcsCity>& City) { return City->bMade; });
	bSinglesFound = false;
	NextCities = 0.0;
	NewHouses = FBox(ForceInit);
}

void UBcsLivingTowns::DropDetail(FBcsCityTile& Tile)
{
	BcsLivingLand::DestroyAll(Tile.Near);
	BcsLivingLand::DestroyAll(Tile.Modules);
	Tile.DetailPlan.Reset();
	Tile.Detail = FBcsCityTile::EDetail::None;
	Tile.Cursor = 0;
	Tile.ModuleCount = 0;
	BcsLivingCityParts::ShowAll(Tile.Far, true);
}

void UBcsLivingTowns::TearDown(FBcsCityTile& Tile)
{
	DropDetail(Tile);
	BcsLivingLand::DestroyAll(Tile.Far);
	BcsLivingLand::DestroyAll(Tile.Models);
}

void UBcsLivingTowns::RenewCities(const FVector& Location, double Radius)
{
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		if (GetTileDistance(*Tile, Location, false) < Radius + 10000.0)
		{
			Tile->bRenew = true;
		}
	}
}

void UBcsLivingTowns::MakeRoomFor(const BcsLiving::FTownPlan& Town)
{
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		// Single real houses stay, the town makes room for them
		if (Tile->bRenew || !Tile->Plan.IsValid() || (!Tile->City->bMade && !bAllRealHouses))
		{
			continue;
		}
		for (const BcsLiving::FPlacedHouse& House : Tile->Plan->Real.Houses)
		{
			bool bHit = false;
			for (double X = House.X - House.HalfX; X <= House.X + House.HalfX + 499.0 && !bHit; X += 500.0)
			{
				for (double Y = House.Y - House.HalfY; Y <= House.Y + House.HalfY + 499.0 && !bHit; Y += 500.0)
				{
					bHit = Town.Taken.count(BcsLiving::FTownPlan::Cell(X, Y)) > 0;
				}
			}
			if (bHit)
			{
				Tile->bRenew = true;
				break;
			}
		}
	}
}

bool UBcsLivingTowns::IsWanted(const FBcsCity& City, int32 North, int32 East, int32 Index) const
{
	if (!City.bMade)
	{
		return bRealHouses && Index != INDEX_NONE && (bAllRealHouses || City.Singles.Contains(Index));
	}
	const double X = (North + 0.5) * City.File.TileSize;
	const double Y = (East + 0.5) * City.File.TileSize;
	// A tile at the edge still has houses in one of its corners
	if (City.Area.Rank(X, Y) * City.Area.Radius < -City.File.TileSize)
	{
		return false;
	}
	return !bRealHouses || !bAllRealHouses || !Cities.ContainsByPredicate([&City, X, Y](const TSharedPtr<FBcsCity>& Other)
	{
		double N = 0.0;
		double E = 0.0;
		BcsLivingCityParts::ToFile(*Other, City.Offset.X + X, City.Offset.Y + Y, N, E);
		return !Other->bMade && Other->File.Covers(N, E);
	});
}

void UBcsLivingTowns::CollectCityTiles()
{
	PlaceCities();
	if (!bSinglesFound)
	{
		FindSingles();
	}
	const double Range = RealHouseRange * 100000.0;
	for (int32 Index = CityTiles.Num() - 1; Index >= 0; --Index)
	{
		const FBcsCityTile& Tile = *CityTiles[Index];
		if (GetTileDistance(Tile, ShipLocation, false) > Range * 1.2 || !IsWanted(*Tile.City, Tile.North, Tile.East, Tile.Index))
		{
			TearDown(*CityTiles[Index]);
			CityTiles.RemoveAtSwap(Index);
		}
	}
	TSet<uint64> Known;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		Known.Add(Tile->Key);
	}
	for (const TSharedPtr<FBcsCity>& City : Cities)
	{
		const double Size = City->File.TileSize * City->Stretch;
		double North = 0.0;
		double East = 0.0;
		BcsLivingCityParts::ToFile(*City, ShipLocation.X, ShipLocation.Y, North, East);
		const int32 Reach = FMath::CeilToInt32(Range / Size);
		const int32 MiddleN = static_cast<int32>(FMath::FloorToDouble(North / City->File.TileSize));
		const int32 MiddleE = static_cast<int32>(FMath::FloorToDouble(East / City->File.TileSize));
		for (int32 N = MiddleN - Reach; N <= MiddleN + Reach; ++N)
		{
			for (int32 E = MiddleE - Reach; E <= MiddleE + Reach; ++E)
			{
				const auto Found = City->File.Index.find(BcsLiving::FCityFile::Key(N, E));
				const int32 Index = Found == City->File.Index.end() ? INDEX_NONE : Found->second;
				// 22 bits for each direction are enough for a tile of 250 m around the whole earth
				const uint64 Key = (City->Number << 44) | (static_cast<uint64>(N + (1 << 21)) & 0x3fffff) << 22 | (static_cast<uint64>(E + (1 << 21)) & 0x3fffff);
				if (Known.Contains(Key) || !IsWanted(*City, N, E, Index))
				{
					continue;
				}
				const TSharedPtr<FBcsCityTile> Tile = MakeShared<FBcsCityTile>();
				Tile->City = City;
				Tile->Index = Index;
				Tile->North = N;
				Tile->East = E;
				Tile->Key = Key;
				Tile->Corner = FVector(City->Offset.X + N * Size, City->Offset.Y + E * Size, SeaLevel);
				const double Distance = GetTileDistance(*Tile, ShipLocation, false);
				Tile->bCoarse = City->bMade && GetTileDistance(*Tile, CameraLocation, false) > GetFineRange();
				if (Distance < Range)
				{
					CityTiles.Add(Tile);
				}
			}
		}
	}
}

TSharedPtr<BcsLiving::FRealInput> UBcsLivingTowns::MakeCityInput(const FBcsCityTile& Tile) const
{
	const TSharedPtr<BcsLiving::FRealInput> Input = MakeShared<BcsLiving::FRealInput>();
	Input->Houses = Tile.Houses.Get();
	Input->Ground = Tile.Grid.Get();
	Input->X = Tile.Corner.X;
	Input->Y = Tile.Corner.Y;
	Input->Stretch = Tile.City->Stretch;
	Input->Height = SeenRealHeight;
	Input->bMade = Tile.City->bMade;
	Input->Style = Tile.City->Area.Style;
	if (!Tile.City->bMade && !bAllRealHouses)
	{
		Input->bOnly = true;
		if (const std::unordered_set<std::string>* Singles = Tile.City->Singles.Find(Tile.Index))
		{
			Input->Only = *Singles;
		}
	}
	for (const FBcsSettlement& Place : Settlements)
	{
		if (!Tile.City->bMade && Place.Name.Equals(Tile.City->Name, ESearchCase::IgnoreCase))
		{
			Input->Style = Place.Style;
			break;
		}
	}
	// Harbours make room for single real houses, and made up houses for everything else
	const TArray<TSharedPtr<BcsLiving::FTownPlan>> Plans = Input->bOnly ? TArray<TSharedPtr<BcsLiving::FTownPlan>>() : GetPlans();
	const TSharedPtr<std::unordered_set<uint64>> Single = Input->bMade ? SingleGround : nullptr;
	Input->IsTaken = [Plans, Single](double X, double Y)
	{
		const uint64 Cell = BcsLiving::FTownPlan::Cell(X, Y);
		if (Single.IsValid() && Single->count(Cell) > 0)
		{
			return true;
		}
		for (const TSharedPtr<BcsLiving::FTownPlan>& Plan : Plans)
		{
			if (Plan->Taken.count(Cell) > 0)
			{
				return true;
			}
		}
		return false;
	};
	for (const TObjectPtr<UBcsBuildingKit>& Kit : BuildingKits)
	{
		if (Kit && Kit->FitsTown(Tile.City->Name))
		{
			Input->Kits.push_back(Kit->MakeRules());
			Input->OwnRoofs.push_back(Kit->FindRoofMaterial(BuildingMaterial) != nullptr);
		}
	}
	for (const TPair<FName, FBcsOwnHouse>& Pair : CollectOwnHouses(Tile))
	{
		Input->Replaced.insert(BcsLivingCityParts::ToKey(Pair.Key));
		for (const FName Other : Pair.Value.Others)
		{
			Input->Replaced.insert(BcsLivingCityParts::ToKey(Other));
		}
	}
	return Input;
}

void UBcsLivingTowns::UpdateCities()
{
	if ((!bRealHouses && !bCityBlocks) || !CityMaterial || WorldWidth <= 0.0)
	{
		if (CityTiles.Num() > 0)
		{
			ClearCities();
		}
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextCities)
	{
		NextCities = Now + 0.5;
		if (SeenRealHeight != RealHouseHeight)
		{
			SeenRealHeight = RealHouseHeight;
			for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
			{
				Tile->bRenew = true;
			}
		}
		CollectCityTiles();
	}

	// The nearest unfinished tile gets the time of this frame
	FBcsCityTile* Next = nullptr;
	FBcsCityTile* NextDetail = nullptr;
	double Nearest = 0.0;
	double NearestDetail = 0.0;
	int32 Working = 0;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		Working += Tile->Stage == FBcsCityTile::EStage::Plan || Tile->Detail == FBcsCityTile::EDetail::Plan ? 1 : 0;
	}
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		const double Distance = GetTileDistance(*Tile, CameraLocation, true);
		if (Tile->bRenew && Tile->Stage == FBcsCityTile::EStage::Done && Tile->Detail != FBcsCityTile::EDetail::Plan)
		{
			// What stands there stays until the new one is ready
			Tile->bRenew = false;
			Tile->Stage = FBcsCityTile::EStage::Sample;
			Tile->Cursor = 0;
			Tile->Grid.Reset();
		}
		if (Tile->Stage != FBcsCityTile::EStage::Done)
		{
			const bool bWaits = Tile->Stage == FBcsCityTile::EStage::Plan ? !Tile->Work.IsReady() : Now < Tile->NextCheck || (!Tile->Grid.IsValid() && Working >= BcsLivingCityParts::MostWork);
			if (!bWaits && (!Next || Distance < Nearest))
			{
				Next = Tile.Get();
				Nearest = Distance;
			}
			continue;
		}
		const double Away = GetTileDistance(*Tile, CameraLocation, false);
		if (Tile->City->bMade && Tile->Detail == FBcsCityTile::EDetail::None && (Tile->bCoarse ? Away < GetFineRange() : Away > GetFineRange() * 1.25))
		{
			// The old houses stay until the new ones are ready
			Tile->bCoarse = !Tile->bCoarse;
			Tile->Houses.Reset();
			Tile->bRenew = true;
			continue;
		}
		const bool bWanted = !Tile->bCoarse && Distance < RealHouseDetail * 100.0 * (Tile->Detail == FBcsCityTile::EDetail::None ? 1.0 : 1.2);
		const bool bOpen = bWanted ? Tile->Detail != FBcsCityTile::EDetail::Done : Tile->Detail != FBcsCityTile::EDetail::None;
		if (bOpen && !(Tile->Detail == FBcsCityTile::EDetail::Plan && !Tile->DetailWork.IsReady()) && (!NextDetail || Distance < NearestDetail))
		{
			NextDetail = Tile.Get();
			NearestDetail = Distance;
		}
	}
	if (NextDetail && (!Next || NearestDetail <= Nearest))
	{
		StepCityDetail(*NextDetail, NearestDetail < RealHouseDetail * 100.0 * (NextDetail->Detail == FBcsCityTile::EDetail::None ? 1.0 : 1.2));
	}
	else if (Next)
	{
		StepCityTile(*Next);
	}

	// Finer land may lie higher or lower than what the houses were put on
	if (CityTiles.Num() > 0)
	{
		FBcsCityTile& Tile = *CityTiles[NextLook = (NextLook + 1) % CityTiles.Num()];
		if (Tile.Stage == FBcsCityTile::EStage::Done && Now >= Tile.NextCheck && Tile.Plan.IsValid() && !Tile.Plan->Real.Houses.empty())
		{
			Tile.NextCheck = Now + 6.0;
			int32 Off = 0;
			int32 Looks = 0;
			const size_t Stride = Tile.Plan->Real.Houses.size() / 8 + 1;
			for (size_t Index = 0; Index < Tile.Plan->Real.Houses.size(); Index += Stride)
			{
				const BcsLiving::FPlacedHouse& House = Tile.Plan->Real.Houses[Index];
				double Height = 0.0;
				double Shore = 0.0;
				double Before = 0.0;
				if (Tile.Grid->Read(House.X, House.Y, Before, Shore) && GetLivingWorld()->ReadGround(FVector(House.X, House.Y, SeaLevel), Height, Shore))
				{
					++Looks;
					Off += FMath::Abs(Height - Before) > 120.0 ? 1 : 0;
				}
			}
			Tile.bRenew = Tile.bRenew || Off * 3 > Looks;
		}
	}
	// Trees make room for many tiles at once, every time costs a new plan of the forest
	if (NewHouses.IsValid && Now >= NextRoom)
	{
		NextRoom = Now + 5.0;
		GetLivingWorld()->GetForestSystem()->MakeRoom(NewHouses.GetCenter(), NewHouses.GetExtent().Size2D());
		NewHouses = FBox(ForceInit);
	}
}

void UBcsLivingTowns::StepCityTile(FBcsCityTile& Tile)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const double Size = Tile.City->File.TileSize * Tile.City->Stretch;
	if (Tile.Stage == FBcsCityTile::EStage::Plan)
	{
		Tile.Plan = Tile.Work.Get();
		Tile.Work = TFuture<TSharedPtr<FBcsCityPlan>>();
		Tile.Stage = FBcsCityTile::EStage::Done;
		Tile.NextCheck = Now + 6.0;
		ShowCityTile(Tile);
		return;
	}
	if (!Tile.Grid.IsValid())
	{
		if (Tile.City->bMade && !Tile.Houses.IsValid() && !ReadDistricts(Tile, Tile.Tries >= 8))
		{
			// The land there is not loaded yet
			++Tile.Tries;
			Tile.NextCheck = Now + 3.0;
			return;
		}
		Tile.Grid = MakeShared<BcsLiving::FGroundGrid>();
		// Houses reach over the edge of their tile
		Tile.Grid->Reset(Tile.Corner.X + Size * 0.5, Tile.Corner.Y + Size * 0.5, Size * 0.5 + 14000.0, BcsLivingCityParts::GroundStep);
		Tile.Cursor = 0;
		if (!Tile.Houses.IsValid())
		{
			if (Tile.City->bMade)
			{
				const TSharedPtr<BcsLiving::FCityPlanInput> Input = MakePlanInput(Tile);
				const int32 North = Tile.North;
				const int32 East = Tile.East;
				Tile.NextBlocks = MakeShared<std::vector<BcsLiving::FBlockGround>>();
				Tile.Reading = Async(EAsyncExecution::ThreadPool, [Input, North, East, Blocks = Tile.NextBlocks]() -> TSharedPtr<std::vector<BcsLiving::FRealHouse>>
				{
					return MakeShared<std::vector<BcsLiving::FRealHouse>>(BcsLiving::FCityPlanner(*Input).Build(North, East, Blocks.Get()));
				});
			}
			else
			{
				const TSharedPtr<FBcsCity> City = Tile.City;
				const int32 Index = Tile.Index;
				Tile.Reading = Async(EAsyncExecution::ThreadPool, [City, Index]() { return BcsLivingCityParts::ReadTile(*City, Index); });
			}
		}
	}
	BcsLiving::FGroundGrid& Grid = *Tile.Grid;
	const int32 Count = Grid.CountX * Grid.CountY;
	const double Until = FPlatformTime::Seconds() + 0.001;
	while (Tile.Cursor < Count)
	{
		for (int32 Step = 0; Step < 32 && Tile.Cursor < Count; ++Step, ++Tile.Cursor)
		{
			double Height = 0.0;
			double Shore = 0.0;
			if (GetLivingWorld()->ReadGround(FVector(Grid.MinX + Tile.Cursor % Grid.CountX * Grid.Step, Grid.MinY + Tile.Cursor / Grid.CountX * Grid.Step, SeaLevel), Height, Shore))
			{
				Grid.Height[Tile.Cursor] = static_cast<float>(Height);
				Grid.Shore[Tile.Cursor] = static_cast<float>(Shore);
			}
		}
		if (FPlatformTime::Seconds() > Until)
		{
			return;
		}
	}
	double Height = 0.0;
	double Shore = 0.0;
	if (!Grid.Read(Tile.Corner.X + Size * 0.5, Tile.Corner.Y + Size * 0.5, Height, Shore))
	{
		// The land there is not loaded yet
		Tile.Grid.Reset();
		Tile.NextCheck = Now + 3.0;
		return;
	}
	if (!Tile.Houses.IsValid())
	{
		if (!Tile.Reading.IsReady())
		{
			return;
		}
		Tile.Houses = Tile.Reading.Get();
		Tile.Blocks = Tile.NextBlocks;
		Tile.Reading = TFuture<TSharedPtr<std::vector<BcsLiving::FRealHouse>>>();
		const BcsLiving::FCityTile* Entry = Tile.City->bMade ? nullptr : &Tile.City->File.Tiles[static_cast<size_t>(Tile.Index)];
		if (!Tile.Houses.IsValid() || (Entry && Tile.Houses->size() != Entry->Houses))
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("%s: tile %d %d is damaged and stays empty."), *Tile.City->Name, Tile.North, Tile.East);
			Tile.Houses = MakeShared<std::vector<BcsLiving::FRealHouse>>();
		}
	}
	const TSharedPtr<BcsLiving::FRealInput> Input = MakeCityInput(Tile);
	CollectFreeAreas(Input->KeepFree);
	// The background keeps alive what it reads
	const TSharedPtr<std::vector<BcsLiving::FRealHouse>> Houses = Tile.Houses;
	const TSharedPtr<BcsLiving::FGroundGrid> Ground = Tile.Grid;
	Tile.Work = Async(EAsyncExecution::ThreadPool, [Input, Houses, Ground]() { return BcsLivingCityParts::MakePlan(*Input, Houses); });
	Tile.Stage = FBcsCityTile::EStage::Plan;
}

TArray<TWeakObjectPtr<UProceduralMeshComponent>> UBcsLivingTowns::AddShells(const FBcsCityTile& Tile, const FBcsCityPlan& Plan, bool bVisible)
{
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> Added;
	if (Plan.Shells.Num() == 0)
	{
		return Added;
	}
	TArray<UBcsBuildingKit*> Kits;
	for (const TObjectPtr<UBcsBuildingKit>& Kit : BuildingKits)
	{
		if (Kit && Kit->FitsTown(Tile.City->Name))
		{
			Kits.Add(Kit.Get());
		}
	}
	AActor* Holder = GetOwner();
	UProceduralMeshComponent* Component = NewObject<UProceduralMeshComponent>(Holder, NAME_None, RF_Transient);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetupAttachment(Holder->GetRootComponent());
	Component->SetWorldLocation(Tile.Corner);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->bReceivesDecals = false;
	Component->SetVisibility(bVisible);
	Component->RegisterComponent();
	const TArray<FProcMeshTangent> NoTangents;
	for (int32 Index = 0; Index < Plan.Shells.Num(); ++Index)
	{
		const FBcsShellMesh& Shell = Plan.Shells[Index];
		Component->CreateMeshSection_LinearColor(Index, Shell.Points, Shell.Triangles, Shell.Normals, Shell.Uv, Shell.Info, Shell.Part, Shell.Panel, Shell.Data, NoTangents, false);
		UMaterialInterface* Material = Kits.IsValidIndex(Shell.Kit) ? Kits[Shell.Kit]->FindRoofMaterial(BuildingMaterial) : nullptr;
		Component->SetMaterial(Index, Material ? Material : CityMaterial.Get());
	}
	Added.Add(Component);
	return Added;
}

void UBcsLivingTowns::ShowCityTile(FBcsCityTile& Tile)
{
	DropDetail(Tile);
	BcsLivingLand::DestroyAll(Tile.Far);
	BcsLivingLand::DestroyAll(Tile.Models);
	Tile.Far = AddShells(Tile, *Tile.Plan, true);
	Tile.Plan->Shells.Empty();
	const TMap<FName, FBcsOwnHouse> OwnModels = CollectOwnHouses(Tile);
	for (const BcsLiving::FPlacedHouse& Placed : Tile.Plan->Real.Houses)
	{
		if (!Placed.bReplaced)
		{
			continue;
		}
		const std::string& Id = (*Tile.Plan->Houses)[static_cast<size_t>(Placed.Index)].Id;
		const FBcsOwnHouse* Own = OwnModels.Find(FName(*BcsLivingCityParts::FromUtf8(Id)));
		if (!Own || !Own->Mesh)
		{
			continue;
		}
		const double Scale = FMath::Clamp(Own->Scale, 0.01, 100.0);
		const FRotator Turn(0.0, Own->Yaw, 0.0);
		const FBoxSphereBounds Bounds = Own->Mesh->GetBounds();
		const FVector Center = Own->bCenter ? Turn.Quaternion().RotateVector(FVector(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - Bounds.BoxExtent.Z) * Scale) : FVector::ZeroVector;
		const TArray<FTransform> Where = { FTransform(Turn, FVector(Placed.X - Tile.Corner.X, Placed.Y - Tile.Corner.Y, Placed.Z) + Own->Offset - Center, FVector(Scale)) };
		const TArray<float> Data = { static_cast<float>(BcsLiving::Hash01(Placed.Index, Tile.Index, 61)), 0.5f, BcsLiving::PackRegion(Tile.City->Area.Style, 0.4f) };
		if (UInstancedStaticMeshComponent* Mesh = GetLivingWorld()->AddInstances(FString(), BuildingMaterial, Tile.Corner, Where, &Data, 3, nullptr, Own->Mesh))
		{
			Mesh->RegisterComponent();
			Tile.Models.Add(Mesh);
		}
	}
	const double Size = Tile.City->File.TileSize * Tile.City->Stretch;
	NewHouses += FBox(Tile.Corner, Tile.Corner + FVector(Size, Size, 0.0));
}

void UBcsLivingTowns::StepCityDetail(FBcsCityTile& Tile, bool bWanted)
{
	if (!bWanted)
	{
		if (Tile.Detail == FBcsCityTile::EDetail::Plan)
		{
			Tile.DetailWork.Get();
			Tile.DetailWork = TFuture<TSharedPtr<FBcsCityPlan>>();
		}
		DropDetail(Tile);
		return;
	}
	if (Tile.Detail == FBcsCityTile::EDetail::None)
	{
		const TSharedPtr<BcsLiving::FRealInput> Input = MakeCityInput(Tile);
		CollectFreeAreas(Input->KeepFree);
		Input->bDetail = true;
		const TSharedPtr<std::vector<BcsLiving::FRealHouse>> Houses = Tile.Houses;
		const TSharedPtr<BcsLiving::FGroundGrid> Ground = Tile.Grid;
		Tile.DetailWork = Async(EAsyncExecution::ThreadPool, [Input, Houses, Ground]() { return BcsLivingCityParts::MakePlan(*Input, Houses); });
		Tile.Detail = FBcsCityTile::EDetail::Plan;
		return;
	}
	if (Tile.Detail == FBcsCityTile::EDetail::Plan)
	{
		Tile.DetailPlan = Tile.DetailWork.Get();
		Tile.DetailWork = TFuture<TSharedPtr<FBcsCityPlan>>();
		Tile.Near = AddShells(Tile, *Tile.DetailPlan, false);
		Tile.Cursor = 0;
		Tile.Detail = FBcsCityTile::EDetail::Spawn;
		return;
	}
	int32 Spawned = 0;
	FBcsCityPlan& Plan = *Tile.DetailPlan;
	while (Tile.Cursor < Plan.Transforms.Num() && Spawned < BcsLivingCityParts::PartsPerStep)
	{
		const FString Name = BcsLivingLand::ToString(Plan.Real.Modules.Names[static_cast<size_t>(Tile.Cursor)]);
		UStaticMesh* Own = OwnPart(Name);
		// A kit may have lost this module since the plan was made
		if (Own || !Name.StartsWith(TEXT("Kit/")))
		{
			if (UInstancedStaticMeshComponent* Mesh = GetLivingWorld()->AddInstances(Name, BuildingMaterial, Tile.Corner, Plan.Transforms[Tile.Cursor], &Plan.Data[Tile.Cursor], 3, nullptr, Own))
			{
				Mesh->SetVisibility(false);
				Mesh->RegisterComponent();
				Tile.Modules.Add(Mesh);
				Tile.ModuleCount += Plan.Transforms[Tile.Cursor].Num();
			}
		}
		Spawned += Plan.Transforms[Tile.Cursor].Num();
		++Tile.Cursor;
	}
	if (Tile.Cursor < Plan.Transforms.Num())
	{
		return;
	}
	// All at once, so no wall is missing in between
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Mesh : Tile.Modules)
	{
		if (Mesh.IsValid())
		{
			Mesh->SetVisibility(true);
		}
	}
	BcsLivingCityParts::ShowAll(Tile.Near, true);
	BcsLivingCityParts::ShowAll(Tile.Far, false);
	Tile.DetailPlan.Reset();
	Tile.Detail = FBcsCityTile::EDetail::Done;
}

// Asking for houses

void UBcsLivingTowns::FillHouse(const FBcsCityTile& Tile, const BcsLiving::FPlacedHouse& Placed, FBcsRealHouse& OutHouse) const
{
	const BcsLiving::FRealHouse& Real = (*Tile.Plan->Houses)[static_cast<size_t>(Placed.Index)];
	OutHouse.Building = FName(*BcsLivingCityParts::FromUtf8(Real.Id));
	OutHouse.Name = BcsLivingCityParts::FromUtf8(Real.Name);
	OutHouse.Kind = FString(ANSI_TO_TCHAR(BcsLiving::RealKindName(Real.Kind)));
	OutHouse.Location = FVector(Placed.X, Placed.Y, SeaLevel + Placed.Z);
	OutHouse.Size = FVector(Placed.HalfX * 2.0, Placed.HalfY * 2.0, Placed.Height);
	OutHouse.Yaw = FMath::RadiansToDegrees(Placed.Yaw);
	OutHouse.Floors = Placed.Floors;
	OutHouse.bReplaced = Placed.bReplaced;
	OutHouse.Kit = NAME_None;
	int32 Kit = 0;
	for (const TObjectPtr<UBcsBuildingKit>& Known : BuildingKits)
	{
		if (Known && Known->FitsTown(Tile.City->Name) && Kit++ == Placed.Kit)
		{
			OutHouse.Kit = Known->GetFName();
		}
	}
}

bool UBcsLivingTowns::FindRealHouse(FVector Location, FBcsRealHouse& OutHouse) const
{
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		if (!Tile->Plan.IsValid() || GetTileDistance(*Tile, Location, false) > 15000.0)
		{
			continue;
		}
		const double X = (Location.X - Tile->Corner.X) / Tile->City->Stretch;
		const double Y = (Location.Y - Tile->Corner.Y) / Tile->City->Stretch;
		for (const BcsLiving::FPlacedHouse& Placed : Tile->Plan->Real.Houses)
		{
			if ((*Tile->Plan->Houses)[static_cast<size_t>(Placed.Index)].Contains(X, Y))
			{
				FillHouse(*Tile, Placed, OutHouse);
				return true;
			}
		}
	}
	return false;
}

bool UBcsLivingTowns::FindRealHouseAhead(FVector Start, FVector Direction, double Range, FBcsRealHouse& OutHouse) const
{
	const FVector Ahead = Direction.GetSafeNormal();
	for (double Way = 0.0; Way < Range; Way += 200.0)
	{
		const FVector Place = Start + Ahead * Way;
		if (FindRealHouse(Place, OutHouse) && Place.Z < OutHouse.Location.Z + OutHouse.Size.Z && Place.Z > OutHouse.Location.Z - 1000.0)
		{
			return true;
		}
	}
	return false;
}

// For the console

void UBcsLivingTowns::LogCities() const
{
#if !UE_BUILD_SHIPPING
	if (!CityMaterial)
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("M_LW_City is missing. Open the project in the editor once, it builds the models of the living world."));
	}
	for (const TSharedPtr<FBcsCity>& City : Cities)
	{
		if (City->bMade)
		{
			UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: streets and blocks for %.0f people in the style %s, %.1f km to the last houses, %d districts known"), *City->Name, City->Area.Population, ANSI_TO_TCHAR(BcsLiving::StyleName(City->Area.Style)), City->Area.Radius / 100000.0, static_cast<int32>(City->Grounds.size()));
			continue;
		}
		uint32 Houses = 0;
		for (const BcsLiving::FCityTile& Tile : City->File.Tiles)
		{
			Houses += Tile.Houses;
		}
		UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: %u real houses in %d tiles, the map is %.2f times as large as the earth there"), *City->Name, Houses, static_cast<int32>(City->File.Tiles.size()), City->Stretch);
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s"), *BcsLivingCityParts::FromUtf8(City->File.Note));
		int32 Single = 0;
		for (const TPair<int32, std::unordered_set<std::string>>& Pair : City->Singles)
		{
			Single += static_cast<int32>(Pair.Value.size());
		}
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s"), !bRealHouses ? TEXT("None of them is built") : bAllRealHouses ? TEXT("All of them are built") : *FString::Printf(TEXT("%d single ones are built: landmarks and houses with an own model"), Single));
	}
	int32 Done = 0;
	int32 Modules = 0;
	int32 Houses = 0;
	int32 Models = 0;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		Done += Tile->Stage == FBcsCityTile::EStage::Done ? 1 : 0;
		Houses += Tile->Plan.IsValid() ? static_cast<int32>(Tile->Plan->Real.Houses.size()) : 0;
		Modules += Tile->ModuleCount;
		Models += Tile->Models.Num();
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Built: %d of %d tiles with %d houses, %d modules near the camera, %d own models"), Done, CityTiles.Num(), Houses, Modules, Models);
	for (const TPair<FName, FBcsOwnHouse>& Pair : OwnHouses)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s: %s, until the game ends"), *Pair.Key.ToString(), Pair.Value.Mesh ? *Pair.Value.Mesh->GetName() : TEXT("nothing"));
	}
	for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
	{
		if (Asset)
		{
			Asset->LogBuilding();
		}
	}
#endif
}

bool UBcsLivingTowns::LogHouseAhead(FBcsRealHouse& OutHouse) const
{
#if !UE_BUILD_SHIPPING
	FVector Eye = CameraLocation;
	FRotator Look = FRotator::ZeroRotator;
	if (const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		Player->GetPlayerViewPoint(Eye, Look);
	}
	if (!FindRealHouseAhead(Eye, Look.Vector(), 300000.0, OutHouse))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No house of a large city in the middle of the screen within 3 km."));
		return false;
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s%s%s: %s, %.0f x %.0f m, %.1f m high, %d floors, front to %.0f degrees, %s"), *OutHouse.Building.ToString(), OutHouse.Name.IsEmpty() ? TEXT("") : TEXT(" "), *OutHouse.Name, *OutHouse.Kind, OutHouse.Size.X / 100.0, OutHouse.Size.Y / 100.0, OutHouse.Size.Z / 100.0, OutHouse.Floors, OutHouse.Yaw,
		OutHouse.bReplaced ? TEXT("own model") : OutHouse.Kit != NAME_None ? *(TEXT("kit ") + OutHouse.Kit.ToString()) : TEXT("built-in parts"));
	DrawDebugBox(GetWorld(), OutHouse.Location + FVector(0.0, 0.0, OutHouse.Size.Z * 0.5), OutHouse.Size * 0.5, FQuat::Identity, FColor(255, 190, 60), false, 15.f, 0, 25.f);
	DrawDebugString(GetWorld(), OutHouse.Location + FVector(0.0, 0.0, OutHouse.Size.Z + 500.0), OutHouse.Name.IsEmpty() ? OutHouse.Building.ToString() : OutHouse.Name, nullptr, FColor::White, 15.f);
	return true;
#else
	return false;
#endif
}

void UBcsLivingTowns::WriteTemplate() const
{
#if !UE_BUILD_SHIPPING
	FBcsRealHouse House;
	if (!LogHouseAhead(House))
	{
		return;
	}
	const FString Building = House.Building.ToString();
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		if (!Tile->Plan.IsValid())
		{
			continue;
		}
		for (const BcsLiving::FPlacedHouse& Placed : Tile->Plan->Real.Houses)
		{
			const BcsLiving::FRealHouse& Real = (*Tile->Plan->Houses)[static_cast<size_t>(Placed.Index)];
			if (BcsLivingCityParts::FromUtf8(Real.Id) != Building)
			{
				continue;
			}
			double Latitude = 0.0;
			double Longitude = 0.0;
			GetLivingWorld()->ToLatLon(House.Location, Latitude, Longitude);
			// Metres in the size of the game, around the middle of the house: north, east, up
			TArray<FString> Points;
			for (const BcsLiving::FVec3& Point : Real.Points)
			{
				Points.Add(FString::Printf(TEXT("[%.3f,%.3f,%.3f]"), (Tile->Corner.X + Point.X * Tile->City->Stretch - Placed.X) / 100.0, (Tile->Corner.Y + Point.Y * Tile->City->Stretch - Placed.Y) / 100.0, Point.Z * SeenRealHeight / 100.0));
			}
			TArray<FString> Walls;
			for (const BcsLiving::FRealWall& Wall : Real.Walls)
			{
				TArray<FString> Top;
				for (const uint16 Point : Wall.Top)
				{
					Top.Add(FString::FromInt(Point));
				}
				Walls.Add(FString::Printf(TEXT("{\"kind\":%d,\"top\":[%s]}"), static_cast<int32>(Wall.Kind), *FString::Join(Top, TEXT(","))));
			}
			TArray<FString> Roof;
			for (size_t Index = 0; Index + 2 < Real.Roof.size(); Index += 3)
			{
				Roof.Add(FString::Printf(TEXT("[%d,%d,%d]"), Real.Roof[Index], Real.Roof[Index + 1], Real.Roof[Index + 2]));
			}
			const FString Text = FString::Printf(TEXT("{\"format\":1,\"building\":\"%s\",\"name\":\"%s\",\"kind\":\"%s\",\"latitude\":%.7f,\"longitude\":%.7f,\"floors\":%d,\"yaw\":%.3f,\n\"points\":[%s],\n\"walls\":[%s],\n\"roof\":[%s]}\n"),
				*Building, *House.Name.Replace(TEXT("\\"), TEXT("/")).Replace(TEXT("\""), TEXT("'")), *House.Kind, Latitude, Longitude, House.Floors, House.Yaw, *FString::Join(Points, TEXT(",")), *FString::Join(Walls, TEXT(",")), *FString::Join(Roof, TEXT(",")));
			const FString File = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("BuildingKits"), TEXT("Templates"), Building + TEXT(".json")));
			if (FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
			{
				UE_LOG(LogBcsLivingWorld, Display, TEXT("Template for Blender: %s"), *File);
			}
			else
			{
				UE_LOG(LogBcsLivingWorld, Warning, TEXT("Cannot write %s"), *File);
			}
			return;
		}
	}
#endif
}

void UBcsLivingTowns::ReplaceHouseAhead(const FString& MeshPath, double Yaw, double Scale)
{
#if !UE_BUILD_SHIPPING
	FBcsRealHouse Found;
	if (!LogHouseAhead(Found))
	{
		return;
	}
	FBcsOwnHouse House;
	if (MeshPath != TEXT("-"))
	{
		// Copy Reference in the Content Browser also writes the class before the path
		const FString Path = FPackageName::ExportTextPathToObjectPath(MeshPath);
		House.Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!House.Mesh)
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("There is no static mesh %s. Right click in the Content Browser, Copy Reference gives the path."), *Path);
			return;
		}
		const FVector Size = House.Mesh->GetBounds().BoxExtent;
		// The long side of the model comes along the longest wall
		House.Yaw = Yaw > -1.0e8 ? Yaw : Found.Yaw + (Size.X > Size.Y ? 90.0 : 0.0);
		House.Scale = FMath::Clamp(Scale, 0.01, 100.0);
	}
	SetOwnHouse(Found.Building, House);
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s is replaced by %s."), *Found.Building.ToString(), House.Mesh ? *House.Mesh->GetName() : TEXT("nothing"));
#if WITH_EDITOR
	const FString PackageName = TEXT("/Game/BuildingKits/Houses/") + Found.Building.ToString();
	UBcsOwnBuilding* Asset = LoadObject<UBcsOwnBuilding>(nullptr, *(PackageName + TEXT(".") + Found.Building.ToString()), nullptr, LOAD_NoWarn | LOAD_Quiet);
	const bool bNew = Asset == nullptr;
	UPackage* Package = CreatePackage(*PackageName);
	if (bNew)
	{
		Asset = NewObject<UBcsOwnBuilding>(Package, Found.Building, RF_Public | RF_Standalone);
	}
	Asset->Building = Found.Building;
	Asset->House = House;
	GetLivingWorld()->ToLatLon(Found.Location, Asset->Latitude, Asset->Longitude);
	if (bNew)
	{
		FAssetRegistryModule::AssetCreated(Asset);
	}
	OwnBuildings.AddUnique(Asset);
	Package->MarkPackageDirty();
	FSavePackageArgs Arguments;
	Arguments.TopLevelFlags = RF_Public | RF_Standalone;
	if (UPackage::SavePackage(Package, Asset, *FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension()), Arguments))
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Saved as %s, so it also stands there next time."), *PackageName);
	}
	else
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("%s cannot be saved, the model stands there until the game ends."), *PackageName);
	}
#endif
#endif
}

void UBcsLivingTowns::RestoreHouseAhead()
{
#if !UE_BUILD_SHIPPING
	FBcsRealHouse Found;
	if (!LogHouseAhead(Found))
	{
		return;
	}
	if (!Found.bReplaced)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("It is still the usual house."));
		return;
	}
	const bool bAsset = OwnBuildings.ContainsByPredicate([&Found](const TObjectPtr<UBcsOwnBuilding>& Asset) { return Asset && Asset->Building == Found.Building; });
	RemoveOwnHouse(Found.Building);
	UE_LOG(LogBcsLivingWorld, Display, TEXT("The usual house comes back.%s"), bAsset ? *(TEXT(" For good only without /Game/BuildingKits/Houses/") + Found.Building.ToString() + TEXT(", delete it in the Content Browser.")) : TEXT(""));
#endif
}
