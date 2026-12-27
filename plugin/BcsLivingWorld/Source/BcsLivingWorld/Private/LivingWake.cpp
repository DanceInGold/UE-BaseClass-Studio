// Waves of the own ship: a small wave simulation around it, one picture per frame. No foam, only the shape of the water
#include "BcsLivingShipWater.h"

#include "BcsLivingSea.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#include "UObject/Class.h"
#include "UObject/UObjectGlobals.h"

namespace BcsLivingWake
{
	/** The V behind a ship always opens by 19.5 degrees to each side. That is the angle of waves that run a third as fast as the ship. */
	constexpr double KelvinShare = 0.334;
	/** The picture reaches further to the back than to the front, this share of its size. */
	constexpr double Back = 0.24;
}

void UBcsLivingShipWater::StartWake()
{
	WakeMaterial = GetLivingWorld()->MakeMaterial(TEXT("M_LW_Wake"));
	if (!WakeMaterial)
	{
		// Not built yet, do not ask again every frame
		bNoWakeMaterial = true;
		return;
	}
	const int32 Resolutions[] = { 512, 768, 1024, 1536 };
	const int32 Resolution = Resolutions[FMath::Clamp(LivingQuality, 0, 3)];
	WakeSide = FMath::Clamp(ShipHalfLength * 8.4, 22000.0, 70000.0);
	WakeHalfLength = ShipHalfLength;
	const auto Target = [this, Resolution](const TCHAR* Name)
	{
		UTextureRenderTarget2D* Made = NewObject<UTextureRenderTarget2D>(this, MakeUniqueObjectName(this, UTextureRenderTarget2D::StaticClass(), Name), RF_Transient);
		Made->RenderTargetFormat = RTF_RGBA16f;
		Made->ClearColor = FLinearColor::Black;
		Made->AddressX = TA_Clamp;
		Made->AddressY = TA_Clamp;
		Made->InitAutoFormat(Resolution, Resolution);
		Made->UpdateResourceImmediate(true);
		return Made;
	};
	WakeNow = Target(TEXT("BcsWakeA"));
	WakeNext = Target(TEXT("BcsWakeB"));
	bWakeEmpty = true;
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Waves of %s: %.0f m around it with %d cells."), *GetNameSafe(Ship.Get()), WakeSide / 100.0, Resolution);
}

void UBcsLivingShipWater::StopWake()
{
	WakeNow = nullptr;
	WakeNext = nullptr;
	if (Sea->GetMaterial())
	{
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("WakePlace"), FLinearColor(0.f, 0.f, 0.f, 0.f));
	}
}

void UBcsLivingShipWater::UpdateWake(float DeltaSeconds)
{
	const double Most = FMath::Max(WakeStrength, WakeDepth);
	const bool bWanted = Most > 0.0 && !bNoWakeMaterial && Sea->IsSeaVisible() && Sea->GetMaterial() && Ship.IsValid() && bHullReady && ShipHalfLength > 300.0;
	if (!bWanted || (WakeNow && FMath::Abs(WakeHalfLength / ShipHalfLength - 1.0) > 0.1))
	{
		if (WakeNow)
		{
			StopWake();
		}
		return;
	}
	if (!WakeNow)
	{
		StartWake();
		if (!WakeNow)
		{
			return;
		}
	}
	const double Cell = WakeSide / WakeNow->SizeX;
	const double Speed = ShipVelocity.Size2D();
	const FVector2D Place(ShipLocation.X, ShipLocation.Y);
	const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
	const FVector2D Forward(FMath::Cos(Course), FMath::Sin(Course));
	if (FVector2D::DistSquared(Place, WakeShip) > FMath::Square(WakeSide * 0.1))
	{
		// The ship jumped to another place
		bWakeEmpty = true;
	}
	if (bWakeEmpty)
	{
		WakeShip = Place;
		WakeCourse = Course;
	}
	// The picture moves in whole cells, so the waves stay where they are in the world
	const FVector2D Wanted = Place - Forward * (WakeSide * BcsLivingWake::Back * BcsLiving::Smooth(100.0, 500.0, Speed));
	const auto Snap = [Cell](double Value) { return FMath::RoundToDouble(Value / Cell) * Cell; };
	if (bWakeEmpty)
	{
		WakeCenter = FVector2D(Snap(Wanted.X), Snap(Wanted.Y));
	}

	const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaSeconds * 45.f), 1, 4);
	const double Time = FMath::Clamp(static_cast<double>(DeltaSeconds) / Steps, 0.0005, 1.0 / 30.0);
	const double Waves = FMath::Min(FMath::Clamp(Speed * BcsLivingWake::KelvinShare, 150.0, 800.0) / Cell, 0.8 / Time);
	const double Half = WakeNow->SizeX * 0.5;
	const double Turn = std::remainder(Course - WakeCourse, BcsLiving::TwoPi);
	WakeTurn = FMath::Lerp(WakeTurn, FMath::Abs(Turn) / FMath::Max(static_cast<double>(DeltaSeconds), 0.0005), FMath::Min(1.0, DeltaSeconds * 4.0));
	const double Push = BcsLiving::BowPush(Speed, ShipHalfWidth, ShipHalfLength, WakeTurn);
	const FBcsBowPush Extra = GetBowPush();
	// What other systems add at the bow may stand on top of that
	const BcsLiving::FBowBreak Break = BcsLiving::BowBreak(Speed, ShipHalfWidth, ShipHalfLength, WakeTurn);
	WakeMaterial->SetVectorParameterValue(TEXT("Bow"), FLinearColor(static_cast<float>(Extra.RiseLeft), static_cast<float>(Extra.RiseRight), static_cast<float>(Break.Height + FMath::Max(Extra.RiseLeft, Extra.RiseRight)), static_cast<float>(Break.Rate)));
	const FVector2D From = WakeShip;
	const auto Hull = [&](double Share, const FVector2D& Center)
	{
		const FVector2D Where = (FMath::Lerp(From, Place, Share) - Center) / Cell;
		const double Angle = WakeCourse + Turn * Share;
		return FLinearColor(static_cast<float>(Where.X + Half), static_cast<float>(Where.Y + Half), static_cast<float>(FMath::Cos(Angle)), static_cast<float>(FMath::Sin(Angle)));
	};
	WakeMaterial->SetTextureParameterValue(TEXT("HullShape"), HullTexture);
	WakeMaterial->SetVectorParameterValue(TEXT("HullSpan"), GetHull().Span);
	WakeMaterial->SetVectorParameterValue(TEXT("HullLook"), FLinearColor(static_cast<float>(Cell), static_cast<float>(HullWater), static_cast<float>(HullStern), static_cast<float>(HullBow)));
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		// The middle follows slowly, a ship that starts or turns must not tear the picture away
		const FVector2D Next = FMath::Lerp(WakeCenter, Wanted, FMath::Min(1.0, Time * 2.0)) + (Place - From) / Steps * (1.0 - FMath::Min(1.0, Time * 2.0));
		const FVector2D Center(Snap(Next.X), Snap(Next.Y));
		const FVector2D Shift = (Center - WakeCenter) / WakeSide;
		WakeMaterial->SetTextureParameterValue(TEXT("Before"), WakeNow);
		WakeMaterial->SetVectorParameterValue(TEXT("Shift"), FLinearColor(static_cast<float>(Shift.X), static_cast<float>(Shift.Y), static_cast<float>(Cell / WakeSide), bWakeEmpty ? 1.f : 0.f));
		WakeMaterial->SetVectorParameterValue(TEXT("HullBefore"), Hull(static_cast<double>(Index) / Steps, Center));
		WakeMaterial->SetVectorParameterValue(TEXT("Hull"), Hull(static_cast<double>(Index + 1) / Steps, Center));
		WakeMaterial->SetVectorParameterValue(TEXT("Step"), FLinearColor(static_cast<float>(Time), static_cast<float>(Waves), static_cast<float>(Push), 0.f));
		UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, WakeNext, WakeMaterial);
		Swap(WakeNow, WakeNext);
		WakeCenter = Center;
		bWakeEmpty = false;
	}
	WakeShip = Place;
	WakeCourse = Course;

	const FVector Origin = GetLivingWorld()->GetMaterialOrigin();
	Sea->GetMaterial()->SetTextureParameterValue(TEXT("WakeMap"), WakeNow);
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("WakePlace"), FLinearColor(static_cast<float>(WakeCenter.X - Origin.X), static_cast<float>(WakeCenter.Y - Origin.Y), static_cast<float>(1.0 / WakeSide), static_cast<float>(FMath::Min(Most, 1.0))));
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("WakeRise"), FLinearColor(static_cast<float>(WakeStrength), static_cast<float>(WakeDepth), 0.f, 0.f));
	// The low waves of a slow ship are shown steeper, or the wind waves would swallow them
	const double Fast = BcsLiving::Smooth(600.0, 1500.0, Speed);
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("WakeLook"), FLinearColor(static_cast<float>(Cell / WakeSide), static_cast<float>(BcsLiving::Mix(3.2, 1.7, Fast)), static_cast<float>(1.0 / BcsLiving::Mix(28.0, 70.0, Fast)), 0.f));
}

void UBcsLivingShipWater::LogWake() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  Waves of the ship: upwards %.2f, downwards %.2f."), WakeStrength, WakeDepth);
	FTextureRenderTargetResource* Resource = WakeNow && !bWakeEmpty && Ship.IsValid() ? WakeNow->GameThread_GetRenderTargetResource() : nullptr;
	TArray<FLinearColor> Pixels;
	if (!Resource || !Resource->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)))
	{
		return;
	}
	const int32 Size = WakeNow->SizeX;
	const double Cell = WakeSide / Size;
	const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
	const FVector2D Forward(FMath::Cos(Course), FMath::Sin(Course));
	double High = 0.0;
	double Deep = 0.0;
	FVector2D HighAt = FVector2D::ZeroVector;
	FVector2D DeepAt = FVector2D::ZeroVector;
	for (int32 Index = 0; Index < Pixels.Num(); ++Index)
	{
		const FVector2D Off = WakeCenter + FVector2D((Index % Size + 0.5 - Size * 0.5) * Cell, (Index / Size + 0.5 - Size * 0.5) * Cell) - FVector2D(ShipLocation.X, ShipLocation.Y);
		const FVector2D At(Off.X * Forward.X + Off.Y * Forward.Y, Off.Y * Forward.X - Off.X * Forward.Y);
		if (At.X > HullStern && At.X < HullBow && FMath::Abs(At.Y) < ShipHalfWidth)
		{
			continue;
		}
		const double Height = Pixels[Index].R * (Pixels[Index].R > 0.f ? WakeStrength : WakeDepth);
		if (Height > High)
		{
			High = Height;
			HighAt = At;
		}
		if (Height < Deep)
		{
			Deep = Height;
			DeepAt = At;
		}
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("    Highest %.0f cm at %.0f m ahead and %.0f m right of the ship, deepest %.0f cm at %.0f m ahead and %.0f m right."), High, HighAt.X / 100.0, HighAt.Y / 100.0, Deep, DeepAt.X / 100.0, DeepAt.Y / 100.0);
	const int32 Steps[] = { -10, -3, 1, 3, 6, 10, 20, 40, 80 };
	FString Line;
	for (const int32 Step : Steps)
	{
		const FVector2D Off = FVector2D(ShipLocation.X, ShipLocation.Y) + Forward * (HullStern - Step * 100.0) - WakeCenter;
		const int32 X = static_cast<int32>(FMath::FloorToDouble(Off.X / Cell + Size * 0.5));
		const int32 Y = static_cast<int32>(FMath::FloorToDouble(Off.Y / Cell + Size * 0.5));
		if (X >= 0 && Y >= 0 && X < Size && Y < Size)
		{
			const float Height = Pixels[Y * Size + X].R;
			Line += FString::Printf(TEXT(" %d m: %.0f"), Step, Height * (Height > 0.f ? WakeStrength : WakeDepth));
		}
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("    Height in cm behind the stern (negative numbers lie under the ship):%s"), *Line);
#endif
}
