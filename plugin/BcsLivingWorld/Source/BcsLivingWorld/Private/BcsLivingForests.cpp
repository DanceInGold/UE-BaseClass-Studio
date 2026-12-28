// Trees, bushes and grass on the land of the world system, as a system. Where they grow is decided by ScatterPlants in TownPlanner.h
#include "BcsLivingForests.h"

#include "Async/Async.h"
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "LivingLandParts.h"
#include "LivingSettingTexts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/UnrealType.h"

namespace BcsLivingForestParts
{
	constexpr int32 MaxWorkers = 3;
	/** Forests stay this long after their land was replaced by a finer piece, so they never blink. */
	constexpr double GraceTime = 2.5;

	/** Shadows of trees are only drawn again when something moves, not for every breath of wind. By name, because older versions do not know it. */
	void KeepShadows(UPrimitiveComponent* Component)
	{
		if (const FProperty* Property = Component->GetClass()->FindPropertyByName(FName(TEXT("ShadowCacheInvalidationBehavior"))))
		{
			Property->ImportText_Direct(TEXT("Rigid"), Property->ContainerPtrToValuePtr<void>(Component), Component, PPF_None);
		}
	}
}

void UBcsLivingForests::LookAround()
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	ShipLocation = Living->GetShipLocation();
	WorldWidth = Living->GetWorldWidth();
	ShipLatitude = Living->GetShipLatitude();
	ShipLongitude = Living->GetShipLongitude();
}

void UBcsLivingForests::StartForests()
{
	if (ABcsLivingWorldActor* Living = GetLivingWorld())
	{
		LookAround();
		SeenValues = FVector4(PlantDensity, ForestAmount, TreeSize, 0.0);
		PlantMaterial = Living->MakeMaterial(TEXT("M_LW_Foliage"));
	}
}

void UBcsLivingForests::ClearForests()
{
	for (TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		BcsLivingLand::DestroyAll(Pair.Value.Meshes);
	}
	Forests.Reset();
	NextForest = 0.0;
}

void UBcsLivingForests::ApplySwitch()
{
	ClearForests();
}

void UBcsLivingForests::Replant()
{
	// The old trees stay until the new ones are ready
	for (TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		Pair.Value.WantedTier = -1;
	}
	NextForest = 0.0;
}

void UBcsLivingForests::MakeRoom(const FVector& Location, double Reach)
{
	for (TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		if (Pair.Value.Source.IsValid() && BcsLivingLand::DistanceTo(Pair.Value.Source.Get(), Location) < Reach)
		{
			Pair.Value.WantedTier = -1;
		}
	}
}

void UBcsLivingForests::UpdateForests()
{
	LookAround();
	AActor* Land = GetLivingWorld()->GetWorldSystem();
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
	// A slider that still moves must not plant a new forest for every step
	const FVector4 Values(PlantDensity, ForestAmount, TreeSize, 0.0);
	if (Values != SeenValues)
	{
		SeenValues = Values;
		ReplantAt = Now + 0.7;
	}
	if (ReplantAt > 0.0 && Now >= ReplantAt)
	{
		ReplantAt = 0.0;
		Replant();
	}
	const int32 Quality = GetLivingWorld()->GetLivingQuality();
	const double QualityReach[] = { 0.35, 0.6, 1.0, 1.4 };
	const double ForestRadius = ForestRange * 100000.0 * QualityReach[Quality];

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
		const bool bGrass = Distance < GrassRange * 100.0 && Quality > 0;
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
		if (Now - Patch.GoneSince > BcsLivingForestParts::GraceTime && !Patch.bWorking)
		{
			BcsLivingLand::DestroyAll(Patch.Meshes);
			It.RemoveCurrent();
		}
	}
	Wanted.Sort([](const FWanted& A, const FWanted& B) { return A.Distance < B.Distance; });
	for (const FWanted& Next : Wanted)
	{
		if (Working >= BcsLivingForestParts::MaxWorkers)
		{
			break;
		}
		StartForest(Forests.FindChecked(Next.Source), Next.Source, Next.Tier, Next.bGrass);
		++Working;
	}
}

void UBcsLivingForests::StartForest(FBcsForestPatch& Patch, UProceduralMeshComponent* Source, int32 Tier, bool bGrass)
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
	GetLivingWorld()->ToLatLon(Middle, Latitude, Longitude);
	Input->CornerX = Patch.Corner.X;
	Input->CornerY = Patch.Corner.Y;
	Input->WorldWidth = WorldWidth;
	Input->Biome = BcsLiving::BiomeAt(Latitude, Longitude);
	Input->Tier = static_cast<BcsLiving::EPlantTier>(Tier);
	const double QualityDensity[] = { 0.4, 0.7, 1.0, 1.5 };
	Input->Density = PlantDensity * QualityDensity[GetLivingWorld()->GetLivingQuality()];
	Input->Forest = ForestAmount;
	Input->Size = TreeSize;
	Input->bGrass = bGrass;
	const UBcsLivingTowns* Towns = GetLivingWorld()->GetTownSystem();
	const TArray<TSharedPtr<BcsLiving::FTownPlan>> Plans = Towns->GetPlans();
	const TArray<FVector> Free = Towns->GetFreeAreas();
	const TFunction<bool(double, double)> City = Towns->GetCityGround();
	Input->IsTaken = [Plans, Free, City](double X, double Y)
	{
		if (City(X, Y))
		{
			return true;
		}
		for (const FVector& Area : Free)
		{
			if (FMath::Square(X - Area.X) + FMath::Square(Y - Area.Y) < FMath::Square(Area.Z))
			{
				return true;
			}
		}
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

bool UBcsLivingForests::FinishForest(FBcsForestPatch& Patch)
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
		UInstancedStaticMeshComponent* Mesh = GetLivingWorld()->AddInstances(Name, PlantMaterial, Patch.Corner, Transforms[Index], nullptr, 0);
		if (!Mesh)
		{
			continue;
		}
		const bool bSmall = Name.Contains(TEXT("Grass")) || Name.Contains(TEXT("Reed"));
		Mesh->SetCastShadow(Patch.Tier < 2 && !bSmall);
		Mesh->bAffectDistanceFieldLighting = Patch.Tier < 2 && !bSmall;
		BcsLivingForestParts::KeepShadows(Mesh);
		// Wind only where it is seen
		Mesh->WorldPositionOffsetDisableDistance = Patch.Tier == 0 ? 60000 : 1;
		if (bSmall)
		{
			Mesh->SetCullDistances(FMath::RoundToInt(GrassRange * 66.0), FMath::RoundToInt(GrassRange * 100.0));
		}
		Mesh->RegisterComponent();
		Patch.Meshes.Add(Mesh);
	}
	return true;
}

void UBcsLivingForests::UpdateSeason()
{
	if (!PlantMaterial)
	{
		return;
	}
	GetLivingWorld()->DrawWeatherOn(*PlantMaterial);
	// Autumn on the northern half, in the south half a year later
	const double Day = BcsLiving::Wrap(GetLivingWorld()->GetUnixTime() / 86400.0, 365.2425) + (ShipLatitude < 0.0 ? 182.6 : 0.0);
	const double Year = BcsLiving::Wrap(Day, 365.2425);
	const double Autumn = FMath::Abs(ShipLatitude) > 32.0 ? BcsLiving::Smooth(255.0, 295.0, Year) * (1.0 - BcsLiving::Smooth(335.0, 360.0, Year)) : 0.0;
	AutumnNow = Autumn;
	PlantMaterial->SetScalarParameterValue(TEXT("Autumn"), static_cast<float>(Autumn * AutumnColors));
}

TConstArrayView<FBcsLivingSetting> UBcsLivingForests::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::Forests);
}

FString UBcsLivingForests::GetSystemLabel() const
{
	return TEXT("W\u00E4lder");
}

double UBcsLivingForests::GetNumber(const FString& Name) const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (Name == TEXT("Land"))
	{
		return Living && Living->GetWorldSystem() ? 1.0 : 0.0;
	}
	if (Name == TEXT("Quality"))
	{
		return Living ? Living->GetLivingQuality() : 0.0;
	}
	if (Name == TEXT("Autumn"))
	{
		return AutumnNow;
	}
	return Super::GetNumber(Name);
}

int32 UBcsLivingForests::GetPlantCount() const
{
	int32 Plants = 0;
	for (const TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		Plants += Pair.Value.PlantCount;
	}
	return Plants;
}

TArray<FString> UBcsLivingForests::GetSystemLines() const
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%d Pflanzen auf %d Landst\u00FCcken"), GetPlantCount(), Forests.Num()));
	return Lines;
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarForestsDebug(
	TEXT("bcs.Forests.Debug"),
	0,
	TEXT("1 = show the state of the system and its hints on the screen."));

/** Runs an action on this system of the living world whose name contains the last argument. */
static void ForForests(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(UBcsLivingForests&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetForestSystem());
}

static FAutoConsoleCommandWithWorldAndArgs ForestsEnableCommand(TEXT("bcs.Forests.Enable"), TEXT("Switches only this system: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForForests(Args, 1, World, [&Args](UBcsLivingForests& System)
		{
			System.SetSystemOn(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !System.bSystemOn);
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ForestsSetCommand(TEXT("bcs.Forests.Set"), TEXT("Sets a value by its name, without a name lists them all: <Name> <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForForests(Args, 2, World, [&Args](UBcsLivingForests& System)
		{
			if (Args.Num() > 1 && !System.SetNumber(Args[0], FCString::Atod(*Args[1])))
			{
				UE_LOG(LogBcsLivingWorld, Warning, TEXT("There is no value %s."), *Args[0]);
			}
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ForestsListCommand(TEXT("bcs.Forests.List"), TEXT("Writes the state of the system, its values and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForForests(Args, 0, World, [](UBcsLivingForests& System) { System.LogSystem(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs ForestsRebuildCommand(TEXT("bcs.Forests.Rebuild"), TEXT("Plants all forests again. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForForests(Args, 0, World, [](UBcsLivingForests& System)
		{
			System.Replant();
		});
	}));

#endif

void UBcsLivingForests::DrawForestsDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarForestsDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7740;
	for (const TArray<FString>& Lines : { GetSystemLines(), GetHints() })
	{
		for (const FString& Line : Lines)
		{
			GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(150, 215, 255), Line);
		}
	}
#endif
}
