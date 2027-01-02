// Towns, villages, harbours and boats as a system. The plan of a town comes from TownPlanner.h
#include "BcsLivingTowns.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Async/Async.h"
#include "BcsLivingForests.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2DArray.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/IPluginManager.h"
#include "LivingLandParts.h"
#include "LivingSettingTexts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace BcsLivingTownParts
{
	/** Villages without a name in the list stand on this grid. */
	constexpr double HamletGrid = 640000.0;

	/** How likely a cell with coast carries a small village. */
	double HamletChance(BcsLiving::EBiome Biome)
	{
		switch (Biome)
		{
		case BcsLiving::EBiome::Polar: return 0.0;
		case BcsLiving::EBiome::Tundra: return 0.12;
		case BcsLiving::EBiome::Desert: return 0.15;
		case BcsLiving::EBiome::Steppe: return 0.2;
		case BcsLiving::EBiome::Boreal: return 0.4;
		case BcsLiving::EBiome::Savanna: return 0.35;
		case BcsLiving::EBiome::Rainforest: return 0.4;
		case BcsLiving::EBiome::Atoll: return 0.35;
		default: return 0.65;
		}
	}

	/** From the letters of the name, so an ordered town looks the same in every game. */
	uint64 OrderKey(FName Source)
	{
		return (1ULL << 63) | FCrc::StrCrc32(*Source.ToString());
	}
	uint64 BuildingKey(FName Source)
	{
		return (3ULL << 62) | (1ULL << 40) | FCrc::StrCrc32(*Source.ToString());
	}
	const FString KitPrefix(TEXT("Kit/"));
}

void UBcsLivingTowns::LookAround()
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	ShipLocation = Living->GetShipLocation();
	CameraLocation = Living->GetCameraLocation();
	SeaLevel = Living->GetSeaLevel();
	WorldWidth = Living->GetWorldWidth();
	ShipLatitude = Living->GetShipLatitude();
	ShipLongitude = Living->GetShipLongitude();
	Biome = Living->GetBiome();
}

void UBcsLivingTowns::StartTowns()
{
	if (!GetLivingWorld())
	{
		return;
	}
	LookAround();
	SeenValues = FVector(TownSize, HamletAmount, HarbourDepth);
	SeenRows = FVector2D(RowStep, RowStepShare);
	BuildingMaterial = GetLivingWorld()->MakeMaterial(TEXT("M_LW_Building"));
	CityMaterial = GetLivingWorld()->MakeMaterial(TEXT("M_LW_City"));
	SeenRealHeight = RealHouseHeight;
	SeenCities = GetCitySwitches();
	LoadCities();
	LoadSettlements();
	ReadBuildingKits();
}

void UBcsLivingTowns::ClearTowns()
{
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		TearDown(*Town);
	}
	Towns.Reset();
	NextTowns = 0.0;
	ClearCities();
}

void UBcsLivingTowns::ApplySwitch()
{
	ClearTowns();
	if (ABcsLivingWorldActor* Living = GetLivingWorld())
	{
		// Trees may grow again where the houses stood
		Living->GetForestSystem()->Replant();
	}
}

// What others order

void UBcsLivingTowns::BuildTown(FName Source, const FBcsTownOrder& Order)
{
	RemoveTown(Source);
	FNamedOrder& Added = Orders.AddDefaulted_GetRef();
	Added.Source = Source;
	Added.Order = Order;
	NextTowns = 0.0;
	if (GetCityPeople(Order.Population) >= BcsLiving::CityPeople)
	{
		// Its neighbours have to give up a part of their ground
		ClearCities();
	}
}

void UBcsLivingTowns::RemoveTown(FName Source)
{
	const FNamedOrder* Old = Orders.FindByPredicate([Source](const FNamedOrder& Known) { return Known.Source == Source; });
	if (Old && GetCityPeople(Old->Order.Population) >= BcsLiving::CityPeople)
	{
		ClearCities();
	}
	Orders.RemoveAll([Source](const FNamedOrder& Known) { return Known.Source == Source; });
	const uint64 Key = BcsLivingTownParts::OrderKey(Source);
	for (int32 Index = Towns.Num() - 1; Index >= 0; --Index)
	{
		if (Towns[Index]->Key == Key)
		{
			const FVector Center = Towns[Index]->Center;
			const double Extent = BcsLiving::TownExtent(Towns[Index]->Input.Population);
			TearDown(*Towns[Index]);
			Towns.RemoveAt(Index);
			// Trees may grow there again. The shore, where the houses stood, lies up to 7 km from the ordered place
			if (ABcsLivingWorldActor* Living = GetLivingWorld())
			{
				Living->GetForestSystem()->MakeRoom(Center, Extent + 700000.0);
			}
		}
	}
}

// Single houses

void UBcsLivingTowns::PlaceBuilding(FName Source, const FBcsBuildingOrder& Order)
{
	RemoveBuilding(Source);
	FNamedBuilding& Added = BuildingOrders.AddDefaulted_GetRef();
	Added.Source = Source;
	Added.Order = Order;
	NextTowns = 0.0;
	UBcsBuildingKit* Kit = nullptr;
	const BcsLiving::FBuildingInput House = MakeBuilding(Source, Order, Kit);
	RenewAround(Order.Location, GetBuildingRadius(House, Kit));
}

void UBcsLivingTowns::RemoveBuilding(FName Source)
{
	const int32 Known = BuildingOrders.IndexOfByPredicate([Source](const FNamedBuilding& Named) { return Named.Source == Source; });
	if (Known == INDEX_NONE)
	{
		return;
	}
	const FBcsBuildingOrder Order = BuildingOrders[Known].Order;
	BuildingOrders.RemoveAt(Known);
	const uint64 Key = BcsLivingTownParts::BuildingKey(Source);
	for (int32 Index = Towns.Num() - 1; Index >= 0; --Index)
	{
		if (Towns[Index]->Key == Key)
		{
			TearDown(*Towns[Index]);
			Towns.RemoveAt(Index);
		}
	}
	UBcsBuildingKit* Kit = nullptr;
	const BcsLiving::FBuildingInput House = MakeBuilding(Source, Order, Kit);
	RenewAround(Order.Location, GetBuildingRadius(House, Kit));
}

FVector2D UBcsLivingTowns::GetBuildingHalfSize(FName Source, const FBcsBuildingOrder& Order)
{
	UBcsBuildingKit* Kit = nullptr;
	const BcsLiving::FBuildingInput House = MakeBuilding(Source, Order, Kit);
	const BcsLiving::FHalfSize Half = BcsLiving::HouseHalfSize(House.Wide, House.Deep, Kit ? Kit->MakeRules().Width : 300.0);
	return FVector2D(Half.X, Half.Y);
}

double UBcsLivingTowns::GetBuildingRadius(const BcsLiving::FBuildingInput& House, const UBcsBuildingKit* Kit)
{
	const BcsLiving::FHalfSize Half = BcsLiving::HouseHalfSize(House.Wide, House.Deep, Kit ? Kit->MakeRules().Width : 300.0);
	return FMath::Sqrt(Half.X * Half.X + Half.Y * Half.Y) + 100.0;
}

BcsLiving::FBuildingInput UBcsLivingTowns::MakeBuilding(FName Source, const FBcsBuildingOrder& Order, UBcsBuildingKit*& OutKit)
{
	ReadBuildingKits();
	const uint32 Seed = Order.Seed != 0 ? static_cast<uint32>(Order.Seed) : FCrc::StrCrc32(*Source.ToString());
	const auto Random = [Seed](int32 Index) { return BcsLiving::Hash01(Index, 31, Seed); };
	BcsLiving::FBuildingInput House;
	House.X = Order.Location.X;
	House.Y = Order.Location.Y;
	House.Yaw = FMath::DegreesToRadians(Order.Yaw);
	House.Style = static_cast<int32>(Order.Style);
	House.Kind = static_cast<BcsLiving::EHouseKind>(Order.Kind);
	House.Seed = Seed;
	OutKit = nullptr;
	if (Order.Kit != NAME_None)
	{
		OutKit = FindKit(Order.Kit);
		if (!OutKit || OutKit->FindProblems().Num() > 0)
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("No house can be built from the kit %s, the built-in parts stand in. bcs.Towns.Kits says why."), *Order.Kit.ToString());
			OutKit = nullptr;
		}
	}
	else
	{
		std::vector<BcsLiving::FKitRules> Rules;
		TArray<UBcsBuildingKit*> Owners;
		for (const TObjectPtr<UBcsBuildingKit>& Kit : BuildingKits)
		{
			if (Kit && Kit->Towns.Num() == 0)
			{
				Rules.push_back(Kit->MakeRules());
				Owners.Add(Kit.Get());
			}
		}
		const int32 Picked = BcsLiving::PickKit(Rules, House.Style, House.Kind, Random(1));
		OutKit = Picked >= 0 ? Owners[Picked] : nullptr;
	}
	const int32 Floors = Order.Floors > 0 ? Order.Floors : 1 + static_cast<int32>(Random(4) * 3.99);
	if (OutKit)
	{
		const BcsLiving::FKitRules Rules = OutKit->MakeRules();
		const BcsLiving::FHouseSpec Spec = BcsLiving::SizeHouse(Rules, Random(2), Random(3), Floors, false, 0);
		House.Wide = Order.Wide > 0 ? Order.Wide : Spec.Wide;
		House.Deep = Order.Deep > 0 && BcsLiving::CanBuild(Rules, Order.Deep) ? Order.Deep : Spec.Deep;
		House.Floors = Order.Floors > 0 ? Order.Floors : Spec.Floors;
	}
	else
	{
		House.Wide = Order.Wide > 0 ? Order.Wide : 2 + static_cast<int32>(Random(2) * 2.99);
		House.Deep = Order.Deep > 0 ? Order.Deep : 2 + static_cast<int32>(Random(3) * 2.4);
		House.Deep = BcsLiving::StyleIsFlat(House.Style) ? House.Deep : FMath::Clamp(House.Deep, 2, 4);
		House.Floors = Floors;
	}
	House.Wide = FMath::Clamp(House.Wide, 1, 40);
	House.Deep = FMath::Clamp(House.Deep, 1, 40);
	House.Floors = FMath::Clamp(House.Floors, 1, 40);
	return House;
}

bool UBcsLivingTowns::PlanBuilding(FBcsTown& Town)
{
	BcsLiving::FBuildingInput House = *Town.Building;
	const UBcsBuildingKit* Kit = FindKit(Town.BuildingKit);
	const BcsLiving::FKitRules Rules = Kit ? Kit->MakeRules() : BcsLiving::FKitRules();
	const BcsLiving::FHalfSize Half = BcsLiving::HouseHalfSize(House.Wide, House.Deep, Rules.Width);
	const FVector Ahead(FMath::Cos(House.Yaw), FMath::Sin(House.Yaw), 0.0);
	const FVector Across(-Ahead.Y, Ahead.X, 0.0);
	constexpr int32 Steps = 4;
	House.Z = -1.0e9;
	for (int32 Look = 0; Look < (Steps + 1) * (Steps + 1); ++Look)
	{
		double Height = 0.0;
		double Shore = 0.0;
		const double A = Half.X * (2.0 * (Look % (Steps + 1)) / Steps - 1.0);
		const double B = Half.Y * (2.0 * (Look / (Steps + 1)) / Steps - 1.0);
		if (!GetLivingWorld()->ReadGround(FVector(House.X, House.Y, SeaLevel) + Ahead * A + Across * B, Height, Shore))
		{
			return false;
		}
		House.Z = FMath::Max(House.Z, Height);
	}
	Town.Input.X = House.X;
	Town.Input.Y = House.Y;
	const BcsLiving::FGroundGrid NoGround;
	Town.Result = MakeShared<BcsLiving::FTownPlan>(BcsLiving::FTownPlanner(Town.Input, NoGround).BuildOne(House, Kit ? &Rules : nullptr));
	return true;
}

// Own building kits

void UBcsLivingTowns::ReadBuildingKits()
{
	if (bKitsRead)
	{
		return;
	}
	bKitsRead = true;
	BuildingKits.Reset();
	OwnBuildings.Reset();
	TArray<FAssetData> Found;
	IAssetRegistry::GetChecked().GetAssetsByPath(FName(TEXT("/Game/BuildingKits")), Found, true);
	for (const FAssetData& Asset : Found)
	{
		if (Asset.AssetClassPath == UBcsOwnBuilding::StaticClass()->GetClassPathName())
		{
			if (UBcsOwnBuilding* House = Cast<UBcsOwnBuilding>(Asset.GetAsset()))
			{
				OwnBuildings.Add(House);
			}
			continue;
		}
		// Everything else in the folder belongs to a kit and is loaded with it
		if (Asset.AssetClassPath != UBcsBuildingKit::StaticClass()->GetClassPathName())
		{
			continue;
		}
		if (UBcsBuildingKit* Kit = Cast<UBcsBuildingKit>(Asset.GetAsset()))
		{
			BuildingKits.Add(Kit);
			for (const FString& Problem : Kit->FindProblems())
			{
				UE_LOG(LogBcsLivingWorld, Warning, TEXT("Building kit %s is not used: %s"), *Kit->GetName(), *Problem);
			}
		}
	}
	// Not TArray::Sort, which hands over objects instead of pointers
	std::sort(BuildingKits.GetData(), BuildingKits.GetData() + BuildingKits.Num(), [](const TObjectPtr<UBcsBuildingKit>& A, const TObjectPtr<UBcsBuildingKit>& B) { return A->GetName() < B->GetName(); });
	KitRules.clear();
	for (const TObjectPtr<UBcsBuildingKit>& Kit : BuildingKits)
	{
		KitRules.push_back(Kit->MakeRules());
	}
}

UBcsBuildingKit* UBcsLivingTowns::FindKit(FName Name) const
{
	const TObjectPtr<UBcsBuildingKit>* Found = BuildingKits.FindByPredicate([Name](const TObjectPtr<UBcsBuildingKit>& Kit) { return Kit && Kit->GetFName() == Name; });
	return Found ? Found->Get() : nullptr;
}

TArray<UBcsBuildingKit*> UBcsLivingTowns::GetBuildingKits()
{
	ReadBuildingKits();
	TArray<UBcsBuildingKit*> Kits;
	for (const TObjectPtr<UBcsBuildingKit>& Kit : BuildingKits)
	{
		Kits.Add(Kit.Get());
	}
	return Kits;
}

void UBcsLivingTowns::ReloadBuildingKits()
{
	bKitsRead = false;
	ReadBuildingKits();
	ClearTowns();
	if (ABcsLivingWorldActor* Living = GetLivingWorld())
	{
		Living->RebuildQuays();
	}
}

void UBcsLivingTowns::KeepFree(FName Source, FVector Location, double Radius)
{
	FNamedArea* Area = FreeAreas.FindByPredicate([Source](const FNamedArea& Known) { return Known.Source == Source; });
	if (!Area)
	{
		Area = &FreeAreas.AddDefaulted_GetRef();
		Area->Source = Source;
	}
	else
	{
		RenewAround(Area->Location, Area->Radius);
	}
	Area->Location = Location;
	Area->Radius = FMath::Max(Radius, 0.0);
	RenewAround(Area->Location, Area->Radius);
}

void UBcsLivingTowns::ReleaseArea(FName Source)
{
	const int32 Index = FreeAreas.IndexOfByPredicate([Source](const FNamedArea& Known) { return Known.Source == Source; });
	if (Index != INDEX_NONE)
	{
		const FNamedArea Area = FreeAreas[Index];
		FreeAreas.RemoveAt(Index);
		RenewAround(Area.Location, Area.Radius);
	}
}

void UBcsLivingTowns::KeepAllFree(FName Source, const TArray<FVector>& Circles, bool bOnlyGround)
{
	// All of them count as one change
	FBox Around(ForceInit);
	const auto Include = [&Around](const FVector& Location, double Radius)
	{
		Around += FVector(Location.X - Radius, Location.Y - Radius, 0.0);
		Around += FVector(Location.X + Radius, Location.Y + Radius, 0.0);
	};
	for (int32 Index = FreeAreas.Num() - 1; Index >= 0; --Index)
	{
		if (FreeAreas[Index].Source == Source)
		{
			Include(FreeAreas[Index].Location, FreeAreas[Index].Radius);
			FreeAreas.RemoveAt(Index);
		}
	}
	for (const FVector& Circle : Circles)
	{
		FNamedArea& Area = FreeAreas.AddDefaulted_GetRef();
		Area.Source = Source;
		Area.Location = FVector(Circle.X, Circle.Y, 0.0);
		Area.Radius = FMath::Max(Circle.Z, 0.0);
		Area.bOnlyGround = bOnlyGround;
		Include(Area.Location, Area.Radius);
	}
	if (Around.IsValid)
	{
		RenewAround((Around.Min + Around.Max) * 0.5, FVector::Dist2D(Around.Min, Around.Max) * 0.5);
	}
}

void UBcsLivingTowns::RenewTowns(const FVector& Location, double Radius)
{
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (!Town->Building.IsValid() && !Town->Input.bOnlyWater && FVector::Dist2D(Town->Center, Location) < Radius + 800000.0)
		{
			Town->bRenew = true;
		}
	}
}

void UBcsLivingTowns::RenewTownsAt(const FVector& Location, double Radius)
{
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		const bool bHouses = !Town->Building.IsValid() && !Town->Input.bOnlyWater && !Town->Input.bOnlyHarbour;
		// Before that nothing is planned yet
		const bool bPlaced = Town->Stage != FBcsTown::EStage::FindShore && Town->Stage != FBcsTown::EStage::Failed;
		if (bHouses && bPlaced && FVector::Dist2D(FVector(Town->Input.X, Town->Input.Y, 0.0), Location) < Radius + BcsLiving::TownExtent(Town->Input.Population))
		{
			Town->bRenew = true;
		}
	}
}

double UBcsLivingTowns::FindSettlement(double Latitude, double Longitude, int32& OutStyle) const
{
	double Nearest = 1.0e18;
	for (const FBcsSettlement& Place : Settlements)
	{
		const double North = Place.Latitude - Latitude;
		const double East = std::remainder(Place.Longitude - Longitude, 360.0) * FMath::Cos(FMath::DegreesToRadians(Latitude));
		const double Way = FMath::Sqrt(North * North + East * East) * 111.2;
		if (Way < Nearest)
		{
			Nearest = Way;
			OutStyle = Place.Style;
		}
	}
	return Nearest;
}

void UBcsLivingTowns::RenewAround(const FVector& Location, double Radius)
{
	ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living)
	{
		return;
	}
	const FVector Middle = Living->ToNearest(Location);
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		// While a plan is on its way in the background, the town finishes first and is looked at again then
		if (FVector::Dist2D(Town->Center, Middle) < Radius + BcsLiving::TownExtent(Town->Input.Population) + 100000.0)
		{
			Town->bRenew = true;
		}
	}
	RenewCities(Middle, Radius);
	Living->GetForestSystem()->MakeRoom(Middle, Radius);
}

bool UBcsLivingTowns::IsKeptFree(double X, double Y) const
{
	for (const FNamedArea& Area : FreeAreas)
	{
		const FVector Middle = GetLivingWorld()->ToNearest(Area.Location);
		if (!Area.bOnlyGround && FMath::Square(X - Middle.X) + FMath::Square(Y - Middle.Y) < FMath::Square(Area.Radius))
		{
			return true;
		}
	}
	return false;
}

TArray<FVector> UBcsLivingTowns::GetFreeAreas() const
{
	TArray<FVector> Areas;
	for (const FNamedArea& Area : FreeAreas)
	{
		const FVector Middle = GetLivingWorld()->ToNearest(Area.Location);
		Areas.Emplace(Middle.X, Middle.Y, Area.Radius);
	}
	return Areas;
}

void UBcsLivingTowns::SetOwnPart(FName Part, UStaticMesh* Mesh)
{
	if (Mesh)
	{
		OwnParts.Add(Part, Mesh);
	}
	else
	{
		OwnParts.Remove(Part);
	}
	ClearTowns();
	if (ABcsLivingWorldActor* Living = GetLivingWorld())
	{
		// Docks use the same parts
		Living->RebuildQuays();
	}
}

UStaticMesh* UBcsLivingTowns::OwnPart(const FString& Name) const
{
	FString KitName;
	FString Module;
	if (Name.StartsWith(BcsLivingTownParts::KitPrefix))
	{
		if (Name.RightChop(BcsLivingTownParts::KitPrefix.Len()).Split(TEXT("/"), &KitName, &Module))
		{
			const UBcsBuildingKit* Kit = FindKit(FName(*KitName));
			const TObjectPtr<UStaticMesh>* Mesh = Kit ? Kit->Modules.Find(FName(*Module)) : nullptr;
			return Mesh ? Mesh->Get() : nullptr;
		}
		return nullptr;
	}
	const FString Prefix(TEXT("SM_LW_"));
	const TObjectPtr<UStaticMesh>* Found = OwnParts.Find(FName(*(Name.StartsWith(Prefix) ? Name.RightChop(Prefix.Len()) : Name)));
	return Found ? Found->Get() : nullptr;
}

UStaticMesh* UBcsLivingTowns::FindStructure(const FString& Name, int32 Style, const FString& Place, double X, double Y) const
{
	if (UStaticMesh* Own = OwnPart(Name))
	{
		return Own;
	}
	const BcsLiving::ESlot Slot = BcsLiving::StructureSlot(TCHAR_TO_UTF8(*Name));
	if (Slot == BcsLiving::ESlot::Count)
	{
		return nullptr;
	}
	std::vector<const BcsLiving::FKitRules*> Rules;
	TArray<const UBcsBuildingKit*> Owners;
	for (int32 Index = 0; Index < BuildingKits.Num() && Index < static_cast<int32>(KitRules.size()); ++Index)
	{
		const UBcsBuildingKit* Kit = BuildingKits[Index];
		if (Kit && KitRules[Index].Has(Slot) && Kit->FitsTown(Place))
		{
			Rules.push_back(&KitRules[Index]);
			Owners.Add(Kit);
		}
	}
	if (Owners.Num() == 0)
	{
		return nullptr;
	}
	// All pieces of a tower stand at the same place and get the same choice
	const int64 PlaceX = FMath::RoundToInt(X);
	const int64 PlaceY = FMath::RoundToInt(Y);
	const int32 Chosen = BcsLiving::PickStructureKit(Rules, Style, Slot, BcsLiving::Hash01(PlaceX, PlaceY, 83));
	if (Chosen < 0)
	{
		return nullptr;
	}
	const std::string Module = BcsLiving::PickModule(*Rules[Chosen], Slot, BcsLiving::Hash01(PlaceX, PlaceY, 89));
	const TObjectPtr<UStaticMesh>* Mesh = Owners[Chosen]->Modules.Find(FName(*BcsLivingLand::ToString(Module)));
	return Mesh ? Mesh->Get() : nullptr;
}

std::vector<BcsLiving::FDockExtra> UBcsLivingTowns::FindHarbourExtras(int32 Style, const FString& Place) const
{
	std::vector<BcsLiving::FDockExtra> Out;
	for (int32 Index = 0; Index < BuildingKits.Num() && Index < static_cast<int32>(KitRules.size()); ++Index)
	{
		const UBcsBuildingKit* Kit = BuildingKits[Index];
		const BcsLiving::FKitRules& Rules = KitRules[Index];
		if (!Kit || Rules.Share <= 0.0 || (Rules.Styles >> Style & 1u) == 0 || !Kit->FitsTown(Place))
		{
			continue;
		}
		for (const std::string& Module : Rules.Modules[static_cast<size_t>(BcsLiving::ESlot::HarbourExtra)])
		{
			const TObjectPtr<UStaticMesh>* Mesh = Kit->Modules.Find(FName(*BcsLivingLand::ToString(Module)));
			if (Mesh && Mesh->Get())
			{
				// OwnPart finds the mesh by this name
				const FBox Box = Mesh->Get()->GetBounds().GetBox();
				Out.push_back({ TCHAR_TO_UTF8(*(BcsLivingTownParts::KitPrefix + Kit->GetName() + TEXT("/") + BcsLivingLand::ToString(Module))), Box.Min.X, Box.Max.X, Box.Min.Y, Box.Max.Y, Box.Max.Z, Rules.Share });
			}
		}
	}
	// The planner spreads them by their number, so it must not depend on what was loaded first
	std::sort(Out.begin(), Out.end(), [](const BcsLiving::FDockExtra& A, const BcsLiving::FDockExtra& B) { return A.Name < B.Name; });
	return Out;
}

TMap<UStaticMesh*, TArray<int32>> UBcsLivingTowns::SplitStructures(const FString& Name, int32 Style, const FString& Place, const TArray<FTransform>& Transforms) const
{
	TMap<UStaticMesh*, TArray<int32>> Groups;
	for (int32 Index = 0; Index < Transforms.Num(); ++Index)
	{
		const FVector Where = Transforms[Index].GetLocation();
		Groups.FindOrAdd(FindStructure(Name, Style, Place, Where.X, Where.Y)).Add(Index);
	}
	return Groups;
}

TArray<TSharedPtr<BcsLiving::FTownPlan>> UBcsLivingTowns::GetPlans() const
{
	TArray<TSharedPtr<BcsLiving::FTownPlan>> Plans;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->Result.IsValid())
		{
			Plans.Add(Town->Result);
		}
	}
	return Plans;
}

void UBcsLivingTowns::LoadSettlements()
{
	Settlements.Reset();
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BcsLivingWorld"));
	FString Text;
	if (!Plugin.IsValid() || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), TEXT("settlements.json"))))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("The list of settlements is missing, only villages without a name are built."));
		return;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	const TArray<TSharedPtr<FJsonValue>>* Places = nullptr;
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !Root->TryGetArrayField(TEXT("orte"), Places))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("The list of settlements cannot be read."));
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : *Places)
	{
		const TArray<TSharedPtr<FJsonValue>>& Fields = Value->AsArray();
		if (Fields.Num() < 6)
		{
			continue;
		}
		FBcsSettlement Place;
		Place.Name = Fields[0]->AsString();
		Place.Latitude = Fields[1]->AsNumber();
		Place.Longitude = Fields[2]->AsNumber();
		Place.Population = Fields[3]->AsNumber();
		Place.Style = static_cast<int32>(Fields[4]->AsNumber());
		Place.bPort = Fields[5]->AsNumber() > 0.5;
		if (Fields.Num() >= 8)
		{
			Place.HarbourLatitude = Fields[6]->AsNumber();
			Place.HarbourLongitude = Fields[7]->AsNumber();
		}
		Settlements.Add(Place);
	}
}

void UBcsLivingTowns::UpdateTowns()
{
	LookAround();
	if (!GetLivingWorld()->KnowsGround() || !BuildingMaterial)
	{
		return;
	}
	UpdateCities();
	const double Now = GetWorld()->GetTimeSeconds();
	// A slider that still moves must not build a new town for every step
	const FVector Wanted(TownSize, HamletAmount, HarbourDepth);
	const FVector2D Rows(RowStep, RowStepShare);
	if (Wanted != SeenValues || Rows != SeenRows)
	{
		SeenValues = Wanted;
		SeenRows = Rows;
		RebuildAt = Now + 0.7;
	}
	if (GetCitySwitches() != SeenCities)
	{
		// Made up houses stand where the real ones are missing
		SeenCities = GetCitySwitches();
		RebuildAt = Now;
	}
	if (RebuildAt > 0.0 && Now >= RebuildAt)
	{
		RebuildAt = 0.0;
		ClearTowns();
	}
	if (Now >= NextTowns)
	{
		NextTowns = Now + 1.5;
		CollectTowns();
	}
	// One town at a time, the nearest first
	FBcsTown* Next = nullptr;
	double Nearest = 0.0;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->Stage == FBcsTown::EStage::Done || (Town->Stage == FBcsTown::EStage::Failed || Town->Stage == FBcsTown::EStage::FindShore ? Now < Town->RetryAt : false))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Town->Center, ShipLocation) * (Town->Stage == FBcsTown::EStage::FindShore || Town->Stage == FBcsTown::EStage::Failed ? 1.0 : 0.0);
		if (!Next || Distance < Nearest)
		{
			Next = Town.Get();
			Nearest = Distance;
		}
	}
	if (Next)
	{
		StepTown(*Next);
	}

	// Finer land may lie higher or lower than what the houses were put on
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->bRenew && Town->Stage == FBcsTown::EStage::Done)
		{
			Town->bRenew = false;
			Town->Stage = FBcsTown::EStage::FindShore;
			Town->RetryAt = 0.0;
			break;
		}
		if (Town->Stage != FBcsTown::EStage::Done || Now < Town->NextCheck)
		{
			continue;
		}
		Town->NextCheck = Now + 4.0;
		int32 Off = 0;
		for (const FVector& Check : Town->Checks)
		{
			double Height = 0.0;
			double Shore = 0.0;
			Off += GetLivingWorld()->ReadGround(Check, Height, Shore) && FMath::Abs(Height - Check.Z) > 70.0 ? 1 : 0;
		}
		// Another ship may need more water. Waves move the draft a little, that is no reason
		const double Needed = GetNeededDepth();
		const bool bShallow = Town->Result.IsValid() && !Town->Result->Basins.empty() && (Needed > Town->Result->HarbourDepth + 50.0 || Needed < Town->Result->HarbourDepth - 300.0);
		if (Off * 4 > Town->Checks.Num() || bShallow || HasTownCoastChanged(*Town))
		{
			Town->Stage = FBcsTown::EStage::FindShore;
			Town->RetryAt = 0.0;
		}
		break;
	}
}

void UBcsLivingTowns::CollectTowns()
{
	const double Range = TownRange * 100000.0;
	for (int32 Index = Towns.Num() - 1; Index >= 0; --Index)
	{
		const double Distance = FVector::Dist2D(GetLivingWorld()->ToNearest(Towns[Index]->Center), ShipLocation);
		if (Distance > Range * 1.35 && Towns[Index]->Stage != FBcsTown::EStage::Plan)
		{
			TearDown(*Towns[Index]);
			Towns.RemoveAt(Index);
		}
	}
	const auto Knows = [this](uint64 Key)
	{
		return Towns.ContainsByPredicate([Key](const TSharedPtr<FBcsTown>& Town) { return Town->Key == Key; });
	};
	// What somebody has ordered comes before the list
	for (const FNamedOrder& Named : Orders)
	{
		const FVector Location = GetLivingWorld()->ToNearest(Named.Order.Location);
		const uint64 Key = BcsLivingTownParts::OrderKey(Named.Source);
		if (Knows(Key) || FVector::Dist2D(Location, ShipLocation) > Range)
		{
			continue;
		}
		const TSharedPtr<FBcsTown> Town = MakeShared<FBcsTown>();
		Town->Name = Named.Order.Name.IsEmpty() ? Named.Source.ToString() : Named.Order.Name;
		Town->Key = Key;
		Town->Center = Location;
		Town->Input.Style = static_cast<int32>(Named.Order.Style);
		Town->Input.Population = FMath::Clamp(Named.Order.Population, 60.0, 5000000.0) * TownSize;
		Town->Input.bPort = Named.Order.bPort;
		Town->Input.bOnlyWater = Named.Order.bOnlyWater;
		Town->Input.bOnlyHarbour = Named.Order.bOnlyHarbour;
		Town->Input.QuayLength = Named.Order.QuayLength;
		Town->OwnArea = Named.Order.OwnArea;
		Town->Input.Arrangement = Named.Order.Arrangement;
		Town->Input.Seed = static_cast<uint32>(Key & 0xffffffff);
		Towns.Add(Town);
	}
	for (const FNamedBuilding& Named : BuildingOrders)
	{
		const FVector Location = GetLivingWorld()->ToNearest(Named.Order.Location);
		const uint64 Key = BcsLivingTownParts::BuildingKey(Named.Source);
		if (Knows(Key) || FVector::Dist2D(Location, ShipLocation) > Range)
		{
			continue;
		}
		FBcsBuildingOrder Order = Named.Order;
		Order.Location = Location;
		UBcsBuildingKit* Kit = nullptr;
		const TSharedPtr<FBcsTown> Town = MakeShared<FBcsTown>();
		Town->Building = MakeShared<BcsLiving::FBuildingInput>(MakeBuilding(Named.Source, Order, Kit));
		Town->BuildingKit = Kit ? Kit->GetFName() : NAME_None;
		Town->Name = Named.Source.ToString();
		Town->Key = Key;
		Town->Center = Location;
		Town->Input.Style = Town->Building->Style;
		Town->Input.Population = 1.0;
		Town->Input.Seed = Town->Building->Seed;
		Towns.Add(Town);
	}
	const double Degrees = Range / 100000.0 / 111.0 / FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(ShipLatitude))) * 1.2;
	int32 NearestStyle = 0;
	double NearestPlace = 1e18;
	for (int32 Index = 0; Index < Settlements.Num(); ++Index)
	{
		const FBcsSettlement& Place = Settlements[Index];
		const double North = Place.Latitude - ShipLatitude;
		const double East = std::remainder(Place.Longitude - ShipLongitude, 360.0) * FMath::Cos(FMath::DegreesToRadians(ShipLatitude));
		const double Far = North * North + East * East;
		if (Far < NearestPlace)
		{
			NearestPlace = Far;
			NearestStyle = Place.Style;
		}
		if (FMath::Abs(North) > Degrees || FMath::Abs(East) > Degrees || Knows(Index + 1))
		{
			continue;
		}
		FVector Location;
		const bool bHarbour = Place.HarbourLatitude != 0.0 || Place.HarbourLongitude != 0.0;
		if (!GetLivingWorld()->ToWorld(bHarbour ? Place.HarbourLatitude : Place.Latitude, bHarbour ? Place.HarbourLongitude : Place.Longitude, Location))
		{
			return;
		}
		Location = GetLivingWorld()->ToNearest(Location);
		if (FVector::Dist2D(Location, ShipLocation) > Range || IsKeptFree(Location.X, Location.Y))
		{
			continue;
		}
		const TSharedPtr<FBcsTown> Town = MakeShared<FBcsTown>();
		Town->Name = Place.Name;
		Town->Key = Index + 1;
		Town->Center = Location;
		Town->Input.Style = Place.Style;
		Town->Input.Population = FMath::Max(Place.Population, 400.0) * TownSize;
		Town->Input.bPort = Place.bPort;
		Town->Input.Seed = static_cast<uint32>(Index * 7919 + 13);
		Towns.Add(Town);
	}
	// Villages in between
	const double RingY = WorldWidth > 0.0 ? BcsLiving::Wrap(ShipLocation.Y + WorldWidth * 0.5, WorldWidth) - WorldWidth * 0.5 : ShipLocation.Y;
	const int64 CellX = static_cast<int64>(FMath::FloorToDouble(ShipLocation.X / BcsLivingTownParts::HamletGrid));
	const int64 CellY = static_cast<int64>(FMath::FloorToDouble(RingY / BcsLivingTownParts::HamletGrid));
	for (int64 X = CellX - 1; X <= CellX + 1; ++X)
	{
		for (int64 Y = CellY - 1; Y <= CellY + 1; ++Y)
		{
			const uint64 Key = (1ULL << 62) | BcsLiving::HashBits(static_cast<uint64>(X) * 73856093ULL ^ static_cast<uint64>(Y) * 19349663ULL) >> 3;
			if (Knows(Key) || BcsLiving::Hash01(X, Y, 501) > HamletAmount * BcsLivingTownParts::HamletChance(Biome))
			{
				continue;
			}
			const FVector Location((X + 0.2 + 0.6 * BcsLiving::Hash01(X, Y, 502)) * BcsLivingTownParts::HamletGrid, (Y + 0.2 + 0.6 * BcsLiving::Hash01(X, Y, 503)) * BcsLivingTownParts::HamletGrid + ShipLocation.Y - RingY, SeaLevel);
			const bool bTooNear = Towns.ContainsByPredicate([&Location](const TSharedPtr<FBcsTown>& Town)
			{
				return !Town->Building.IsValid() && FVector::Dist2D(Town->Center, Location) < 200000.0 + BcsLiving::TownExtent(Town->Input.Population) * 1.3;
			});
			if (bTooNear || FVector::Dist2D(Location, ShipLocation) > Range || IsKeptFree(Location.X, Location.Y) || IsRealCity(Location.X, Location.Y))
			{
				continue;
			}
			const TSharedPtr<FBcsTown> Town = MakeShared<FBcsTown>();
			Town->Name = TEXT("Village");
			Town->Key = Key;
			Town->Center = Location;
			Town->Input.Style = NearestStyle;
			Town->Input.Population = (120.0 + 1500.0 * FMath::Pow(BcsLiving::Hash01(X, Y, 504), 2.0)) * TownSize;
			Town->Input.Seed = static_cast<uint32>(Key & 0xffffffff);
			Towns.Add(Town);
		}
	}
}

bool UBcsLivingTowns::HasTownCoastChanged(const FBcsTown& Town) const
{
	// Farther away the land gets coarser again, that is no reason to move a harbour
	if (Town.Building.IsValid() || FVector::Dist2D(GetLivingWorld()->ToNearest(Town.Center), ShipLocation) > Town.PlannedFrom + 50000.0)
	{
		return false;
	}
	FVector Shore;
	if (FindTownShore(Town.Center, Shore) && FVector::Dist2D(Shore, FVector(Town.Input.X, Town.Input.Y, Shore.Z)) > 3000.0)
	{
		return true;
	}
	return BcsLiving::HasCoastChanged(Town.CoastChecks, [this](double X, double Y, double& OutShore)
	{
		double Height = 0.0;
		return GetLivingWorld()->ReadGround(FVector(X, Y, SeaLevel), Height, OutShore);
	});
}

bool UBcsLivingTowns::FindTownShore(const FVector& Start, FVector& OutShore) const
{
	const auto Descend = [this](FVector At, FVector& OutPlace)
	{
		for (int32 Try = 0; Try < 24; ++Try)
		{
			double Height = 0.0;
			double Shore = 0.0;
			double North = 0.0;
			double South = 0.0;
			double East = 0.0;
			double West = 0.0;
			constexpr double E = 1500.0;
			if (!GetLivingWorld()->ReadGround(At, Height, Shore) || !GetLivingWorld()->ReadGround(At + FVector(E, 0.0, 0.0), Height, North) || !GetLivingWorld()->ReadGround(At - FVector(E, 0.0, 0.0), Height, South)
				|| !GetLivingWorld()->ReadGround(At + FVector(0.0, E, 0.0), Height, East) || !GetLivingWorld()->ReadGround(At - FVector(0.0, E, 0.0), Height, West))
			{
				return false;
			}
			if (FMath::Abs(Shore) < 150.0)
			{
				OutPlace = At;
				return true;
			}
			const FVector Inland = FVector(North - South, East - West, 0.0).GetSafeNormal();
			if (Inland.IsNearlyZero())
			{
				return false;
			}
			At -= Inland * FMath::Clamp(Shore * 0.9, -15000.0, 15000.0);
		}
		return false;
	};
	// The center of a town lies up to a few km inland, the distance to the shore is only known up to 600 m
	for (double Radius = 0.0; Radius < 700000.0; Radius += Radius < 200000.0 ? 40000.0 : 80000.0)
	{
		const int32 Looks = Radius < 1.0 ? 1 : 16;
		double Best = 58000.0;
		FVector From = FVector::ZeroVector;
		for (int32 Look = 0; Look < Looks; ++Look)
		{
			const double Angle = Look * UE_DOUBLE_TWO_PI / Looks;
			const FVector At = Start + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Radius;
			double Height = 0.0;
			double Shore = 0.0;
			if (GetLivingWorld()->ReadGround(At, Height, Shore) && FMath::Abs(Shore) < Best)
			{
				Best = FMath::Abs(Shore);
				From = At;
			}
		}
		if (Best < 57000.0 && Descend(From, OutShore))
		{
			return true;
		}
	}
	return false;
}

void UBcsLivingTowns::StepTown(FBcsTown& Town)
{
	const double Now = GetWorld()->GetTimeSeconds();
	switch (Town.Stage)
	{
	case FBcsTown::EStage::Failed:
	case FBcsTown::EStage::FindShore:
	{
		if (Town.Building.IsValid())
		{
			if (!PlanBuilding(Town))
			{
				Town.Stage = FBcsTown::EStage::Failed;
				Town.RetryAt = Now + 3.0;
				return;
			}
			PrepareSpawn(Town);
			return;
		}
		FVector Shore;
		if (!FindTownShore(Town.Center, Shore))
		{
			// The land there may not be built yet
			Town.Stage = FBcsTown::EStage::Failed;
			Town.RetryAt = Now + 6.0 + FMath::FRand() * 4.0;
			return;
		}
		Town.Input.X = Shore.X;
		Town.Input.Y = Shore.Y;
		const double Radius = FMath::Min(BcsLiving::TownExtent(Town.Input.Population) * 1.05 + 24000.0, 230000.0);
		Town.Grid = MakeShared<BcsLiving::FGroundGrid>();
		Town.Grid->Reset(Shore.X, Shore.Y, Radius, FMath::Clamp(Radius / 130.0, 1000.0, 1700.0));
		Town.Cursor = 0;
		Town.WallsUntil = Now + 10.0;
		Town.Stage = FBcsTown::EStage::Sample;
		return;
	}
	case FBcsTown::EStage::Sample:
	{
		BcsLiving::FGroundGrid& Grid = *Town.Grid;
		const int32 Count = Grid.CountX * Grid.CountY;
		const double Until = FPlatformTime::Seconds() + 0.0015;
		while (Town.Cursor < Count)
		{
			for (int32 Step = 0; Step < 32 && Town.Cursor < Count; ++Step, ++Town.Cursor)
			{
				const FVector At(Grid.MinX + (Town.Cursor % Grid.CountX) * Grid.Step, Grid.MinY + (Town.Cursor / Grid.CountX) * Grid.Step, SeaLevel);
				double Height = 0.0;
				double Shore = 0.0;
				if (GetLivingWorld()->ReadGround(At, Height, Shore))
				{
					Grid.Height[Town.Cursor] = static_cast<float>(Height);
					Grid.Shore[Town.Cursor] = static_cast<float>(Shore);
				}
			}
			if (FPlatformTime::Seconds() > Until)
			{
				return;
			}
		}
		if (Town.Input.bPort || Town.Input.Population >= 9000.0)
		{
			Town.Input.Walls = BcsLiving::FTownWalls();
			if (!GetLivingWorld()->ReadQuayWalls(FVector(Town.Input.X, Town.Input.Y, SeaLevel), Town.Input.Walls) && Now < Town.WallsUntil)
			{
				// The map around is still loading
				return;
			}
		}
		Town.CoastChecks = BcsLiving::TakeCoastChecks(Grid, Town.Input.X, Town.Input.Y);
		Town.PlannedFrom = FVector::Dist2D(GetLivingWorld()->ToNearest(Town.Center), ShipLocation);
		Town.Input.HarbourDepth = GetNeededDepth();
		const FBcsShipView View = GetLivingWorld()->GetShipView();
		Town.Input.ShipHalfLength = View.HalfLength;
		Town.Input.ShipHalfWidth = View.HalfWidth;
		const TSharedPtr<BcsLiving::FGroundGrid> Ground = Town.Grid;
		BcsLiving::FTownInput Input = Town.Input;
		CollectFreeAreas(Input.KeepFree, Town.OwnArea);
		Input.IsReal = GetCityArea();
		Input.bRows = !IsMadeCity(Input.X, Input.Y);
		for (const FTownModel& Model : CollectTownModels(Town))
		{
			BcsLiving::FGoneHouse Gone;
			Gone.X = Model.Place.X;
			Gone.Y = Model.Place.Y;
			if (Model.House.Mesh)
			{
				const FBoxSphereBounds Bounds = Model.House.Mesh->GetBounds();
				const double Scale = FMath::Clamp(Model.House.Scale, 0.01, 100.0);
				const FVector Middle = Model.House.Offset + FRotator(0.0, Model.House.Yaw, 0.0).RotateVector(Model.House.bCenter ? FVector::ZeroVector : Bounds.Origin * Scale);
				Gone.ModelX = Gone.X + Middle.X;
				Gone.ModelY = Gone.Y + Middle.Y;
				Gone.ModelYaw = FMath::DegreesToRadians(Model.House.Yaw);
				Gone.HalfX = Bounds.BoxExtent.X * Scale;
				Gone.HalfY = Bounds.BoxExtent.Y * Scale;
			}
			Input.Gone.push_back(Gone);
			for (const FName Other : Model.House.Others)
			{
				FVector2D Place;
				if (ReadTownHouseName(Town, Other, Place))
				{
					BcsLiving::FGoneHouse Also;
					Also.X = Place.X;
					Also.Y = Place.Y;
					Input.Gone.push_back(Also);
				}
			}
		}
		for (const TObjectPtr<UBcsBuildingKit>& Kit : BuildingKits)
		{
			if (Kit && Kit->FitsTown(Town.Name))
			{
				Input.Kits.push_back(Kit->MakeRules());
			}
		}
		Input.Extras = FindHarbourExtras(Input.Style, Town.Name);
		Input.RowStep = FMath::Clamp(RowStep, -3.0, 3.0) * 100.0;
		Input.RowStepShare = RowStepShare;
		Town.Work = Async(EAsyncExecution::ThreadPool, [Ground, Input]() -> TSharedPtr<BcsLiving::FTownPlan>
		{
			BcsLiving::FTownPlanner Planner(Input, *Ground);
			return MakeShared<BcsLiving::FTownPlan>(Planner.Build());
		});
		Town.Stage = FBcsTown::EStage::Plan;
		return;
	}
	case FBcsTown::EStage::Plan:
	{
		if (!Town.Work.IsReady())
		{
			return;
		}
		Town.Result = Town.Work.Get();
		Town.Work = TFuture<TSharedPtr<BcsLiving::FTownPlan>>();
		Town.Grid.Reset();
		if (!Town.Result.IsValid() || (Town.Result->Parts.empty() && !Town.Input.bOnlyWater && !IsRealCity(Town.Input.X, Town.Input.Y)))
		{
			// Nothing may stand there any more
			TearDown(Town);
			Town.Stage = FBcsTown::EStage::Failed;
			Town.RetryAt = Now + 20.0;
			return;
		}
		PrepareSpawn(Town);
		return;
	}
	case FBcsTown::EStage::Spawn:
		SpawnTown(Town);
		return;
	default:
		return;
	}
}

void UBcsLivingTowns::PrepareSpawn(FBcsTown& Town)
{
	Town.OldMeshes = MoveTemp(Town.Meshes);
	Town.Meshes.Reset();
	Town.Transforms.Reset();
	Town.Data.Reset();
	Town.Transforms.SetNum(static_cast<int32>(Town.Result->Names.size()));
	Town.Data.SetNum(static_cast<int32>(Town.Result->Names.size()));
	for (const BcsLiving::FPart& Part : Town.Result->Parts)
	{
		Town.Transforms[Part.Name].Emplace(FRotator(0.0, FMath::RadiansToDegrees(Part.Yaw), 0.0), FVector(Part.X - Town.Input.X, Part.Y - Town.Input.Y, Part.Z), FVector(Part.Scale, Part.Scale * Part.ScaleY, Part.Scale * Part.ScaleZ));
		Town.Data[Part.Name].Append({ Part.House, Part.Light, BcsLiving::PackRegion(Town.Input.Style, Part.Wear) });
	}
	Town.Cursor = 0;
	Town.Stage = FBcsTown::EStage::Spawn;
}

void UBcsLivingTowns::SpawnTown(FBcsTown& Town)
{
	const FVector Corner(Town.Input.X, Town.Input.Y, SeaLevel);
	int32 Spawned = 0;
	while (Town.Cursor < Town.Transforms.Num() && Spawned < 4000)
	{
		const FString Name = BcsLivingLand::ToString(Town.Result->Names[Town.Cursor]);
		UStaticMesh* Own = OwnPart(Name);
		if (!Own && Name.StartsWith(BcsLivingTownParts::KitPrefix))
		{
			// The kit has lost this module since the plan was made
			++Town.Cursor;
			continue;
		}
		const auto Add = [this, &Town, &Corner, &Name](const TArray<FTransform>& Transforms, const TArray<float>& Data, UStaticMesh* OwnMesh)
		{
			if (UInstancedStaticMeshComponent* Mesh = GetLivingWorld()->AddInstances(Name, BuildingMaterial, Corner, Transforms, &Data, 3, nullptr, OwnMesh))
			{
				Mesh->ComponentTags.Add(ABcsLivingWorldActor::SolidTag);
				Mesh->RegisterComponent();
				Town.Meshes.Add(Mesh);
			}
		};
		const TArray<FTransform>& Transforms = Town.Transforms[Town.Cursor];
		const TArray<float>& Data = Town.Data[Town.Cursor];
		if (Own || BcsLiving::StructureSlot(Town.Result->Names[Town.Cursor]) == BcsLiving::ESlot::Count)
		{
			Add(Transforms, Data, Own);
		}
		else
		{
			for (const TPair<UStaticMesh*, TArray<int32>>& Group : SplitStructures(Name, Town.Input.Style, Town.Name, Transforms))
			{
				TArray<FTransform> Some;
				TArray<float> SomeData;
				for (const int32 Index : Group.Value)
				{
					Some.Add(Transforms[Index]);
					SomeData.Append(&Data[Index * 3], 3);
				}
				Add(Some, SomeData, Group.Key);
			}
		}
		Spawned += Town.Transforms[Town.Cursor].Num();
		++Town.Cursor;
	}
	if (Town.Cursor < Town.Transforms.Num())
	{
		return;
	}
	Town.Models.Reset();
	for (const FTownModel& Model : CollectTownModels(Town))
	{
		for (const BcsLiving::FTownHouse& Known : Town.Result->Built)
		{
			if (!Model.House.Mesh || !Known.bReplaced || !Known.Contains(Model.Place.X, Model.Place.Y))
			{
				continue;
			}
			const double Scale = FMath::Clamp(Model.House.Scale, 0.01, 100.0);
			const FRotator Turn(0.0, Model.House.Yaw, 0.0);
			const FBoxSphereBounds Bounds = Model.House.Mesh->GetBounds();
			const FVector Center = Model.House.bCenter ? Turn.RotateVector(FVector(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - Bounds.BoxExtent.Z) * Scale) : FVector::ZeroVector;
			const TArray<FTransform> Where = { FTransform(Turn, FVector(Known.X - Town.Input.X, Known.Y - Town.Input.Y, Known.Z) + Model.House.Offset - Center, FVector(Scale)) };
			const TArray<float> Data = { static_cast<float>(BcsLiving::Hash01(static_cast<int64>(Known.X), static_cast<int64>(Known.Y), 61)), 0.5f, BcsLiving::PackRegion(Town.Input.Style, 0.4f) };
			if (UInstancedStaticMeshComponent* Mesh = GetLivingWorld()->AddInstances(FString(), BuildingMaterial, Corner, Where, &Data, 3, nullptr, Model.House.Mesh))
			{
				Mesh->ComponentTags.Add(ABcsLivingWorldActor::SolidTag);
				Mesh->RegisterComponent();
				Town.Meshes.Add(Mesh);
				Town.Models.Add(FBcsPlacedModel{ Model.Building, Bounds.GetBox().TransformBy(Where[0]).ShiftBy(Corner) });
			}
			break;
		}
	}
	BcsLivingLand::DestroyAll(Town.OldMeshes);
	Town.Transforms.Reset();
	Town.Data.Reset();
	Town.Stage = FBcsTown::EStage::Done;
	Town.NextCheck = GetWorld()->GetTimeSeconds() + 3.0;
	DigHarbour(Town);

	Town.Checks.Reset();
	const int32 Stride = FMath::Max(1, static_cast<int32>(Town.Result->Parts.size()) / 16);
	for (int32 Index = 0; Index < static_cast<int32>(Town.Result->Parts.size()); Index += Stride)
	{
		const BcsLiving::FPart& Part = Town.Result->Parts[Index];
		FVector Check(Part.X, Part.Y, 0.0);
		double Shore = 0.0;
		if (GetLivingWorld()->ReadGround(Check, Check.Z, Shore) && Shore > 0.0)
		{
			Town.Checks.Add(Check);
		}
	}

	// Boats ride the waves, so each one is a component of its own
	for (int32 Index = Boats.Num() - 1; Index >= 0; --Index)
	{
		if (Boats[Index].Town == Town.Key)
		{
			if (Boats[Index].Mesh.IsValid())
			{
				Boats[Index].Mesh->DestroyComponent();
			}
			Boats.RemoveAtSwap(Index);
		}
	}
	for (const BcsLiving::FBoatPlace& Place : Town.Result->Boats)
	{
		if (Boats.Num() >= FMath::RoundToInt(MostBoats))
		{
			break;
		}
		const FString BoatName = BcsLivingLand::ToString(Place.Name);
		UStaticMeshComponent* Mesh = GetLivingWorld()->AddMesh(BoatName, BuildingMaterial, true, nullptr, FindStructure(BoatName, Town.Input.Style, Town.Name, Place.X - Town.Input.X, Place.Y - Town.Input.Y));
		if (!Mesh)
		{
			continue;
		}
		Mesh->SetCastShadow(true);
		FBcsBoat Boat;
		Boat.Mesh = Mesh;
		Boat.Town = Town.Key;
		Boat.Location = FVector(Place.X, Place.Y, SeaLevel);
		Boat.Yaw = Place.Yaw;
		Boat.HalfLength = Mesh->Bounds.BoxExtent.X;
		Boat.HalfWidth = Mesh->Bounds.BoxExtent.Y;
		Mesh->SetWorldLocation(Boat.Location);
		Boats.Add(Boat);
	}
	// Real houses and trees make room
	MakeRoomFor(*Town.Result);
	const double Reach = BcsLiving::TownExtent(Town.Input.Population) + 20000.0;
	GetLivingWorld()->GetForestSystem()->MakeRoom(Corner, Reach);
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: %d houses from %d parts in the style %s."), *Town.Name, Town.Result->Houses, static_cast<int32>(Town.Result->Parts.size()), ANSI_TO_TCHAR(BcsLiving::StyleName(Town.Input.Style)));
}

double UBcsLivingTowns::GetNeededDepth() const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (HarbourDepth <= 0.0 || !Living || !Living->CanDig())
	{
		return 0.0;
	}
	// Two metres below the keel, in whole metres so that waves do not change it all the time
	constexpr double Reserve = 200.0;
	return FMath::Min(FMath::Max(HarbourDepth * 100.0, FMath::CeilToDouble((Living->GetShipDraft() + Reserve) / 100.0) * 100.0), 2500.0);
}

void UBcsLivingTowns::DigHarbour(FBcsTown& Town)
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	TArray<FName> Sources;
	for (const BcsLiving::FBasin& Basin : Town.Result->Basins)
	{
		const FName Source(*FString::Printf(TEXT("LivingTown_%llu_%d"), static_cast<unsigned long long>(Town.Key), Sources.Num()));
		Living->SetDeepWater(Source, FVector(Basin.X, Basin.Y, SeaLevel), FMath::RadiansToDegrees(Basin.Yaw), Basin.HalfLength, Basin.HalfWidth, Town.Result->HarbourDepth);
		Sources.Add(Source);
	}
	for (const FName Source : Town.DeepWater)
	{
		if (!Sources.Contains(Source))
		{
			Living->RemoveDeepWater(Source);
		}
	}
	Town.DeepWater = MoveTemp(Sources);
}

void UBcsLivingTowns::TearDown(FBcsTown& Town)
{
	for (const FName Source : Town.DeepWater)
	{
		if (const ABcsLivingWorldActor* Living = GetLivingWorld())
		{
			Living->RemoveDeepWater(Source);
		}
	}
	Town.DeepWater.Reset();
	BcsLivingLand::DestroyAll(Town.Meshes);
	BcsLivingLand::DestroyAll(Town.OldMeshes);
	for (int32 Index = Boats.Num() - 1; Index >= 0; --Index)
	{
		if (Boats[Index].Town == Town.Key)
		{
			if (Boats[Index].Mesh.IsValid())
			{
				Boats[Index].Mesh->DestroyComponent();
			}
			Boats.RemoveAtSwap(Index);
		}
	}
}

bool UBcsLivingTowns::FindBerth(FVector Near, double Heading, double Range, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	double Best = Range;
	bool bFound = false;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (!Living || Town->Stage != FBcsTown::EStage::Done || !Town->Result.IsValid())
		{
			continue;
		}
		// Across 180 degrees the town may be planned on the other side of the world
		const FVector Side = Living->ToNearest(Town->Center) - Town->Center;
		const auto Try = [&](const BcsLiving::FTownPlan& Plan)
		{
			FVector Place;
			double Yaw = 0.0;
			if (FindBerthAt(Plan, Side, Near, Heading, HalfLength, HalfWidth, Place, Yaw) && FVector::Dist2D(Place, Near) < Best)
			{
				Best = FVector::Dist2D(Place, Near);
				bFound = true;
				OutLocation = Place;
				OutYaw = Yaw;
			}
		};
		Try(*Town->Result);
		// A harbour on the quay of a zone
		for (const BcsLiving::FShoreLine& Line : Town->Result->Walls)
		{
			for (const BcsLiving::FTownPlan& Plan : BcsLiving::DockBerths(Line))
			{
				Try(Plan);
			}
		}
	}
	return bFound;
}

bool UBcsLivingTowns::FindBerthAt(const BcsLiving::FTownPlan& Plan, const FVector& Side, const FVector& Near, double Heading, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living)
	{
		return false;
	}
	// The ship floats there. With an older world system only land counts, its harbours stay flat
	const double Needed = Living->CanDig() && HarbourDepth > 0.0 ? Living->GetShipDraft() + 50.0 : 0.0;
	const auto IsWater = [Living, this, &Side, Needed](double X, double Y)
	{
		const FVector Place = FVector(X, Y, SeaLevel) + Side;
		double Height = 0.0;
		double Shore = 0.0;
		return !Living->IsLand(Place) && (Needed <= 0.0 || !Living->ReadGround(Place, Height, Shore) || Height < -Needed);
	};
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
	if (!BcsLiving::FindBerth(Plan, Near.X - Side.X, Near.Y - Side.Y, FMath::DegreesToRadians(Heading), HalfLength, HalfWidth, IsWater, X, Y, Yaw))
	{
		return false;
	}
	OutLocation = FVector(X + Side.X, Y + Side.Y, SeaLevel);
	OutYaw = FMath::RadiansToDegrees(Yaw);
	return true;
}

void UBcsLivingTowns::UpdateBoats(float DeltaSeconds)
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	const FBcsShipView View = Living->GetShipView();
	const AActor* Ship = View.Ship.Get();
	const FVector ShipAhead = Ship ? FRotator(0.0, Ship->GetActorRotation().Yaw, 0.0).Vector() : FVector::ZeroVector;
	for (FBcsBoat& Boat : Boats)
	{
		UStaticMeshComponent* Mesh = Boat.Mesh.Get();
		if (!Mesh || FVector::DistSquared2D(Boat.Location, CameraLocation) > FMath::Square(600000.0))
		{
			continue;
		}
		// The ship at the quay takes the place of the boats there
		const FVector Way = Boat.Location - View.Location;
		const bool bUnderShip = Ship && FMath::Abs(Way.X * ShipAhead.X + Way.Y * ShipAhead.Y) < View.HalfLength + Boat.HalfLength && FMath::Abs(Way.Y * ShipAhead.X - Way.X * ShipAhead.Y) < View.HalfWidth + Boat.HalfWidth;
		if (Mesh->GetVisibleFlag() == bUnderShip)
		{
			Mesh->SetVisibility(!bUnderShip);
		}
		const FVector Ahead(FMath::Cos(Boat.Yaw), FMath::Sin(Boat.Yaw), 0.0);
		const FVector Across(-Ahead.Y, Ahead.X, 0.0);
		const double Reach = Boat.HalfLength * 0.7;
		const double Bow = GetLivingWorld()->GetSeaHeight(Boat.Location + Ahead * Reach);
		const double Stern = GetLivingWorld()->GetSeaHeight(Boat.Location - Ahead * Reach);
		const double Right = GetLivingWorld()->GetSeaHeight(Boat.Location + Across * Boat.HalfWidth);
		const double Left = GetLivingWorld()->GetSeaHeight(Boat.Location - Across * Boat.HalfWidth);
		const FRotator Wanted(FMath::RadiansToDegrees(FMath::Atan2(Bow - Stern, Reach * 2.0)) * 0.7, FMath::RadiansToDegrees(Boat.Yaw), FMath::RadiansToDegrees(FMath::Atan2(Left - Right, Boat.HalfWidth * 2.0)) * 0.5);
		const FVector Place(Boat.Location.X, Boat.Location.Y, (Bow + Stern + Left + Right) * 0.25);
		const double Ease = FMath::Min(1.0, DeltaSeconds * 2.5);
		Mesh->SetWorldLocationAndRotation(FMath::Lerp(Mesh->GetComponentLocation(), Place, FVector::DistSquared(Mesh->GetComponentLocation(), Place) > 4000000.0 ? 1.0 : Ease), FMath::RInterpTo(Mesh->GetComponentRotation(), Wanted, DeltaSeconds, 1.6f));
	}
}

void UBcsLivingTowns::UpdateLights()
{
	if (!BuildingMaterial)
	{
		return;
	}
	GetLivingWorld()->DrawWeatherOn(*BuildingMaterial);
	// Late evening: more and more windows go dark
	const double Hour = GetLivingWorld()->GetSky().SolarHour;
	const double Late = BcsLiving::Smooth(21.5, 25.5, Hour < 12.0 ? Hour + 24.0 : Hour);
	const float Awake = static_cast<float>(FMath::Min(WindowLight * BcsLiving::Mix(0.62, 0.1, Late), 1.0));
	BuildingMaterial->SetScalarParameterValue(TEXT("Awake"), Awake);
	if (CityMaterial)
	{
		GetLivingWorld()->DrawWeatherOn(*CityMaterial);
		CityMaterial->SetScalarParameterValue(TEXT("Awake"), Awake);
	}
}

TConstArrayView<FBcsLivingSetting> UBcsLivingTowns::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::Towns);
}

FString UBcsLivingTowns::GetSystemLabel() const
{
	return TEXT("Orte und H\u00E4fen");
}

double UBcsLivingTowns::GetNumber(const FString& Name) const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (Name == TEXT("Ground"))
	{
		return Living && Living->KnowsGround() ? 1.0 : 0.0;
	}
	if (Name == TEXT("DeepWater"))
	{
		return Living && Living->CanDig() ? 1.0 : 0.0;
	}
	if (Name == TEXT("RealHouses"))
	{
		return CityTiles.ContainsByPredicate([](const TSharedPtr<FBcsCityTile>& Tile) { return !Tile->City->bMade; }) || (Living && WorldWidth > 0.0 && IsNearFile()) ? 1.0 : 0.0;
	}
	if (Name == TEXT("Cities"))
	{
		return CityTiles.Num() > 0 || (Living && IsRealCity(ShipLocation.X, ShipLocation.Y)) ? 1.0 : 0.0;
	}
	if (Name == TEXT("SunHeight"))
	{
		return Living ? Living->GetSky().SunHeight : 0.0;
	}
	return Super::GetNumber(Name);
}

int32 UBcsLivingTowns::GetHouseCount() const
{
	int32 Houses = 0;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		Houses += Town->Result.IsValid() && Town->Stage == FBcsTown::EStage::Done ? Town->Result->Houses : 0;
	}
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		Houses += Tile->Plan.IsValid() ? static_cast<int32>(Tile->Plan->Real.Houses.size()) : 0;
	}
	return Houses;
}

int32 UBcsLivingTowns::GetTownCount() const
{
	return Towns.Num();
}

TArray<FString> UBcsLivingTowns::GetSystemLines() const
{
	TArray<FString> Lines;
	int32 Built = 0;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		Built += Town->Stage == FBcsTown::EStage::Done ? 1 : 0;
	}
	Lines.Add(FString::Printf(TEXT("%d von %d Orten  %d H\u00E4user  %d Boote  %d Auftr\u00E4ge  %d freie Fl\u00E4chen  %d eigene Teile  %d Baus\u00E4tze"), Built, Towns.Num(), GetHouseCount(), Boats.Num(), Orders.Num(), FreeAreas.Num(), OwnParts.Num(), BuildingKits.Num()));
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	Lines.Add(FString::Printf(TEXT("Hafenbecken %.0f m tief, das Schiff braucht %.1f m"), GetNeededDepth() / 100.0, Living ? Living->GetShipDraft() / 100.0 : 0.0));
	int32 Done = 0;
	int32 Detailed = 0;
	int32 Modules = 0;
	for (const TSharedPtr<FBcsCityTile>& Tile : CityTiles)
	{
		Done += Tile->Stage == FBcsCityTile::EStage::Done ? 1 : 0;
		Detailed += Tile->Detail == FBcsCityTile::EDetail::Done ? 1 : 0;
		Modules += Tile->ModuleCount;
	}
	if (CityTiles.Num() > 0)
	{
		Lines.Add(FString::Printf(TEXT("Gro\u00DFe St\u00E4dte: %d von %d Kacheln, %d davon mit %d Modulen, %d eigene Modelle"), Done, CityTiles.Num(), Detailed, Modules, OwnBuildings.Num() + OwnHouses.Num()));
	}
	return Lines;
}

void UBcsLivingTowns::LogTowns() const
{
#if !UE_BUILD_SHIPPING
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		static const TCHAR* const Stages[] = { TEXT("looks for the shore"), TEXT("reads the ground"), TEXT("plans"), TEXT("builds"), TEXT("done"), TEXT("waits for land") };
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s: %.0f people, %s, %s, %.1f km away"), *Town->Name, Town->Input.Population, ANSI_TO_TCHAR(BcsLiving::StyleName(Town->Input.Style)), Stages[static_cast<int32>(Town->Stage)], FVector::Dist2D(Town->Center, ShipLocation) / 100000.0);
		if (Town->DeepWater.Num() > 0)
		{
			UE_LOG(LogBcsLivingWorld, Display, TEXT("    harbour %.0f m deep, basin and %d pieces of channel"), Town->Result->HarbourDepth / 100.0, Town->DeepWater.Num() - 1);
		}
	}
#endif
}

void UBcsLivingTowns::ShowOwnTextures(bool bShow)
{
	for (UMaterialInstanceDynamic* Material : { BuildingMaterial.Get(), CityMaterial.Get() })
	{
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("OwnTextures"), bShow ? 1.f : 0.f);
		}
	}
}

void UBcsLivingTowns::LogOwnTextures() const
{
#if !UE_BUILD_SHIPPING
	const UTexture2DArray* Sets = BuildingMaterial ? Cast<UTexture2DArray>(BuildingMaterial->K2_GetTextureParameterValue(TEXT("SurfaceColor"))) : nullptr;
	if (!Sets)
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("M_LW_Building knows no own textures, it was built in the simple way. The log of the editor start says why."));
		return;
	}
	if (Sets->GetSizeX() < 8)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("No own textures. They belong into BuildingKits/Textures of the project, the menu Tools of the editor opens the folder."));
		return;
	}
	const bool bShown = BuildingMaterial->K2_GetScalarParameterValue(TEXT("OwnTextures")) > 0.5f;
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Own textures: %d sets with %d pixels, %s. The log of the editor start has their names."), Sets->GetArraySize(), Sets->GetSizeX(), bShown ? TEXT("shown") : TEXT("switched off"));
#endif
}

void UBcsLivingTowns::LogParts() const
{
#if !UE_BUILD_SHIPPING
	const FBcsTown* Nearest = nullptr;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->Result.IsValid() && (!Nearest || FVector::DistSquared2D(Town->Center, ShipLocation) < FVector::DistSquared2D(Nearest->Center, ShipLocation)))
		{
			Nearest = Town.Get();
		}
	}
	if (!Nearest)
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No town is built near the ship."));
		return;
	}
	TMap<int32, int32> Counts;
	for (const BcsLiving::FPart& Part : Nearest->Result->Parts)
	{
		++Counts.FindOrAdd(Part.Name);
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s is built from these parts, the name on the left goes into Own Parts:"), *Nearest->Name);
	for (const TPair<int32, int32>& Pair : Counts)
	{
		const FString Name = BcsLivingLand::ToString(Nearest->Result->Names[Pair.Key]);
		const UStaticMesh* Own = FindStructure(Name, Nearest->Input.Style, Nearest->Name, 0.0, 0.0);
		const UStaticMesh* Mesh = Own ? Own : GetLivingWorld()->LoadMesh(Name);
		const FVector Size = Mesh ? Mesh->GetBounds().BoxExtent * 2.0 : FVector::ZeroVector;
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %-24s %6d times, %.0f x %.0f x %.0f cm%s"), *Name.Replace(TEXT("SM_LW_"), TEXT("")), Pair.Value, Size.X, Size.Y, Size.Z, Own ? *FString::Printf(TEXT(", own: %s"), *Own->GetName()) : TEXT(""));
	}
	for (const BcsLiving::FDockExtra& Extra : FindHarbourExtras(Nearest->Input.Style, Nearest->Name))
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %-24s new for the quay, %.0f x %.0f x %.0f cm, share %.2f"), *BcsLivingLand::ToString(Extra.Name), Extra.HighX - Extra.LowX, Extra.HighY - Extra.LowY, Extra.Height, Extra.Share);
	}
#endif
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarTownsDebug(
	TEXT("bcs.Towns.Debug"),
	0,
	TEXT("1 = show the state of the system and its hints on the screen."));

/** Runs an action on this system of the living world whose name contains the last argument. */
static void ForTowns(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(UBcsLivingTowns&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetTownSystem());
}

static FAutoConsoleCommandWithWorldAndArgs TownsEnableCommand(TEXT("bcs.Towns.Enable"), TEXT("Switches only this system: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 1, World, [&Args](UBcsLivingTowns& System)
		{
			System.SetSystemOn(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !System.bSystemOn);
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsSetCommand(TEXT("bcs.Towns.Set"), TEXT("Sets a value by its name, without a name lists them all: <Name> <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 2, World, [&Args](UBcsLivingTowns& System)
		{
			if (Args.Num() > 1 && !System.SetNumber(Args[0], FCString::Atod(*Args[1])))
			{
				UE_LOG(LogBcsLivingWorld, Warning, TEXT("There is no value %s."), *Args[0]);
			}
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsListCommand(TEXT("bcs.Towns.List"), TEXT("Writes the state of the system, its values and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 0, World, [](UBcsLivingTowns& System) { System.LogSystem(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsBuildCommand(TEXT("bcs.Towns.Build"), TEXT("Tries a town of its own at the coast near the ship: <people> <0-8 style> <0|1 port>. Without arguments it goes away [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 3, World, [&Args](UBcsLivingTowns& System)
		{
			static const FName Test(TEXT("ConsoleTown"));
			if (Args.Num() == 0)
			{
				System.RemoveTown(Test);
				return;
			}
			FBcsTownOrder Order;
			Order.Name = TEXT("Test");
			Order.Population = FCString::Atod(*Args[0]);
			Order.Style = static_cast<EBcsTownStyle>(Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 0, 8) : 0);
			Order.bPort = Args.Num() > 2 && Args[2] == TEXT("1");
			Order.Location = System.GetOwner<ABcsLivingWorldActor>()->GetShipLocation();
			System.BuildTown(Test, Order);
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsFreeCommand(TEXT("bcs.Towns.Free"), TEXT("Keeps the place around the ship free of houses and trees: <metres>. 0 ends it [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 1, World, [&Args](UBcsLivingTowns& System)
		{
			static const FName Test(TEXT("ConsoleArea"));
			const double Metres = Args.Num() > 0 ? FCString::Atod(*Args[0]) : 0.0;
			if (Metres > 0.0)
			{
				System.KeepFree(Test, System.GetOwner<ABcsLivingWorldActor>()->GetShipLocation(), Metres * 100.0);
			}
			else
			{
				System.ReleaseArea(Test);
			}
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsKitsCommand(TEXT("bcs.Towns.Kits"), TEXT("Reads the own building kits below /Game/BuildingKits once more, builds the towns again and writes modules and problems to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 0, World, [](UBcsLivingTowns& System)
		{
			System.ReloadBuildingKits();
			const TArray<UBcsBuildingKit*> Kits = System.GetBuildingKits();
			UE_LOG(LogBcsLivingWorld, Display, TEXT("%d building kits below /Game/BuildingKits"), Kits.Num());
			for (const UBcsBuildingKit* Kit : Kits)
			{
				Kit->LogKit();
			}
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsTexturesCommand(TEXT("bcs.Towns.Textures"), TEXT("Own textures of the houses from BuildingKits/Textures: writes to the log how many there are. 0 shows the calculated surfaces instead, 1 the own ones again. [0 or 1] [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 1, World, [&Args](UBcsLivingTowns& System)
		{
			if (Args.Num() > 0)
			{
				System.ShowOwnTextures(FCString::Atoi(*Args[0]) != 0);
			}
			System.LogOwnTextures();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsHouseCommand(TEXT("bcs.Towns.House"), TEXT("Tries a single house before the camera: <kit or -> [modules wide] [deep] [floors] [0 home, 1 shop, 2 warehouse, 3 flats, 4 factory, 5 hall]. Without arguments it goes away [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 5, World, [&Args](UBcsLivingTowns& System)
		{
			static const FName Test(TEXT("ConsoleHouse"));
			if (Args.Num() == 0)
			{
				System.RemoveBuilding(Test);
				return;
			}
			const auto Number = [&Args](int32 Index, int32 Highest) { return Args.IsValidIndex(Index) ? FMath::Clamp(FCString::Atoi(*Args[Index]), 0, Highest) : 0; };
			FBcsBuildingOrder Order;
			Order.Kit = Args[0] == TEXT("-") ? NAME_None : FName(*Args[0]);
			Order.Wide = Number(1, 40);
			Order.Deep = Number(2, 40);
			Order.Floors = Number(3, 40);
			Order.Kind = static_cast<EBcsBuildingKind>(Number(4, 5));
			System.PlaceTestBuilding(Test, Order);
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsCitiesCommand(TEXT("bcs.Towns.Cities"), TEXT("Writes the large cities nearby with their single real houses, what is built of them and all own models to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 0, World, [](UBcsLivingTowns& System) { System.LogCities(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsWhichCommand(TEXT("bcs.Towns.Which"), TEXT("Which house is in the middle of the screen? Writes its name and size to the log and draws a box around it. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 0, World, [](UBcsLivingTowns& System)
		{
			FBcsRealHouse House;
			System.LogHouseAhead(House);
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsTemplateCommand(TEXT("bcs.Towns.Template"), TEXT("Writes the house in the middle of the screen as a template for the Blender add-on to BuildingKits/Templates of the project. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 0, World, [](UBcsLivingTowns& System) { System.WriteTemplate(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsReplaceCommand(TEXT("bcs.Towns.Replace"), TEXT("Puts an own model in the place of the house in the middle of the screen: [path of the static mesh, - for none. Without: the mesh selected in the Content Browser, or a template for Blender] [degrees, auto = along the longest wall] [scale]. In the editor it is saved below /Game/BuildingKits/Houses. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 3, World, [&Args](UBcsLivingTowns& System)
		{
			if (Args.Num() == 0)
			{
				System.EditHouseAhead();
				return;
			}
			System.ReplaceHouseAhead(Args[0], Args.Num() > 1 && Args[1] != TEXT("auto") ? FCString::Atod(*Args[1]) : -1.0e9, Args.Num() > 2 ? FCString::Atod(*Args[2]) : 1.0);
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsRestoreCommand(TEXT("bcs.Towns.Restore"), TEXT("The house in the middle of the screen comes back instead of an own model. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 0, World, [](UBcsLivingTowns& System) { System.RestoreHouseAhead(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs TownsPartsCommand(TEXT("bcs.Towns.Parts"), TEXT("Writes the parts of the nearest town with size and number to the log, for own building modules. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForTowns(Args, 0, World, [](UBcsLivingTowns& System)
		{
			System.LogParts();
		});
	}));

#endif

void UBcsLivingTowns::PlaceTestBuilding(FName Source, FBcsBuildingOrder Order)
{
#if !UE_BUILD_SHIPPING
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const FVector Ahead = Player ? FRotator(0.0, Player->GetControlRotation().Yaw, 0.0).Vector() : FVector(1.0, 0.0, 0.0);
	// The first dry place before the camera, the front looks back to it
	for (double Way = 3000.0; Way < 300000.0; Way += 1000.0)
	{
		double Height = 0.0;
		double Shore = 0.0;
		const FVector Place = CameraLocation + Ahead * Way;
		if (GetLivingWorld()->ReadGround(Place, Height, Shore) && Shore > 2000.0)
		{
			Order.Location = Place;
			Order.Yaw = Ahead.Rotation().Yaw + 180.0;
			PlaceBuilding(Source, Order);
			UE_LOG(LogBcsLivingWorld, Display, TEXT("The house stands %.0f m before the camera."), Way / 100.0);
			return;
		}
	}
	UE_LOG(LogBcsLivingWorld, Warning, TEXT("No land within 3 km before the camera."));
#endif
}

void UBcsLivingTowns::DrawTownsDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarTownsDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7700;
	for (const TArray<FString>& Lines : { GetSystemLines(), GetHints() })
	{
		for (const FString& Line : Lines)
		{
			GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(150, 215, 255), Line);
		}
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		DrawDebugString(GetWorld(), Town->Center + FVector(0.0, 0.0, 15000.0), Town->Name, nullptr, FColor::White, 0.f);
	}
#endif
}
