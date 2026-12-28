// Own models instead of single houses: of made up cities, of towns and harbours and of real ones. Also finds the house before the camera
// for bcs.Towns.Which, Template, Replace and Restore
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LivingCityParts.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/UObjectGlobals.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#endif

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_set>
#include <vector>

// Own models

TMap<FName, FBcsOwnHouse> UBcsLivingTowns::CollectOwnHouses(const FBcsCityTile& Tile) const
{
	TMap<FName, FBcsOwnHouse> Own;
	const bool bMade = Tile.City->bMade;
	for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
	{
		const std::string Key = Asset ? BcsLivingCityParts::ToKey(Asset->Building) : std::string();
		// Real houses belong to the file, those of blocks to the made up city
		if (!Asset || (bMade ? !BcsLivingCityParts::IsMadeUp(Key) : !BcsLivingCityParts::IsReal(Key)))
		{
			continue;
		}
		FName Building = Asset->Building;
		FVector Place;
		// Newer data may have given the house another name. Then the one that stands there now is meant
		if (!Tile.bCoarse && (Asset->Latitude != 0.0 || Asset->Longitude != 0.0) && Tile.Houses.IsValid() && GetLivingWorld()->ToWorld(Asset->Latitude, Asset->Longitude, Place))
		{
			Place = GetLivingWorld()->ToNearest(Place);
			// Made up names count houses of a block, so there only the place is sure
			const bool bKnown = GetTileDistance(Tile, Place, false) > 15000.0 || (!bMade && std::any_of(Tile.Houses->begin(), Tile.Houses->end(), [&Key](const BcsLiving::FRealHouse& Real) { return Real.Id == Key; }));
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
		const std::string Key = BcsLivingCityParts::ToKey(Pair.Key);
		if (bMade ? BcsLivingCityParts::IsMadeUp(Key) : BcsLivingCityParts::IsReal(Key))
		{
			Own.Add(Pair.Key, Pair.Value);
		}
	}
	return Own;
}

// Own models in towns

FString UBcsLivingTowns::GetTownPrefix(const FBcsTown& Town)
{
	FString Plain;
	const FString Name = Town.Name.ToUpper();
	for (int32 Index = 0; Index < Name.Len(); ++Index)
	{
		const TCHAR Letter = Name[Index];
		if (Plain.Len() < 20 && ((Letter >= 'A' && Letter <= 'Z') || (Letter >= '0' && Letter <= '9')))
		{
			Plain.AppendChar(Letter);
		}
	}
	// Many villages have the same name
	return FString::Printf(TEXT("%s%d_T_"), *Plain, static_cast<int32>(BcsLiving::HashBits(Town.Key) % 1000000));
}

FName UBcsLivingTowns::GetTownHouseName(const FBcsTown& Town, const BcsLiving::FTownHouse& Known)
{
	// The way from the middle of the town, never below 0. A name must not have a minus, it also becomes a file
	return FName(*FString::Printf(TEXT("%s%d_%d"), *GetTownPrefix(Town), 100000 + FMath::RoundToInt32((Known.X - Town.Center.X) / 100.0), 100000 + FMath::RoundToInt32((Known.Y - Town.Center.Y) / 100.0)));
}

bool UBcsLivingTowns::ReadTownHouseName(const FBcsTown& Town, FName Building, FVector2D& OutPlace)
{
	const FString Prefix = GetTownPrefix(Town);
	const FString Name = Building.ToString();
	FString North;
	FString East;
	if (!Name.StartsWith(Prefix) || !Name.RightChop(Prefix.Len()).Split(TEXT("_"), &North, &East))
	{
		return false;
	}
	OutPlace = FVector2D(Town.Center.X + (FCString::Atoi(*North) - 100000) * 100.0, Town.Center.Y + (FCString::Atoi(*East) - 100000) * 100.0);
	return true;
}

TArray<UBcsLivingTowns::FTownModel> UBcsLivingTowns::CollectTownModels(const FBcsTown& Town) const
{
	TArray<FTownModel> Models;
	if (Town.Building.IsValid())
	{
		return Models;
	}
	for (const TPair<FName, FBcsOwnHouse>& Pair : OwnHouses)
	{
		FTownModel Model;
		if (BcsLivingCityParts::IsInTown(BcsLivingCityParts::ToKey(Pair.Key)) && ReadTownHouseName(Town, Pair.Key, Model.Place))
		{
			Model.Building = Pair.Key;
			Model.House = Pair.Value;
			Models.Add(Model);
		}
	}
	const double Reach = BcsLiving::TownExtent(Town.Input.Population) * 1.1 + 100000.0;
	for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
	{
		if (!Asset || OwnHouses.Contains(Asset->Building) || !BcsLivingCityParts::IsInTown(BcsLivingCityParts::ToKey(Asset->Building)))
		{
			continue;
		}
		FTownModel Model;
		FVector Place;
		if ((Asset->Latitude != 0.0 || Asset->Longitude != 0.0) && GetLivingWorld()->ToWorld(Asset->Latitude, Asset->Longitude, Place))
		{
			Place = GetLivingWorld()->ToNearest(Place);
			if (FVector::Dist2D(Place, FVector(Town.Input.X, Town.Input.Y, 0.0)) > Reach)
			{
				continue;
			}
			Model.Place = FVector2D(Place.X, Place.Y);
		}
		else if (!ReadTownHouseName(Town, Asset->Building, Model.Place))
		{
			continue;
		}
		Model.Building = Asset->Building;
		Model.House = Asset->House;
		Models.Add(Model);
	}
	return Models;
}

// Changing houses

void UBcsLivingTowns::RenewHouse(FName Building, const TArray<FName>& Others)
{
	std::unordered_set<std::string> Names;
	std::unordered_set<std::string> Blocks;
	TArray<FName> All = Others;
	All.Add(Building);
	for (const FName Name : All)
	{
		const std::string Key = BcsLivingCityParts::ToKey(Name);
		Names.insert(Key);
		if (BcsLivingCityParts::IsMadeUp(Key))
		{
			Blocks.insert(BcsLiving::FCityPlanner::BlockOf(Key));
		}
	}
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		const bool bHere = Tile->Houses.IsValid() && std::any_of(Tile->Houses->begin(), Tile->Houses->end(), [&Names, &Blocks](const BcsLiving::FRealHouse& Real)
		{
			return Names.count(Real.Id) > 0 || (!Blocks.empty() && Blocks.count(BcsLiving::FCityPlanner::BlockOf(Real.Id)) > 0);
		});
		Tile->bRenew = Tile->bRenew || bHere;
		Tile->bReplan = Tile->bReplan || (bHere && Tile->bCoarse);
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		FVector2D Place;
		Town->bRenew = Town->bRenew || All.ContainsByPredicate([&Town, &Place](FName Name) { return ReadTownHouseName(*Town, Name, Place); });
	}
	bSinglesFound = false;
	NextCities = 0.0;
}

void UBcsLivingTowns::SetOwnHouse(FName Building, const FBcsOwnHouse& House)
{
	OwnHouses.Add(Building, House);
	RenewHouse(Building, House.Others);
}

void UBcsLivingTowns::RemoveOwnHouse(FName Building)
{
	TArray<FName> Others;
	if (const FBcsOwnHouse* Old = OwnHouses.Find(Building))
	{
		Others = Old->Others;
	}
	for (const TObjectPtr<UBcsOwnBuilding>& Asset : OwnBuildings)
	{
		if (Asset && Asset->Building == Building)
		{
			Others.Append(Asset->House.Others);
		}
	}
	// An asset would bring the model back at once, an empty entry would take the house away
	OwnBuildings.RemoveAll([Building](const TObjectPtr<UBcsOwnBuilding>& Asset) { return Asset && Asset->Building == Building; });
	OwnHouses.Remove(Building);
	RenewHouse(Building, Others);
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

void UBcsLivingTowns::FillHouse(const FBcsTown& Town, const BcsLiving::FTownHouse& Known, FBcsRealHouse& OutHouse) const
{
	OutHouse.Building = GetTownHouseName(Town, Known);
	OutHouse.Name.Reset();
	OutHouse.Kind = FString(ANSI_TO_TCHAR(Known.Kind));
	OutHouse.Location = FVector(Known.X, Known.Y, SeaLevel + Known.Z);
	const double Cos = FMath::Abs(FMath::Cos(Known.Yaw));
	const double Sin = FMath::Abs(FMath::Sin(Known.Yaw));
	OutHouse.Size = FVector((Known.HalfX * Cos + Known.HalfY * Sin) * 2.0, (Known.HalfX * Sin + Known.HalfY * Cos) * 2.0, Known.Height);
	OutHouse.Yaw = FMath::RadiansToDegrees(Known.Yaw);
	OutHouse.Floors = Known.Floors;
	OutHouse.bReplaced = Known.bReplaced;
	OutHouse.Kit = NAME_None;
}

bool UBcsLivingTowns::FindHouseAt(const FVector& Location, FBcsRealHouse& OutHouse, const FBcsCityTile*& OutTile) const
{
	OutTile = nullptr;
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
				OutTile = Tile->bCoarse ? Tile.Get() : nullptr;
				return true;
			}
		}
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (!Town->Result.IsValid() || Town->Building.IsValid() || FMath::Square(Location.X - Town->Input.X) + FMath::Square(Location.Y - Town->Input.Y) > FMath::Square(BcsLiving::TownExtent(Town->Input.Population) * 1.1 + 100000.0))
		{
			continue;
		}
		for (const BcsLiving::FTownHouse& Known : Town->Result->Built)
		{
			if (Known.Contains(Location.X, Location.Y))
			{
				FillHouse(*Town, Known, OutHouse);
				for (const FTownModel& Model : Known.bReplaced ? CollectTownModels(*Town) : TArray<FTownModel>())
				{
					// An asset from another version may have a name that differs by a metre
					OutHouse.Building = Known.Contains(Model.Place.X, Model.Place.Y) ? Model.Building : OutHouse.Building;
				}
				return true;
			}
		}
	}
	return false;
}

TSharedPtr<std::vector<BcsLiving::FRealHouse>> UBcsLivingTowns::PlanSingleHouses(const FBcsCityTile& Tile) const
{
	const TSharedPtr<BcsLiving::FCityPlanInput> Input = MakePlanInput(Tile);
	Input->bCoarse = false;
	return MakeShared<std::vector<BcsLiving::FRealHouse>>(BcsLiving::FCityPlanner(*Input).Build(Tile.North, Tile.East));
}

void UBcsLivingTowns::FindSingleHouse(const FBcsCityTile& Tile, const FVector& Location, FBcsRealHouse& OutHouse) const
{
	const std::string Block = BcsLiving::FCityPlanner::BlockOf(BcsLivingCityParts::ToKey(OutHouse.Building));
	const TSharedPtr<std::vector<BcsLiving::FRealHouse>> Houses = PlanSingleHouses(Tile);
	const BcsLiving::FRealHouse* Best = nullptr;
	double Nearest = 0.0;
	for (const BcsLiving::FRealHouse& House : *Houses)
	{
		if (BcsLiving::FCityPlanner::BlockOf(House.Id) != Block)
		{
			continue;
		}
		const double X = Location.X - Tile.Corner.X;
		const double Y = Location.Y - Tile.Corner.Y;
		const double Distance = House.Contains(X, Y) ? -1.0 : FMath::Square(X - (House.Low.X + House.High.X) * 0.5) + FMath::Square(Y - (House.Low.Y + House.High.Y) * 0.5);
		if (!Best || Distance < Nearest)
		{
			Best = &House;
			Nearest = Distance;
		}
	}
	if (!Best)
	{
		return;
	}
	OutHouse.Building = FName(*BcsLivingCityParts::FromUtf8(Best->Id));
	OutHouse.Kind = FString(ANSI_TO_TCHAR(BcsLiving::RealKindName(Best->Kind)));
	OutHouse.Location.X = Tile.Corner.X + (Best->Low.X + Best->High.X) * 0.5;
	OutHouse.Location.Y = Tile.Corner.Y + (Best->Low.Y + Best->High.Y) * 0.5;
	OutHouse.Size = FVector(Best->High.X - Best->Low.X, Best->High.Y - Best->Low.Y, Best->High.Z);
	OutHouse.Floors = Best->Storeys;
	double Longest = 0.0;
	for (const BcsLiving::FRealWall& Wall : Best->Walls)
	{
		const BcsLiving::FVec3& A = Best->Points[Wall.Top.front()];
		const BcsLiving::FVec3& B = Best->Points[Wall.Top.back()];
		const double Length = std::hypot(B.X - A.X, B.Y - A.Y);
		if (Wall.Kind == BcsLiving::ERealWall::Outer && Length > Longest)
		{
			Longest = Length;
			OutHouse.Yaw = FMath::RadiansToDegrees(FMath::Atan2(B.X - A.X, A.Y - B.Y));
		}
	}
}

bool UBcsLivingTowns::FindHouseByName(FName Building, FBcsRealHouse& OutHouse) const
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
				FillHouse(*Tile, Placed, OutHouse);
				return true;
			}
		}
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		const bool bHere = Town->Result.IsValid() && Town->Models.ContainsByPredicate([Building](const FBcsPlacedModel& Model) { return Model.Building == Building; });
		for (const FTownModel& Model : bHere ? CollectTownModels(*Town) : TArray<FTownModel>())
		{
			for (const BcsLiving::FTownHouse& Known : Town->Result->Built)
			{
				if (Model.Building == Building && Known.bReplaced && Known.Contains(Model.Place.X, Model.Place.Y))
				{
					FillHouse(*Town, Known, OutHouse);
					OutHouse.Building = Building;
					return true;
				}
			}
		}
	}
	return false;
}

bool UBcsLivingTowns::FindRealHouse(FVector Location, FBcsRealHouse& OutHouse) const
{
	const FBcsCityTile* Tile = nullptr;
	if (!FindHouseAt(Location, OutHouse, Tile))
	{
		return false;
	}
	if (Tile)
	{
		FindSingleHouse(*Tile, Location, OutHouse);
	}
	return true;
}

bool UBcsLivingTowns::FindRealHouseAhead(FVector Start, FVector Direction, double Range, FBcsRealHouse& OutHouse) const
{
	const FVector Ahead = Direction.GetSafeNormal();
	TArray<FBcsPlacedModel> Models;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		Models.Append(Tile->PlacedModels);
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		Models.Append(Town->Models);
	}
	for (double Way = 0.0; Way < Range; Way += 200.0)
	{
		const FVector Place = Start + Ahead * Way;
		// An own model may be larger than the house it replaces
		for (const FBcsPlacedModel& Model : Models)
		{
			if (Model.Bounds.IsInsideOrOn(Place) && FindHouseByName(Model.Building, OutHouse))
			{
				return true;
			}
		}
		const FBcsCityTile* Tile = nullptr;
		if (FindHouseAt(Place, OutHouse, Tile) && Place.Z < OutHouse.Location.Z + OutHouse.Size.Z && Place.Z > OutHouse.Location.Z - 1000.0)
		{
			if (Tile)
			{
				FindSingleHouse(*Tile, Place, OutHouse);
			}
			return true;
		}
	}
	return false;
}

bool UBcsLivingTowns::FindHouseBeside(const FVector& Start, const FVector& Direction, double Range, FBcsRealHouse& OutHouse) const
{
	const FVector Ahead = Direction.GetSafeNormal();
	double Best = FMath::DegreesToRadians(4.0);
	FBcsRealHouse Found;
	const FBcsCityTile* Tile = nullptr;
	const auto Look = [&](const FBcsRealHouse& House, const FBcsCityTile* Where)
	{
		const FVector Way = House.Location + FVector(0.0, 0.0, House.Size.Z * 0.5) - Start;
		const double Distance = Way.Size();
		if (Distance < 1.0 || Distance > Range)
		{
			return;
		}
		// How far the edge of the house is beside the middle of the screen
		const double Off = FMath::Acos(FMath::Clamp(FVector::DotProduct(Way / Distance, Ahead), -1.0, 1.0)) - FMath::Atan2(House.Size.Size() * 0.35, Distance);
		if (Off < Best)
		{
			Best = Off;
			OutHouse = House;
			Tile = Where;
		}
	};
	for (const TSharedPtr<FBcsCityTile>& Known : CityTiles)
	{
		if (Known->Plan.IsValid() && GetTileDistance(*Known, Start, false) < Range)
		{
			for (const BcsLiving::FPlacedHouse& Placed : Known->Plan->Real.Houses)
			{
				FillHouse(*Known, Placed, Found);
				Look(Found, Known->bCoarse ? Known.Get() : nullptr);
			}
		}
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->Result.IsValid() && !Town->Building.IsValid() && FVector::Dist2D(Town->Center, Start) < Range + BcsLiving::TownExtent(Town->Input.Population) * 1.1 + 700000.0)
		{
			for (const BcsLiving::FTownHouse& Known : Town->Result->Built)
			{
				FillHouse(*Town, Known, Found);
				Look(Found, nullptr);
			}
		}
	}
	if (Best >= FMath::DegreesToRadians(4.0))
	{
		return false;
	}
	if (Tile)
	{
		FindSingleHouse(*Tile, OutHouse.Location, OutHouse);
	}
	return true;
}

// For the console

#if WITH_EDITOR
TFunction<bool(FVector&, FRotator&)> UBcsLivingTowns::GetFreeCamera;
TFunction<UStaticMesh*()> UBcsLivingTowns::GetSelectedMesh;
#endif

#if !UE_BUILD_SHIPPING
/** The log is easily overlooked, so the answer is also written on the screen. A new one takes the place of the last. */
static void ShowHouseAnswer(const FString& Text, bool bGood)
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(7345101, 15.f, bGood ? FColor(150, 235, 160) : FColor(255, 190, 90), Text);
	}
}
#endif

bool UBcsLivingTowns::LogHouseAhead(FBcsRealHouse& OutHouse) const
{
#if !UE_BUILD_SHIPPING
	FVector Eye = CameraLocation;
	FRotator Look = FRotator::ZeroRotator;
	if (const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		Player->GetPlayerViewPoint(Eye, Look);
	}
#if WITH_EDITOR
	FVector FreeEye = FVector::ZeroVector;
	FRotator FreeLook = FRotator::ZeroRotator;
	if (GetFreeCamera && GetFreeCamera(FreeEye, FreeLook))
	{
		Eye = FreeEye;
		Look = FreeLook;
	}
#endif
	if (!FindRealHouseAhead(Eye, Look.Vector(), 300000.0, OutHouse) && !FindHouseBeside(Eye, Look.Vector(), 300000.0, OutHouse))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No house in the middle of the screen within 3 km."));
		ShowHouseAnswer(TEXT("Kein Haus in der Bildmitte (bis 3 km). Die Kamera genau auf ein Haus richten."), false);
		return false;
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s%s%s: %s, %.0f x %.0f m, %.1f m high, %d floors, front to %.0f degrees, %s"), *OutHouse.Building.ToString(), OutHouse.Name.IsEmpty() ? TEXT("") : TEXT(" "), *OutHouse.Name, *OutHouse.Kind, OutHouse.Size.X / 100.0, OutHouse.Size.Y / 100.0, OutHouse.Size.Z / 100.0, OutHouse.Floors, OutHouse.Yaw,
		OutHouse.bReplaced ? TEXT("own model") : OutHouse.Kit != NAME_None ? *(TEXT("kit ") + OutHouse.Kit.ToString()) : TEXT("built-in parts"));
	DrawDebugBox(GetWorld(), OutHouse.Location + FVector(0.0, 0.0, OutHouse.Size.Z * 0.5), OutHouse.Size * 0.5, FQuat::Identity, FColor(255, 190, 60), false, 15.f, 0, 25.f);
	DrawDebugString(GetWorld(), OutHouse.Location + FVector(0.0, 0.0, OutHouse.Size.Z + 500.0), OutHouse.Name.IsEmpty() ? OutHouse.Building.ToString() : OutHouse.Name, nullptr, FColor::White, 15.f);
	ShowHouseAnswer(FString::Printf(TEXT("%s %s: %.0f x %.0f m, %.0f m hoch%s"), *OutHouse.Building.ToString(), *OutHouse.Name, OutHouse.Size.X / 100.0, OutHouse.Size.Y / 100.0, OutHouse.Size.Z / 100.0, OutHouse.bReplaced ? TEXT(", eigenes Modell") : TEXT("")), true);
	return true;
#else
	return false;
#endif
}

FString UBcsLivingTowns::DescribeShape(const FBcsRealHouse& House) const
{
	// Metres in the size of the game, around the middle of the house: north, east, up
	const auto Describe = [](const TArray<FVector>& Corners, const BcsLiving::FRealHouse& Real)
	{
		TArray<FString> Points;
		for (const FVector& Corner : Corners)
		{
			Points.Add(FString::Printf(TEXT("[%.3f,%.3f,%.3f]"), Corner.X / 100.0, Corner.Y / 100.0, Corner.Z / 100.0));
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
		return FString::Printf(TEXT("\"points\":[%s],\n\"walls\":[%s],\n\"roof\":[%s]"), *FString::Join(Points, TEXT(",")), *FString::Join(Walls, TEXT(",")), *FString::Join(Roof, TEXT(",")));
	};
	const std::string Key = BcsLivingCityParts::ToKey(House.Building);
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		if (!Tile->Plan.IsValid() || GetTileDistance(*Tile, House.Location, false) > 15000.0)
		{
			continue;
		}
		const TSharedPtr<std::vector<BcsLiving::FRealHouse>> Houses = Tile->bCoarse && Tile->City->bMade ? PlanSingleHouses(*Tile) : Tile->Plan->Houses;
		for (const BcsLiving::FRealHouse& Real : *Houses)
		{
			if (Real.Id == Key)
			{
				TArray<FVector> Corners;
				for (const BcsLiving::FVec3& Point : Real.Points)
				{
					Corners.Emplace(Tile->Corner.X + Point.X * Tile->City->Stretch - House.Location.X, Tile->Corner.Y + Point.Y * Tile->City->Stretch - House.Location.Y, Point.Z * SeenRealHeight);
				}
				return Describe(Corners, Real);
			}
		}
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (!Town->Result.IsValid() || Town->Building.IsValid())
		{
			continue;
		}
		for (const BcsLiving::FTownHouse& Known : Town->Result->Built)
		{
			if (FMath::Abs(Known.X - House.Location.X) > 1.0 || FMath::Abs(Known.Y - House.Location.Y) > 1.0)
			{
				continue;
			}
			// The front looks to X, its corners run from left to right as seen from outside
			const FQuat Turn(FVector::UpVector, Known.Yaw);
			const bool bGable = Known.Height - Known.Eaves > 100.0;
			TArray<FVector> Corners = { FVector(Known.HalfX, Known.HalfY, Known.Eaves), FVector(Known.HalfX, -Known.HalfY, Known.Eaves), FVector(-Known.HalfX, -Known.HalfY, Known.Eaves), FVector(-Known.HalfX, Known.HalfY, Known.Eaves) };
			BcsLiving::FRealHouse Real;
			if (bGable)
			{
				Corners.Emplace(0.0, -Known.HalfY, Known.Height);
				Corners.Emplace(0.0, Known.HalfY, Known.Height);
				Real.Walls = { { BcsLiving::ERealWall::Outer, { 0, 1 } }, { BcsLiving::ERealWall::Outer, { 1, 4, 2 } }, { BcsLiving::ERealWall::Outer, { 2, 3 } }, { BcsLiving::ERealWall::Outer, { 3, 5, 0 } } };
				Real.Roof = { 0, 1, 4, 0, 4, 5, 2, 3, 5, 2, 5, 4 };
			}
			else
			{
				Real.Walls = { { BcsLiving::ERealWall::Outer, { 0, 1 } }, { BcsLiving::ERealWall::Outer, { 1, 2 } }, { BcsLiving::ERealWall::Outer, { 2, 3 } }, { BcsLiving::ERealWall::Outer, { 3, 0 } } };
				Real.Roof = { 0, 1, 2, 0, 2, 3 };
			}
			for (FVector& Corner : Corners)
			{
				Corner = Turn.RotateVector(Corner);
			}
			return Describe(Corners, Real);
		}
	}
	return FString();
}

bool UBcsLivingTowns::WriteTemplate() const
{
#if !UE_BUILD_SHIPPING
	FBcsRealHouse House;
	if (!LogHouseAhead(House))
	{
		return false;
	}
	const FString Building = House.Building.ToString();
	const FString Shape = DescribeShape(House);
	if (Shape.IsEmpty())
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("The shape of %s is not known yet. Try again in a moment."), *Building);
		ShowHouseAnswer(TEXT("Dieses Haus wird gerade noch geplant. Bitte gleich noch einmal."), false);
		return false;
	}
	double Latitude = 0.0;
	double Longitude = 0.0;
	GetLivingWorld()->ToLatLon(House.Location, Latitude, Longitude);
	const FString Text = FString::Printf(TEXT("{\"format\":1,\"building\":\"%s\",\"name\":\"%s\",\"kind\":\"%s\",\"latitude\":%.7f,\"longitude\":%.7f,\"floors\":%d,\"yaw\":%.3f,\n%s}\n"),
		*Building, *House.Name.Replace(TEXT("\\"), TEXT("/")).Replace(TEXT("\""), TEXT("'")), *House.Kind, Latitude, Longitude, House.Floors, House.Yaw, *Shape);
	const FString File = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("BuildingKits"), TEXT("Templates"), Building + TEXT(".json")));
	if (FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Template for Blender: %s"), *File);
		ShowHouseAnswer(FString::Printf(TEXT("Vorlage fertig: %s\nIn Blender: Taste N, Reiter BCS, Echtes Haus ersetzen, dieses Haus w\u00e4hlen, Vorlage laden."), *Building), true);
		return true;
	}
	UE_LOG(LogBcsLivingWorld, Warning, TEXT("Cannot write %s"), *File);
	ShowHouseAnswer(FString::Printf(TEXT("Die Vorlage l\u00e4sst sich nicht schreiben: %s"), *File), false);
#endif
	return false;
}

void UBcsLivingTowns::EditHouseAhead()
{
#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
	const UStaticMesh* Selected = GetSelectedMesh ? GetSelectedMesh() : nullptr;
	if (Selected)
	{
		ReplaceHouseAhead(Selected->GetPathName(), -1.0e9, 1.0);
		return;
	}
#endif
	if (WriteTemplate())
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("For a finished model: select it in the Content Browser and call bcs.Towns.Replace once more, or bcs.Towns.Replace /Game/Folder/SM_House"));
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
			ShowHouseAnswer(FString::Printf(TEXT("Kein Static Mesh unter %s. Im Content Browser: Rechtsklick auf das Modell, Copy Reference."), *Path), false);
			return;
		}
		const FVector Size = House.Mesh->GetBounds().BoxExtent;
		// The long side of the model comes along the longest wall
		House.Yaw = Yaw > -1.0e8 ? Yaw : Found.Yaw + (Size.X > Size.Y ? 90.0 : 0.0);
		House.Scale = FMath::Clamp(Scale, 0.01, 100.0);
	}
	SetOwnHouse(Found.Building, House);
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s is replaced by %s."), *Found.Building.ToString(), House.Mesh ? *House.Mesh->GetName() : TEXT("nothing"));
	ShowHouseAnswer(FString::Printf(TEXT("%s wird ersetzt durch: %s. In ein paar Sekunden steht es da, bcs.Towns.Restore holt das alte Haus zur\u00fcck."), *Found.Building.ToString(), House.Mesh ? *House.Mesh->GetName() : TEXT("nichts")), true);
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
		ShowHouseAnswer(TEXT("Hier steht noch das normale Haus."), true);
		return;
	}
	const bool bAsset = OwnBuildings.ContainsByPredicate([&Found](const TObjectPtr<UBcsOwnBuilding>& Asset) { return Asset && Asset->Building == Found.Building; });
	RemoveOwnHouse(Found.Building);
	UE_LOG(LogBcsLivingWorld, Display, TEXT("The usual house comes back.%s"), bAsset ? *(TEXT(" For good only without /Game/BuildingKits/Houses/") + Found.Building.ToString() + TEXT(", delete it in the Content Browser.")) : TEXT(""));
	ShowHouseAnswer(bAsset ? FString::Printf(TEXT("Das alte Haus kommt zur\u00fcck. Damit es so bleibt, im Content Browser l\u00f6schen: /Game/BuildingKits/Houses/%s"), *Found.Building.ToString()) : FString(TEXT("Das alte Haus kommt zur\u00fcck.")), true);
#endif
}
