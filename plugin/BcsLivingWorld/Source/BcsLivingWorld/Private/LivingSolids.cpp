// Collision of houses, sheds, cranes, containers and moles for the character of the player. There are far too many of them to give each one a body, so
// only what stands around the character becomes one invisible mesh. It is made again when the character has walked on or the buildings change.
#include "BcsLivingWorldActor.h"

#include "BcsLivingWorldLog.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/Interface_CollisionDataProvider.h"
#include "ProceduralMeshComponent.h"
#include "UObject/UObjectGlobals.h"

const FName ABcsLivingWorldActor::SolidTag(TEXT("BcsSolid"));

namespace BcsLivingSolidParts
{
	/** How far around the character buildings are solid, and after which way they are collected again. */
	constexpr double Reach = 3500.0;
	constexpr double Way = 1000.0;
	/** A finer model counts as its bounding box. */
	constexpr int32 FinestModel = 20000;
	constexpr int32 MostTriangles = 150000;

	/** Points relative to the middle, only triangles that come near it. */
	struct FCollector
	{
		FVector Middle = FVector::ZeroVector;
		TArray<FVector> Points;
		TArray<int32> Triangles;

		void Add(const FVector& A, const FVector& B, const FVector& C)
		{
			FBox Bounds(ForceInit);
			Bounds += A;
			Bounds += B;
			Bounds += C;
			if (Triangles.Num() >= MostTriangles * 3 || Bounds.ComputeSquaredDistanceToPoint(Middle) > FMath::Square(Reach))
			{
				return;
			}
			for (const FVector& Point : { A, B, C })
			{
				Triangles.Add(Points.Add(Point - Middle));
			}
		}

		void AddBox(const FBox& Box, const FTransform& Where)
		{
			FVector Corners[8];
			for (int32 Index = 0; Index < 8; ++Index)
			{
				Corners[Index] = Where.TransformPosition(FVector((Index & 1) ? Box.Max.X : Box.Min.X, (Index & 2) ? Box.Max.Y : Box.Min.Y, (Index & 4) ? Box.Max.Z : Box.Min.Z));
			}
			constexpr int32 Sides[6][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 5, 7, 3 } };
			for (const auto& Side : Sides)
			{
				Add(Corners[Side[0]], Corners[Side[1]], Corners[Side[2]]);
				Add(Corners[Side[0]], Corners[Side[2]], Corners[Side[3]]);
			}
		}
	};
}

const ABcsLivingWorldActor::FSolidShape& ABcsLivingWorldActor::FindSolidShape(UStaticMesh& Mesh)
{
	TSharedPtr<FSolidShape>& Shape = SolidShapes.FindOrAdd(&Mesh);
	if (!Shape.IsValid())
	{
		Shape = MakeShared<FSolidShape>();
		FTriMeshCollisionData Data;
		// In a packaged game only models with Allow CPU Access can be read
		if (Mesh.ContainsPhysicsTriMeshData(true) && Mesh.GetPhysicsTriMeshData(&Data, true) && Data.Indices.Num() <= BcsLivingSolidParts::FinestModel)
		{
			for (const FVector3f& Point : Data.Vertices)
			{
				Shape->Points.Add(FVector(Point));
			}
			for (const FTriIndices& Triangle : Data.Indices)
			{
				Shape->Triangles.Append({ Triangle.v0, Triangle.v1, Triangle.v2 });
			}
		}
	}
	return *Shape;
}

void ABcsLivingWorldActor::UpdateSolids()
{
	using namespace BcsLivingSolidParts;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextSolids)
	{
		return;
	}
	NextSolids = Now + 0.25;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const ACharacter* Character = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
	if (!bSolidBuildings || !Character || Character->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		ClearSolids();
		return;
	}
	const FVector Middle = Character->GetActorLocation();
	TInlineComponentArray<UPrimitiveComponent*> All(this);
	TArray<UPrimitiveComponent*> Near;
	uint32 State = 0;
	for (UPrimitiveComponent* Component : All)
	{
		// Far away from the character a tile shows simple houses, near it those with modules. Only what is seen is solid
		if (Component->ComponentHasTag(SolidTag) && Component->IsVisible() && Component->Bounds.GetBox().ComputeSquaredDistanceToPoint(Middle) < FMath::Square(Reach + Way))
		{
			Near.Add(Component);
			State = HashCombine(State, static_cast<uint32>(Component->GetUniqueID()));
		}
	}
	if (State == SolidState && FVector::DistSquared(Middle, SolidCenter) < FMath::Square(Way))
	{
		return;
	}
	SolidState = State;
	SolidCenter = Middle;
	FCollector Collector;
	Collector.Middle = Middle;
	SolidBoxes = 0;
	for (UPrimitiveComponent* Component : Near)
	{
		if (UProceduralMeshComponent* Shell = Cast<UProceduralMeshComponent>(Component))
		{
			const FTransform Where = Shell->GetComponentTransform();
			for (int32 Index = 0; Index < Shell->GetNumSections(); ++Index)
			{
				const FProcMeshSection* Section = Shell->GetProcMeshSection(Index);
				for (int32 First = 0; Section && First + 2 < Section->ProcIndexBuffer.Num(); First += 3)
				{
					const auto Corner = [&](int32 Offset) { return Where.TransformPosition(Section->ProcVertexBuffer[static_cast<int32>(Section->ProcIndexBuffer[First + Offset])].Position); };
					Collector.Add(Corner(0), Corner(1), Corner(2));
				}
			}
			continue;
		}
		UInstancedStaticMeshComponent* Models = Cast<UInstancedStaticMeshComponent>(Component);
		UStaticMesh* Mesh = Models ? Models->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			continue;
		}
		const FSolidShape& Shape = FindSolidShape(*Mesh);
		const FBox Box = Mesh->GetBounds().GetBox();
		for (int32 Index = 0; Index < Models->GetInstanceCount(); ++Index)
		{
			FTransform Where;
			if (!Models->GetInstanceTransform(Index, Where, true) || Box.TransformBy(Where).ComputeSquaredDistanceToPoint(Middle) > FMath::Square(Reach))
			{
				continue;
			}
			if (Shape.Triangles.Num() == 0)
			{
				Collector.AddBox(Box, Where);
				++SolidBoxes;
				continue;
			}
			for (int32 First = 0; First + 2 < Shape.Triangles.Num(); First += 3)
			{
				Collector.Add(Where.TransformPosition(Shape.Points[Shape.Triangles[First]]), Where.TransformPosition(Shape.Points[Shape.Triangles[First + 1]]), Where.TransformPosition(Shape.Points[Shape.Triangles[First + 2]]));
			}
		}
	}
	SolidTriangles = Collector.Triangles.Num() / 3;
	if (OldSolid.IsValid())
	{
		OldSolid->DestroyComponent();
	}
	OldSolid = Solid;
	Solid.Reset();
	if (SolidTriangles == 0)
	{
		return;
	}
	UProceduralMeshComponent* Made = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
	Made->SetMobility(EComponentMobility::Movable);
	Made->bUseAsyncCooking = true;
	Made->bUseComplexAsSimpleCollision = true;
	Made->SetupAttachment(GetRootComponent());
	Made->SetWorldLocation(Middle);
	// Only characters notice it. For the physics, ships and shots nothing is there
	Made->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Made->SetCollisionObjectType(ECC_WorldStatic);
	Made->SetCollisionResponseToAllChannels(ECR_Ignore);
	Made->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Made->SetGenerateOverlapEvents(false);
	Made->SetCanEverAffectNavigation(false);
	Made->SetCastShadow(false);
	Made->SetVisibility(false);
	Made->ComponentTags.Add(TEXT("CrewCollision"));
	// Tells the world system that nobody who stands here is on a ship
	Made->ComponentTags.Add(TEXT("BcsGround"));
	Made->RegisterComponent();
	const TArray<FProcMeshTangent> NoTangents;
	Made->CreateMeshSection_LinearColor(0, Collector.Points, Collector.Triangles, TArray<FVector>(), TArray<FVector2D>(), TArray<FLinearColor>(), NoTangents, true);
	Solid = Made;
}

void ABcsLivingWorldActor::ClearSolids()
{
	for (TWeakObjectPtr<UProceduralMeshComponent>* Each : { &Solid, &OldSolid })
	{
		if (Each->IsValid())
		{
			(*Each)->DestroyComponent();
		}
		Each->Reset();
	}
	SolidState = 0;
	SolidTriangles = 0;
	SolidBoxes = 0;
}

void ABcsLivingWorldActor::SetSolidBuildings(bool bSolid)
{
	bSolidBuildings = bSolid;
	NextSolids = 0.0;
	UpdateSolids();
}

void ABcsLivingWorldActor::LogSolids() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Buildings are %s for the character: %d triangles around it, %d models only as boxes."), bSolidBuildings ? TEXT("solid") : TEXT("passable"), SolidTriangles, SolidBoxes);
#endif
}
