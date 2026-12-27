// The shape of the hull at the water: its half widths at 128 places along the ship and 32 heights, from below the waterline up to the deck, so that waves and foam also
// start at the hull when the ship pitches or rolls. A camera below the ship takes one picture of what one sees of it, that works for every ship and
// needs no collision. Without such a picture rays ask the collision, and at last the size of the ship has to do.
#include "BcsLivingShipWater.h"

#include "BcsLivingSea.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "CollisionQueryParams.h"
#include "Components/MeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DrawDebugHelpers.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "TextureResource.h"

namespace BcsLivingHull
{
	/** hull.hlsl knows the same numbers. */
	constexpr int32 Columns = 128;
	constexpr int32 Rows = 32;
	/** cm between two heights. */
	constexpr double RowStep = 50.0;
	/** How far the lowest one is below the water, and which one is just above it. */
	constexpr double Below = 7.5 * RowStep;
	constexpr int32 WaterRow = 8;
	constexpr double Height = (Rows - 1) * RowStep;
	/** Pixels of the picture along the ship. */
	constexpr int32 PhotoSize = 1024;
	/** Rays ask for so many places along the ship per frame, together that takes about half a second. */
	constexpr int32 PerFrame = 4;
	/** Less than BcsLiving::NoHull. */
	constexpr double Nothing = -1.0e9;
	/** For HullWay. */
	const TCHAR* const WayNames[] = { TEXT("by the picture of a camera"), TEXT("by its collision"), TEXT("only by its size") };

	int32 Cell(int32 Column, int32 Row)
	{
		return Row * Columns + Column;
	}
}

void UBcsLivingShipWater::MeasureHull(int32 Way)
{
	AActor* Body = Ship.Get();
	if (!Body)
	{
		return;
	}
	HullWay = Way;
	HullShip = Body;
	HullScale = Body->GetActorScale3D();
	HullLow = SeaLevel - Body->GetActorLocation().Z - BcsLivingHull::Below;
	HullParts.Reset();
	HullColumn = 0;
	const FTransform Space(Body->GetActorQuat(), Body->GetActorLocation());
	const double High = HullLow + BcsLivingHull::Height;
	HullBox = FBox(ForceInit);
	TArray<UMeshComponent*> Meshes;
	Body->GetComponents<UMeshComponent>(Meshes, true);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh->IsVisible() || (Way == 1 && !Mesh->IsQueryCollisionEnabled()))
		{
			continue;
		}
		const FBox Box = Mesh->CalcBounds(Mesh->GetComponentTransform().GetRelativeTransform(Space)).GetBox();
		if (Box.Min.Z > High || Box.Max.Z < HullLow)
		{
			continue;
		}
		HullParts.Add(FHullPart{ Mesh, Box });
		HullBox += Box;
	}
	if (!HullBox.IsValid)
	{
		HullBox = FBox(FVector(-ShipHalfLength, -ShipHalfWidth, HullLow), FVector(ShipHalfLength, ShipHalfWidth, High));
	}
	HullFrom = HullBox.Min.X - 50.0;
	HullTo = HullBox.Max.X + 50.0;
	HullWidths.Init(FVector2D(BcsLivingHull::Nothing, BcsLivingHull::Nothing), BcsLivingHull::Columns * BcsLivingHull::Rows);
	if (Way == 0)
	{
		// The first picture only makes the engine load what it needs, the second one counts
		TArray<FLinearColor> Unused;
		double Low = 0.0;
		PhotographHull(Unused, Low);
		HullPhotoAt = GetWorld()->GetTimeSeconds() + 0.7;
	}
}

int32 UBcsLivingShipWater::PhotographHull(TArray<FLinearColor>& OutDepths, double& OutLow)
{
	AActor* Body = Ship.Get();
	const double Length = HullTo - HullFrom;
	const double Wide = HullBox.GetSize().Y + 100.0;
	const int32 High = FMath::Clamp(FMath::CeilToInt32(BcsLivingHull::PhotoSize * Wide / Length / 8.0) * 8, 16, BcsLivingHull::PhotoSize);
	UTextureRenderTarget2D* Film = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
	Film->RenderTargetFormat = RTF_RGBA16f;
	Film->ClearColor = FLinearColor::Black;
	Film->InitAutoFormat(BcsLivingHull::PhotoSize, High);
	Film->UpdateResourceImmediate(true);

	USceneCaptureComponent2D* Eye = NewObject<USceneCaptureComponent2D>(GetOwner(), NAME_None, RF_Transient);
	Eye->bCaptureEveryFrame = false;
	Eye->bCaptureOnMovement = false;
	Eye->ProjectionType = ECameraProjectionMode::Orthographic;
	Eye->OrthoWidth = static_cast<float>(Length);
	// Otherwise the engine moves the eye by itself, and the distances no longer count from OutLow
	Eye->bAutoCalculateOrthoPlanes = false;
	Eye->bUpdateOrthoPlanes = false;
	Eye->CaptureSource = ESceneCaptureSource::SCS_SceneDepth;
	Eye->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Eye->ShowOnlyActorComponents(Body, true);
	Eye->TextureTarget = Film;
	Eye->SetupAttachment(GetOwner()->GetRootComponent());
	// Below the ship, looks up: to the right in the picture is the bow, up is the right side
	double Keel = HullLow;
	for (const FHullPart& Part : HullParts)
	{
		Keel = FMath::Min(Keel, Part.Box.Min.Z);
	}
	OutLow = Keel - 300.0;
	const FTransform Space(Body->GetActorQuat(), Body->GetActorLocation());
	Eye->SetWorldLocationAndRotation(Space.TransformPosition(FVector((HullFrom + HullTo) * 0.5, HullBox.GetCenter().Y, OutLow)),
		FRotationMatrix::MakeFromXZ(Space.TransformVectorNoScale(FVector(0.0, 0.0, 1.0)), Space.TransformVectorNoScale(FVector(0.0, 1.0, 0.0))).ToQuat());
	Eye->RegisterComponent();
	Eye->CaptureScene();
	if (HullPhotoAt > 0.0)
	{
		FTextureRenderTargetResource* Resource = Film->GameThread_GetRenderTargetResource();
		if (!Resource || !Resource->ReadLinearColorPixels(OutDepths, FReadSurfaceDataFlags(RCM_MinMax)))
		{
			OutDepths.Reset();
		}
	}
	Eye->DestroyComponent();
	return High;
}

void UBcsLivingShipWater::ReadHullPhoto()
{
	using namespace BcsLivingHull;
	TArray<FLinearColor> Depths;
	double Low = 0.0;
	const int32 High = PhotographHull(Depths, Low);
	HullPhotoAt = 0.0;
	if (Depths.Num() == PhotoSize * High)
	{
		const double Middle = HullBox.GetCenter().Y;
		const double Size = (HullTo - HullFrom) / PhotoSize;
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			const int32 Across = FMath::Min(FMath::RoundToInt32(static_cast<double>(Column) / (Columns - 1) * PhotoSize), PhotoSize - 1);
			for (int32 Line = 0; Line < High; ++Line)
			{
				const double Depth = Depths[Line * PhotoSize + Across].R;
				if (!(Depth > 1.0) || Depth > 60000.0)
				{
					continue;
				}
				// The lowest part of the ship here is at this height. From there up the ship is in the water
				const double Y = Middle + (High * 0.5 - Line - 0.5) * Size;
				for (int32 Row = FMath::Max(0, FMath::CeilToInt32((Low + Depth - HullLow) / RowStep)); Row < Rows; ++Row)
				{
					FVector2D& Width = HullWidths[Cell(Column, Row)];
					Width = FVector2D(FMath::Max(Width.X, Y + Size * 0.5), FMath::Max(Width.Y, Size * 0.5 - Y));
				}
			}
		}
	}
	FinishHull();
}

void UBcsLivingShipWater::UpdateHull()
{
	AActor* Body = Ship.Get();
	if (!Body || !Sea->IsSeaVisible())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const double Water = SeaLevel - Body->GetActorLocation().Z;
	// A ship that sinks into the water at the start of the level first has to float, or there is no hull at the water to be found.
	// In high waves a small boat never rests, it does not wait longer than half a minute
	if (HullSeen.Get() != Body)
	{
		HullSeen = Body;
		HullSince = Now;
		HullRest = Now;
	}
	if (FMath::Abs(ShipVelocity.Z) > 60.0)
	{
		HullRest = Now;
	}
	const bool bFloats = Now - HullRest > 1.0 || Now - HullSince > 30.0;
	if (HullColumn < 0)
	{
		if (HullShip.Get() != Body || !HullScale.Equals(Body->GetActorScale3D(), 0.01))
		{
			bHullReady = false;
			HullWater = Water;
			HullTries = 0;
			NextHull = Now + 3.0;
			if (bFloats)
			{
				MeasureHull(0);
			}
			return;
		}
		HullWater = FMath::Lerp(HullWater, Water, FMath::Min(1.0, GetWorld()->GetDeltaSeconds() * 0.5));
		const bool bDeeper = FMath::Abs(HullWater - HullLow - BcsLivingHull::Below) > BcsLivingHull::Below * 0.5;
		// A ship that was just put somewhere else is not in the water yet, then the picture shows no hull. It gets a few more chances
		const bool bAgain = HullWay > 0 && HullTries < 3;
		if (bFloats && Now > NextHull && (bDeeper || bAgain))
		{
			HullTries += bAgain ? 1 : 0;
			NextHull = Now + (bAgain ? 5.0 : 20.0);
			MeasureHull(0);
		}
		return;
	}

	if (HullWay == 0)
	{
		if (Now >= HullPhotoAt)
		{
			ReadHullPhoto();
		}
		return;
	}
	const FTransform Space(Body->GetActorQuat(), Body->GetActorLocation());
	FCollisionQueryParams Query(FName(TEXT("BcsLivingHull")), true, GetOwner());
	const double Middle = HullBox.GetCenter().Y;
	const double Reach = HullBox.GetExtent().Y + 100.0;
	for (int32 Step = 0; Step < BcsLivingHull::PerFrame && HullColumn < BcsLivingHull::Columns; ++Step, ++HullColumn)
	{
		const double X = FMath::Lerp(HullFrom, HullTo, static_cast<double>(HullColumn) / (BcsLivingHull::Columns - 1));
		for (int32 Row = 0; Row < BcsLivingHull::Rows; ++Row)
		{
			const double Z = HullLow + Row * BcsLivingHull::RowStep;
			FVector2D& Width = HullWidths[BcsLivingHull::Cell(HullColumn, Row)];
			if (HullWay == 2)
			{
				// Pointed at the bow, blunt at the stern
				const double Along = (X - HullBox.GetCenter().X) / FMath::Max(HullBox.GetExtent().X, 1.0);
				const double Bow = FMath::Clamp((Along - 0.35) / 0.65, 0.0, 1.0);
				const double Half = FMath::Abs(Along) < 1.0 ? HullBox.GetExtent().Y * 0.9 * FMath::Sqrt(1.0 - Bow * Bow) * FMath::Sqrt(FMath::Min((1.0 + Along) / 0.12, 1.0)) : 0.0;
				if (Half > 1.0)
				{
					Width = FVector2D(Middle + Half, Half - Middle);
				}
				continue;
			}
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const double Sign = Side == 0 ? 1.0 : -1.0;
				const FVector Start = Space.TransformPosition(FVector(X, Middle + Sign * Reach, Z));
				const FVector End = Space.TransformPosition(FVector(X, Middle, Z));
				for (const FHullPart& Part : HullParts)
				{
					UMeshComponent* Mesh = Part.Mesh.Get();
					FHitResult Hit;
					if (!Mesh || X < Part.Box.Min.X || X > Part.Box.Max.X || Z < Part.Box.Min.Z || Z > Part.Box.Max.Z || !Mesh->LineTraceComponent(Hit, Start, End, Query))
					{
						continue;
					}
					const double Out = Sign * Space.InverseTransformPosition(Hit.ImpactPoint).Y;
					(Side == 0 ? Width.X : Width.Y) = FMath::Max(Side == 0 ? Width.X : Width.Y, Out);
				}
			}
			// A gap in one side only: the other side stands for both
			const bool bRight = Width.X > BcsLivingHull::Nothing * 0.5;
			const bool bLeft = Width.Y > BcsLivingHull::Nothing * 0.5;
			if (bRight != bLeft)
			{
				Width = bRight ? FVector2D(Width.X, Width.X - 2.0 * Middle) : FVector2D(Width.Y + 2.0 * Middle, Width.Y);
			}
		}
	}
	if (HullColumn >= BcsLivingHull::Columns)
	{
		FinishHull();
	}
}

void UBcsLivingShipWater::FinishHull()
{
	using namespace BcsLivingHull;
	HullColumn = -1;
	const double StepX = (HullTo - HullFrom) / (Columns - 1);
	const auto IsThere = [this](int32 Column, int32 Row) { return HullWidths[Cell(Column, Row)].X > Nothing * 0.5; };
	const int32 Middle = WaterRow;
	int32 First = Columns;
	int32 Last = -1;
	int32 Found = 0;
	for (int32 Column = 0; Column < Columns; ++Column)
	{
		if (IsThere(Column, Middle))
		{
			First = FMath::Min(First, Column);
			Last = Column;
			++Found;
		}
	}
	if (HullWay < 2 && (Found < 12 || Found * StepX < ShipHalfLength * 0.8))
	{
		// The hull is not to be found this way, the next one does with less
		MeasureHull(HullWay + 1);
		return;
	}
	HullStern = HullFrom + First * StepX;
	HullBow = HullFrom + Last * StepX;

	std::vector<std::array<double, 2>> Widths;
	Widths.reserve(HullWidths.Num());
	for (const FVector2D& Width : HullWidths)
	{
		Widths.push_back({ Width.X, Width.Y });
	}
	// One more place per height, there stand the ends of the ship
	TArray<FFloat16Color> Pixels;
	Pixels.Reserve((Columns + 1) * Rows);
	for (const std::array<float, 4>& Pixel : BcsLiving::HullPixels(Widths, Columns, Rows, HullFrom, StepX))
	{
		Pixels.Add(FFloat16Color(FLinearColor(Pixel[0], Pixel[1], Pixel[2], Pixel[3])));
	}
	if (!HullTexture)
	{
		HullTexture = UTexture2D::CreateTransient(Columns + 1, Rows, PF_FloatRGBA);
		if (!HullTexture)
		{
			return;
		}
		HullTexture->SRGB = false;
		HullTexture->Filter = TF_Bilinear;
		HullTexture->AddressX = TA_Clamp;
		HullTexture->AddressY = TA_Clamp;
	}
	if (HullTexture->GetPlatformData() && HullTexture->GetPlatformData()->Mips.Num() > 0)
	{
		FTexture2DMipMap& Mip = HullTexture->GetPlatformData()->Mips[0];
		if (void* Target = Mip.BulkData.Lock(LOCK_READ_WRITE))
		{
			FMemory::Memcpy(Target, Pixels.GetData(), Pixels.Num() * sizeof(FFloat16Color));
		}
		Mip.BulkData.Unlock();
		HullTexture->UpdateResource();
	}
	bHullReady = true;
	LogHull(false);
}

FBcsHullView UBcsLivingShipWater::GetHull() const
{
	FBcsHullView View;
	if (bHullReady)
	{
		View.bReady = true;
		View.Shape = HullTexture;
		View.Span = FLinearColor(static_cast<float>(HullFrom), static_cast<float>(1.0 / (HullTo - HullFrom)), static_cast<float>(HullLow), static_cast<float>(1.0 / (BcsLivingHull::Height)));
		View.Stern = HullStern;
		View.Bow = HullBow;
		View.Water = HullWater;
	}
	return View;
}

FVector2D UBcsLivingShipWater::GetHullWidths(double X) const
{
	using namespace BcsLivingHull;
	const int32 Column = bHullReady ? FMath::RoundToInt32((X - HullFrom) / (HullTo - HullFrom) * (Columns - 1)) : -1;
	if (Column < 0 || Column >= Columns || !HullWidths.IsValidIndex(Cell(Column, WaterRow)))
	{
		return FVector2D::ZeroVector;
	}
	const FVector2D& Width = HullWidths[Cell(Column, WaterRow)];
	return FVector2D(FMath::Max(Width.X, 0.0), FMath::Max(Width.Y, 0.0));
}

double UBcsLivingShipWater::GetHullTop(double X) const
{
	using namespace BcsLivingHull;
	const int32 Column = bHullReady ? FMath::RoundToInt32((X - HullFrom) / (HullTo - HullFrom) * (Columns - 1)) : -1;
	if (Column < 0 || Column >= Columns || !HullWidths.IsValidIndex(Cell(Column, Rows - 1)))
	{
		return 0.0;
	}
	const auto Wide = [&](int32 Row) { const FVector2D& Width = HullWidths[Cell(Column, Row)]; return FMath::Max(Width.X, 0.0) + FMath::Max(Width.Y, 0.0); };
	const double Widest = Wide(Rows - 1);
	if (Wide(WaterRow) <= 0.0 || Widest < 1.08 * Wide(WaterRow))
	{
		return 0.0;
	}
	int32 Row = WaterRow;
	while (Wide(Row) < 0.97 * Widest)
	{
		++Row;
	}
	return HullLow + Row * RowStep - HullWater;
}

void UBcsLivingShipWater::DrawHullInSea()
{
	UMaterialInstanceDynamic* Water = Sea->GetMaterial();
	if (!Water || !Sea->IsSeaVisible())
	{
		return;
	}
	const FVector Origin = GetLivingWorld()->GetMaterialOrigin();
	Water->SetVectorParameterValue(TEXT("HullSpan"), GetHull().Span);
	if (Ship.IsValid() && bHullReady)
	{
		const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
		Water->SetVectorParameterValue(TEXT("Hull"), FLinearColor(static_cast<float>(ShipLocation.X - Origin.X), static_cast<float>(ShipLocation.Y - Origin.Y), static_cast<float>(FMath::Cos(Course)), static_cast<float>(FMath::Sin(Course))));
		double Ground = 0.0;
		double Shore = 0.0;
		const double Deep = GetLivingWorld()->ReadGround(ShipLocation, Ground, Shore) ? BcsLiving::Smooth(900.0, 2400.0, -Ground) : 1.0;
		// How the ship leans moves the line of the water along the hull
		const FVector Up = Ship->GetActorUpVector();
		Water->SetVectorParameterValue(TEXT("HullLean"), FLinearColor(static_cast<float>(ShipLocation.Z - SeaLevel), static_cast<float>(-Up.X * FMath::Cos(Course) - Up.Y * FMath::Sin(Course)), static_cast<float>(Up.X * FMath::Sin(Course) - Up.Y * FMath::Cos(Course)), static_cast<float>(Deep)));
		Water->SetTextureParameterValue(TEXT("HullShape"), HullTexture);
	}
}

void UBcsLivingShipWater::LogHull(bool bDraw) const
{
#if !UE_BUILD_SHIPPING
	using namespace BcsLivingHull;
	const AActor* Body = HullShip.Get();
	if (!Body || !bHullReady)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  Hull: not measured yet"));
		return;
	}
	double Widest = 0.0;
	const int32 Row = FMath::Clamp(FMath::RoundToInt32((SeaLevel - Body->GetActorLocation().Z - HullLow) / RowStep), 0, Rows - 1);
	const FTransform Space(Body->GetActorQuat(), Body->GetActorLocation());
	FVector Before[2] = { FVector::ZeroVector, FVector::ZeroVector };
	for (int32 Column = 0; Column < Columns; ++Column)
	{
		const FVector2D& Width = HullWidths[Cell(Column, Row)];
		if (Width.X < Nothing * 0.5)
		{
			continue;
		}
		Widest = FMath::Max(Widest, Width.X + Width.Y);
		const double X = FMath::Lerp(HullFrom, HullTo, static_cast<double>(Column) / (Columns - 1));
		if (!bDraw)
		{
			continue;
		}
		if (Column % 8 == 0)
		{
			UE_LOG(LogBcsLivingWorld, Display, TEXT("    %7.1f m: left %5.2f m, right %5.2f m"), X / 100.0, Width.Y / 100.0, Width.X / 100.0);
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FVector Place = Space.TransformPosition(FVector(X, Side == 0 ? Width.X : -Width.Y, HullLow + Row * RowStep));
			Place.Z = SeaLevel + 20.0;
			if (!Before[Side].IsZero())
			{
				DrawDebugLine(GetWorld(), Before[Side], Place, FColor::Orange, false, 15.f, 0, 6.f);
			}
			Before[Side] = Place;
		}
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  Hull of %s at the water: %.1f m long, %.1f m wide. The box around it: %.1f m wide. Found %s."), *GetNameSafe(Body), (HullBow - HullStern) / 100.0, Widest / 100.0, HullBox.GetSize().Y / 100.0, WayNames[HullWay]);
#endif
}
