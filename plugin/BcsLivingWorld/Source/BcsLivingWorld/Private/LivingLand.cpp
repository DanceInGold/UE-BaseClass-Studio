// Forests on the land of the world system, towns with harbours, boats and the beam of the lighthouse
#include "BcsLivingWorldActor.h"

#include "Async/Async.h"
#include "BcsLivingWorldLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/IPluginManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"

namespace BcsLivingLand
{
	constexpr int32 MaxForestWorkers = 3;
	/** Forests stay this long after their land was replaced by a finer piece, so they never blink. */
	constexpr double GraceTime = 2.5;
	constexpr double GrassRadius = 45000.0;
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

	double DistanceTo(const UPrimitiveComponent* Component, const FVector& Location)
	{
		const FBox Box = Component->Bounds.GetBox();
		const double X = FMath::Max3(Box.Min.X - Location.X, 0.0, Location.X - Box.Max.X);
		const double Y = FMath::Max3(Box.Min.Y - Location.Y, 0.0, Location.Y - Box.Max.Y);
		return FMath::Sqrt(X * X + Y * Y);
	}

	FString ToString(const std::string& Text)
	{
		return FString(ANSI_TO_TCHAR(Text.c_str()));
	}

	/** Shadows of trees are only drawn again when something moves, not for every breath of wind. By name, because older versions do not know it. */
	void KeepShadows(UPrimitiveComponent* Component)
	{
		if (const FProperty* Property = Component->GetClass()->FindPropertyByName(FName(TEXT("ShadowCacheInvalidationBehavior"))))
		{
			Property->ImportText_Direct(TEXT("Rigid"), Property->ContainerPtrToValuePtr<void>(Component), Component, PPF_None);
		}
	}

	template <typename MeshType>
	void DestroyAll(TArray<TWeakObjectPtr<MeshType>>& Meshes)
	{
		for (const TWeakObjectPtr<MeshType>& Mesh : Meshes)
		{
			if (Mesh.IsValid())
			{
				Mesh->DestroyComponent();
			}
		}
		Meshes.Reset();
	}
}

void ABcsLivingWorldActor::StartLand()
{
	PlantMaterial = MakeMaterial(TEXT("M_LW_Foliage"));
	BuildingMaterial = MakeMaterial(TEXT("M_LW_Building"));
	BeamMaterial = MakeMaterial(TEXT("M_LW_Beam"));
	Beam = AddMesh(TEXT("SM_LW_Beam"), BeamMaterial);
	if (Beam)
	{
		Beam->SetVisibility(false);
	}
	LoadSettlements();
}

void ABcsLivingWorldActor::LoadSettlements()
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
		Settlements.Add(Place);
	}
}

void ABcsLivingWorldActor::RebuildLand()
{
	ClearLand();
	NextForest = NextTowns = 0.0;
}

void ABcsLivingWorldActor::ClearLand()
{
	for (TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		BcsLivingLand::DestroyAll(Pair.Value.Meshes);
	}
	Forests.Reset();
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		RemoveTown(*Town);
	}
	Towns.Reset();
	bBeam = false;
	if (Beam)
	{
		Beam->SetVisibility(false);
	}
}

// Forests

void ABcsLivingWorldActor::UpdateForests()
{
	AActor* Land = Link.Actor.Get();
	if (!Land || !PlantMaterial)
	{
		return;
	}
	int32 Working = 0;
	bool bFinishedOne = false;
	for (TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		FBcsForestPatch& Patch = Pair.Value;
		if (Patch.bWorking && !bFinishedOne && Patch.Work.IsReady())
		{
			// One piece per frame keeps the frame time even
			bFinishedOne = FinishForest(Patch);
		}
		Working += Patch.bWorking ? 1 : 0;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextForest)
	{
		return;
	}
	NextForest = Now + 0.2;

	struct FWanted
	{
		UProceduralMeshComponent* Source;
		int32 Tier;
		bool bGrass;
		double Distance;
	};
	TArray<FWanted> Wanted;
	TArray<UProceduralMeshComponent*> Pieces;
	Land->GetComponents<UProceduralMeshComponent>(Pieces);
	TSet<TObjectKey<UProceduralMeshComponent>> Alive;
	for (UProceduralMeshComponent* Piece : Pieces)
	{
		if (!Piece->IsVisible() || Piece->GetNumSections() == 0)
		{
			continue;
		}
		const double Distance = BcsLivingLand::DistanceTo(Piece, ShipLocation);
		if (Distance > ForestRadius)
		{
			continue;
		}
		Alive.Add(Piece);
		const int32 Tier = Distance < ForestRadius * 0.12 ? 0 : Distance < ForestRadius * 0.36 ? 1 : 2;
		const bool bGrass = Distance < BcsLivingLand::GrassRadius && LivingQuality > 0;
		FBcsForestPatch& Patch = Forests.FindOrAdd(Piece);
		if (!Patch.Source.IsValid())
		{
			Patch.Source = Piece;
			Patch.Corner = Piece->GetComponentLocation();
		}
		Patch.GoneSince = -1.0;
		if (!Patch.Corner.Equals(Piece->GetComponentLocation(), 1.0))
		{
			// The land moved to the other side of the world
			const FVector Shift = Piece->GetComponentLocation() - Patch.Corner;
			for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Mesh : Patch.Meshes)
			{
				if (Mesh.IsValid())
				{
					Mesh->SetWorldLocation(Mesh->GetComponentLocation() + Shift);
				}
			}
			Patch.Corner = Piece->GetComponentLocation();
		}
		// A little play, so a ship at a border does not rebuild the forest all the time
		const bool bCloser = Patch.WantedTier < 0 || Tier < Patch.WantedTier || (bGrass && !Patch.bGrass);
		const bool bFarther = Tier > Patch.WantedTier && Distance > ForestRadius * (Tier == 1 ? 0.15 : 0.42);
		if (!Patch.bWorking && (bCloser || bFarther))
		{
			Wanted.Add(FWanted{ Piece, Tier, bGrass, Distance });
		}
	}
	for (auto It = Forests.CreateIterator(); It; ++It)
	{
		FBcsForestPatch& Patch = It.Value();
		if (Alive.Contains(It.Key()))
		{
			continue;
		}
		Patch.GoneSince = Patch.GoneSince < 0.0 ? Now : Patch.GoneSince;
		if (Now - Patch.GoneSince > BcsLivingLand::GraceTime && !Patch.bWorking)
		{
			BcsLivingLand::DestroyAll(Patch.Meshes);
			It.RemoveCurrent();
		}
	}
	Wanted.Sort([](const FWanted& A, const FWanted& B) { return A.Distance < B.Distance; });
	for (const FWanted& Next : Wanted)
	{
		if (Working >= BcsLivingLand::MaxForestWorkers)
		{
			break;
		}
		StartForest(Forests.FindChecked(Next.Source), Next.Source, Next.Tier, Next.bGrass);
		++Working;
	}
}

void ABcsLivingWorldActor::StartForest(FBcsForestPatch& Patch, UProceduralMeshComponent* Source, int32 Tier, bool bGrass)
{
	const FProcMeshSection* Section = Source->GetProcMeshSection(0);
	Patch.WantedTier = Tier;
	Patch.bGrass = bGrass;
	if (!Section || Section->ProcVertexBuffer.Num() == 0)
	{
		return;
	}
	const TSharedRef<BcsLiving::FScatterInput> Input = MakeShared<BcsLiving::FScatterInput>();
	Input->Points.reserve(Section->ProcVertexBuffer.Num());
	for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
	{
		// UV1 sand and rock, UV2 snow and forest, UV3 distance to the shore in m and cliff, see the land of the world system
		BcsLiving::FLandPoint Point;
		Point.X = static_cast<float>(Vertex.Position.X);
		Point.Y = static_cast<float>(Vertex.Position.Y);
		Point.Z = static_cast<float>(Vertex.Position.Z);
		Point.NormalZ = static_cast<float>(Vertex.Normal.Z);
		Point.Snow = static_cast<float>(Vertex.UV2.X);
		Point.Forest = static_cast<float>(Vertex.UV2.Y);
		Point.Rock = static_cast<float>(FMath::Max(Vertex.UV1.Y, Vertex.UV1.X * 0.8));
		Point.Shore = static_cast<float>(Vertex.UV3.X);
		Input->Points.push_back(Point);
	}
	Input->Triangles.reserve(Section->ProcIndexBuffer.Num());
	for (const uint32 Index : Section->ProcIndexBuffer)
	{
		Input->Triangles.push_back(static_cast<int>(Index));
	}
	const FVector Middle = Source->Bounds.Origin;
	double Latitude = ShipLatitude;
	double Longitude = ShipLongitude;
	ToLatLon(Middle, Latitude, Longitude);
	Input->CornerX = Patch.Corner.X;
	Input->CornerY = Patch.Corner.Y;
	Input->WorldWidth = WorldWidth;
	Input->Biome = BcsLiving::BiomeAt(Latitude, Longitude);
	Input->Tier = static_cast<BcsLiving::EPlantTier>(Tier);
	Input->Density = PlantDensity;
	Input->bGrass = bGrass;
	TArray<TSharedPtr<BcsLiving::FTownPlan>> Plans;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->Result.IsValid())
		{
			Plans.Add(Town->Result);
		}
	}
	Input->IsTaken = [Plans](double X, double Y)
	{
		const uint64 Cell = BcsLiving::FTownPlan::Cell(X, Y);
		for (const TSharedPtr<BcsLiving::FTownPlan>& Plan : Plans)
		{
			if (Plan->Taken.count(Cell) > 0)
			{
				return true;
			}
		}
		return false;
	};
	Patch.bWorking = true;
	Patch.Work = Async(EAsyncExecution::ThreadPool, [Input]() -> TSharedPtr<BcsLiving::FScatterResult>
	{
		return MakeShared<BcsLiving::FScatterResult>(BcsLiving::ScatterPlants(*Input));
	});
}

bool ABcsLivingWorldActor::FinishForest(FBcsForestPatch& Patch)
{
	const TSharedPtr<BcsLiving::FScatterResult> Result = Patch.Work.Get();
	Patch.Work = TFuture<TSharedPtr<BcsLiving::FScatterResult>>();
	Patch.bWorking = false;
	BcsLivingLand::DestroyAll(Patch.Meshes);
	Patch.Tier = Patch.WantedTier;
	Patch.PlantCount = Result.IsValid() ? static_cast<int32>(Result->Plants.size()) : 0;
	if (!Patch.Source.IsValid() || Patch.PlantCount == 0)
	{
		return false;
	}
	TArray<TArray<FTransform>> Transforms;
	Transforms.SetNum(static_cast<int32>(Result->Meshes.size()));
	for (const BcsLiving::FPlant& Plant : Result->Plants)
	{
		Transforms[Plant.Mesh].Emplace(FRotator(0.0, FMath::RadiansToDegrees(Plant.Yaw), 0.0), FVector(Plant.X, Plant.Y, Plant.Z), FVector(Plant.Scale));
	}
	for (int32 Index = 0; Index < Transforms.Num(); ++Index)
	{
		const FString Name = BcsLivingLand::ToString(Result->Meshes[Index]);
		UInstancedStaticMeshComponent* Mesh = AddInstances(Name, PlantMaterial, Patch.Corner, Transforms[Index], nullptr, 0);
		if (!Mesh)
		{
			continue;
		}
		const bool bSmall = Name.Contains(TEXT("Grass")) || Name.Contains(TEXT("Reed"));
		Mesh->SetCastShadow(Patch.Tier < 2 && !bSmall);
		Mesh->bAffectDistanceFieldLighting = Patch.Tier < 2 && !bSmall;
		BcsLivingLand::KeepShadows(Mesh);
		// Wind only where it is seen
		Mesh->WorldPositionOffsetDisableDistance = Patch.Tier == 0 ? 60000 : 1;
		if (bSmall)
		{
			Mesh->SetCullDistances(30000, 45000);
		}
		Mesh->RegisterComponent();
		Patch.Meshes.Add(Mesh);
	}
	return true;
}

// Towns

void ABcsLivingWorldActor::UpdateTowns()
{
	if (!Link.Ground.IsValid() || !BuildingMaterial)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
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
			Off += ReadGround(Check, Height, Shore) && FMath::Abs(Height - Check.Z) > 70.0 ? 1 : 0;
		}
		if (Off * 4 > Town->Checks.Num())
		{
			Town->Stage = FBcsTown::EStage::FindShore;
			Town->RetryAt = 0.0;
		}
		break;
	}

	// The beam of the nearest lighthouse
	bBeam = false;
	double Best = 1e18;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->Result.IsValid() && Town->Result->bLighthouse && Town->Stage == FBcsTown::EStage::Done)
		{
			const FVector Lamp(Town->Result->Lighthouse.X, Town->Result->Lighthouse.Y, SeaLevel + Town->Result->Lighthouse.Z);
			const double Distance = FVector::DistSquared2D(Lamp, ShipLocation);
			if (Distance < Best)
			{
				Best = Distance;
				BeamLocation = Lamp;
				bBeam = true;
			}
		}
	}
}

void ABcsLivingWorldActor::CollectTowns()
{
	for (int32 Index = Towns.Num() - 1; Index >= 0; --Index)
	{
		const double Distance = FVector::Dist2D(ToNearest(Towns[Index]->Center), ShipLocation);
		if (Distance > TownRadius * 1.35 && Towns[Index]->Stage != FBcsTown::EStage::Plan)
		{
			RemoveTown(*Towns[Index]);
			Towns.RemoveAt(Index);
		}
	}
	const auto Knows = [this](uint64 Key)
	{
		return Towns.ContainsByPredicate([Key](const TSharedPtr<FBcsTown>& Town) { return Town->Key == Key; });
	};
	const double Degrees = TownRadius / 100000.0 / 111.0 / FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(ShipLatitude))) * 1.2;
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
		if (!ToWorld(Place.Latitude, Place.Longitude, Location))
		{
			return;
		}
		Location = ToNearest(Location);
		if (FVector::Dist2D(Location, ShipLocation) > TownRadius)
		{
			continue;
		}
		const TSharedPtr<FBcsTown> Town = MakeShared<FBcsTown>();
		Town->Name = Place.Name;
		Town->Key = Index + 1;
		Town->Center = Location;
		Town->Input.Style = Place.Style;
		Town->Input.Population = FMath::Max(Place.Population, 400.0);
		Town->Input.bPort = Place.bPort;
		Town->Input.Seed = static_cast<uint32>(Index * 7919 + 13);
		Towns.Add(Town);
	}
	// Villages in between
	const double RingY = WorldWidth > 0.0 ? BcsLiving::Wrap(ShipLocation.Y + WorldWidth * 0.5, WorldWidth) - WorldWidth * 0.5 : ShipLocation.Y;
	const int64 CellX = static_cast<int64>(FMath::FloorToDouble(ShipLocation.X / BcsLivingLand::HamletGrid));
	const int64 CellY = static_cast<int64>(FMath::FloorToDouble(RingY / BcsLivingLand::HamletGrid));
	for (int64 X = CellX - 1; X <= CellX + 1; ++X)
	{
		for (int64 Y = CellY - 1; Y <= CellY + 1; ++Y)
		{
			const uint64 Key = (1ULL << 62) | BcsLiving::HashBits(static_cast<uint64>(X) * 73856093ULL ^ static_cast<uint64>(Y) * 19349663ULL) >> 3;
			if (Knows(Key) || BcsLiving::Hash01(X, Y, 501) > BcsLivingLand::HamletChance(Biome))
			{
				continue;
			}
			const FVector Location((X + 0.2 + 0.6 * BcsLiving::Hash01(X, Y, 502)) * BcsLivingLand::HamletGrid, (Y + 0.2 + 0.6 * BcsLiving::Hash01(X, Y, 503)) * BcsLivingLand::HamletGrid + ShipLocation.Y - RingY, SeaLevel);
			const bool bTooNear = Towns.ContainsByPredicate([&Location](const TSharedPtr<FBcsTown>& Town)
			{
				return FVector::Dist2D(Town->Center, Location) < 200000.0 + BcsLiving::TownExtent(Town->Input.Population) * 1.3;
			});
			if (bTooNear || FVector::Dist2D(Location, ShipLocation) > TownRadius)
			{
				continue;
			}
			const TSharedPtr<FBcsTown> Town = MakeShared<FBcsTown>();
			Town->Name = TEXT("Village");
			Town->Key = Key;
			Town->Center = Location;
			Town->Input.Style = NearestStyle;
			Town->Input.Population = 120.0 + 1500.0 * FMath::Pow(BcsLiving::Hash01(X, Y, 504), 2.0);
			Town->Input.Seed = static_cast<uint32>(Key & 0xffffffff);
			Towns.Add(Town);
		}
	}
}

bool ABcsLivingWorldActor::FindTownShore(const FVector& Start, FVector& OutShore) const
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
			if (!ReadGround(At, Height, Shore) || !ReadGround(At + FVector(E, 0.0, 0.0), Height, North) || !ReadGround(At - FVector(E, 0.0, 0.0), Height, South)
				|| !ReadGround(At + FVector(0.0, E, 0.0), Height, East) || !ReadGround(At - FVector(0.0, E, 0.0), Height, West))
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
			if (ReadGround(At, Height, Shore) && FMath::Abs(Shore) < Best)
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

void ABcsLivingWorldActor::StepTown(FBcsTown& Town)
{
	const double Now = GetWorld()->GetTimeSeconds();
	switch (Town.Stage)
	{
	case FBcsTown::EStage::Failed:
	case FBcsTown::EStage::FindShore:
	{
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
				if (ReadGround(At, Height, Shore))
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
		const TSharedPtr<BcsLiving::FGroundGrid> Ground = Town.Grid;
		const BcsLiving::FTownInput Input = Town.Input;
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
		if (!Town.Result.IsValid() || Town.Result->Parts.empty())
		{
			Town.Stage = FBcsTown::EStage::Failed;
			Town.RetryAt = Now + 20.0;
			return;
		}
		Town.OldMeshes = MoveTemp(Town.Meshes);
		Town.Meshes.Reset();
		Town.Transforms.Reset();
		Town.Data.Reset();
		Town.Transforms.SetNum(static_cast<int32>(Town.Result->Names.size()));
		Town.Data.SetNum(static_cast<int32>(Town.Result->Names.size()));
		for (const BcsLiving::FPart& Part : Town.Result->Parts)
		{
			Town.Transforms[Part.Name].Emplace(FRotator(0.0, FMath::RadiansToDegrees(Part.Yaw), 0.0), FVector(Part.X - Town.Input.X, Part.Y - Town.Input.Y, Part.Z), FVector(Part.Scale));
			Town.Data[Part.Name].Append({ Part.House, Part.Light, Part.Wear });
		}
		Town.Cursor = 0;
		Town.Stage = FBcsTown::EStage::Spawn;
		return;
	}
	case FBcsTown::EStage::Spawn:
		SpawnTown(Town);
		return;
	default:
		return;
	}
}

void ABcsLivingWorldActor::SpawnTown(FBcsTown& Town)
{
	const FVector Corner(Town.Input.X, Town.Input.Y, SeaLevel);
	int32 Spawned = 0;
	while (Town.Cursor < Town.Transforms.Num() && Spawned < 4000)
	{
		const FString Name = BcsLivingLand::ToString(Town.Result->Names[Town.Cursor]);
		if (UInstancedStaticMeshComponent* Mesh = AddInstances(Name, BuildingMaterial, Corner, Town.Transforms[Town.Cursor], &Town.Data[Town.Cursor], 3))
		{
			Mesh->RegisterComponent();
			Town.Meshes.Add(Mesh);
		}
		Spawned += Town.Transforms[Town.Cursor].Num();
		++Town.Cursor;
	}
	if (Town.Cursor < Town.Transforms.Num())
	{
		return;
	}
	BcsLivingLand::DestroyAll(Town.OldMeshes);
	Town.Transforms.Reset();
	Town.Data.Reset();
	Town.Stage = FBcsTown::EStage::Done;
	Town.NextCheck = GetWorld()->GetTimeSeconds() + 3.0;

	Town.Checks.Reset();
	const int32 Stride = FMath::Max(1, static_cast<int32>(Town.Result->Parts.size()) / 16);
	for (int32 Index = 0; Index < static_cast<int32>(Town.Result->Parts.size()); Index += Stride)
	{
		const BcsLiving::FPart& Part = Town.Result->Parts[Index];
		FVector Check(Part.X, Part.Y, 0.0);
		double Shore = 0.0;
		if (ReadGround(Check, Check.Z, Shore) && Shore > 0.0)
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
		if (Boats.Num() >= 60)
		{
			break;
		}
		UStaticMeshComponent* Mesh = AddMesh(BcsLivingLand::ToString(Place.Name), BuildingMaterial);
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
		Boat.bSails = Place.bSails;
		Mesh->SetWorldLocation(Boat.Location);
		Boats.Add(Boat);
	}
	// Trees make room
	const double Reach = BcsLiving::TownExtent(Town.Input.Population) + 20000.0;
	for (TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		if (Pair.Value.Source.IsValid() && BcsLivingLand::DistanceTo(Pair.Value.Source.Get(), Corner) < Reach)
		{
			Pair.Value.WantedTier = -1;
		}
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: %d houses from %d parts in the style %s."), *Town.Name, Town.Result->Houses, static_cast<int32>(Town.Result->Parts.size()), ANSI_TO_TCHAR(BcsLiving::StyleName(Town.Input.Style)));
}

void ABcsLivingWorldActor::RemoveTown(FBcsTown& Town)
{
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

void ABcsLivingWorldActor::UpdateBoats(float DeltaSeconds)
{
	for (FBcsBoat& Boat : Boats)
	{
		UStaticMeshComponent* Mesh = Boat.Mesh.Get();
		if (!Mesh || FVector::DistSquared2D(Boat.Location, CameraLocation) > FMath::Square(600000.0))
		{
			continue;
		}
		const FVector Ahead(FMath::Cos(Boat.Yaw), FMath::Sin(Boat.Yaw), 0.0);
		const FVector Across(-Ahead.Y, Ahead.X, 0.0);
		if (Boat.bSails)
		{
			// Slowly in a wide circle, away from land
			const double Speed = 90.0 + 25.0 * FMath::Min(Weather.Wind, 12.0);
			Boat.Location += Ahead * Speed * DeltaSeconds;
			Boat.Yaw += DeltaSeconds * Speed / 60000.0;
		}
		const double Reach = Boat.HalfLength * 0.7;
		const double Bow = GetSeaHeight(Boat.Location + Ahead * Reach);
		const double Stern = GetSeaHeight(Boat.Location - Ahead * Reach);
		const double Right = GetSeaHeight(Boat.Location + Across * Boat.HalfWidth);
		const double Left = GetSeaHeight(Boat.Location - Across * Boat.HalfWidth);
		const double Heel = Boat.bSails ? FMath::Sin(Weather.WindDirection - Boat.Yaw) * FMath::Min(Weather.Wind * 1.3, 17.0) : 0.0;
		const FRotator Wanted(FMath::RadiansToDegrees(FMath::Atan2(Bow - Stern, Reach * 2.0)) * 0.7, FMath::RadiansToDegrees(Boat.Yaw), FMath::RadiansToDegrees(FMath::Atan2(Left - Right, Boat.HalfWidth * 2.0)) * 0.5 + Heel);
		const FVector Place(Boat.Location.X, Boat.Location.Y, (Bow + Stern + Left + Right) * 0.25);
		const double Ease = FMath::Min(1.0, DeltaSeconds * 2.5);
		Mesh->SetWorldLocationAndRotation(FMath::Lerp(Mesh->GetComponentLocation(), Place, FVector::DistSquared(Mesh->GetComponentLocation(), Place) > 4000000.0 ? 1.0 : Ease), FMath::RInterpTo(Mesh->GetComponentRotation(), Wanted, DeltaSeconds, 1.6f));
	}
}

void ABcsLivingWorldActor::UpdateLandMaterials()
{
	const float Night = static_cast<float>(1.0 - BcsLiving::Smooth(-6.0, 1.5, Sky.SunHeight + (Weather.Clouds > 0.8 ? -2.0 : 0.0)));
	const FLinearColor Wind(static_cast<float>(FMath::Cos(Weather.WindDirection)), static_cast<float>(FMath::Sin(Weather.WindDirection)), static_cast<float>(Weather.Wind), 0.f);
	// Late evening: more and more windows go dark
	const double Late = BcsLiving::Smooth(21.5, 25.5, Sky.SolarHour < 12.0 ? Sky.SolarHour + 24.0 : Sky.SolarHour);
	for (UMaterialInstanceDynamic* Material : { PlantMaterial.Get(), BuildingMaterial.Get() })
	{
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("WindDirection"), Wind);
			Material->SetScalarParameterValue(TEXT("Wetness"), static_cast<float>(Wetness));
			Material->SetScalarParameterValue(TEXT("SnowCover"), static_cast<float>(SnowCover));
			Material->SetScalarParameterValue(TEXT("Night"), Night);
			Material->SetScalarParameterValue(TEXT("SunLight"), static_cast<float>(SunIntensity));
			Material->SetScalarParameterValue(TEXT("Awake"), static_cast<float>(BcsLiving::Mix(0.62, 0.1, Late)));
		}
	}
	if (PlantMaterial)
	{
		// Autumn on the northern half, in the south half a year later
		const double Day = BcsLiving::Wrap(UnixTime / 86400.0, 365.2425) + (ShipLatitude < 0.0 ? 182.6 : 0.0);
		const double Year = BcsLiving::Wrap(Day, 365.2425);
		const double Autumn = FMath::Abs(ShipLatitude) > 32.0 ? BcsLiving::Smooth(255.0, 295.0, Year) * (1.0 - BcsLiving::Smooth(335.0, 360.0, Year)) : 0.0;
		PlantMaterial->SetScalarParameterValue(TEXT("Autumn"), static_cast<float>(Autumn));
	}
	if (Beam)
	{
		const bool bShow = bBeam && Night > 0.05f && FVector::DistSquared2D(BeamLocation, CameraLocation) < FMath::Square(1500000.0);
		if (Beam->IsVisible() != bShow)
		{
			Beam->SetVisibility(bShow);
		}
		if (bShow)
		{
			Beam->SetWorldLocationAndRotation(BeamLocation, FRotator(-0.6, FMath::Fmod(GetWorld()->GetTimeSeconds() * 36.0, 360.0), 0.0));
			BeamMaterial->SetScalarParameterValue(TEXT("Glow"), static_cast<float>(Night * SunIntensity * (0.006 + 0.03 * FMath::Max3(Weather.Fog, Weather.Rain, Weather.Haze * 0.5))));
		}
	}
}
