// Foam of the own ship, two systems that know nothing of each other: the foam the bow throws aside, which lies beside the hull and is gone after some
// seconds, and the trail behind the propellers, which stays for a minute or more. Each has a picture of its own that lies still on the water and only
// follows the ship in whole cells. New foam is made from the measured hull (foam.hlsl), the same to the left and to the right.
// The density of FluidNinja did this before. Its current ran at 45 degrees to the map instead of straight back, and its field ends 200 m from the ship.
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

namespace BcsLivingFoam
{
	/** cm after which the noise of the edges repeats, beside the hull and in the trail. */
	constexpr double SideNoise = 6000.0;
	constexpr double TrailNoise = 9000.0;
	/** How far the middle of the picture lies behind the ship, as a share of its size. */
	constexpr double SideBack = 0.14;
	constexpr double TrailBack = 0.42;

	FLinearColor Color(double R, double G, double B, double A)
	{
		return FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), static_cast<float>(A));
	}
}

bool UBcsLivingShipWater::StartFoam(FBcsFoamPicture& Picture, double Side)
{
	if (bNoFoamMaterial)
	{
		return false;
	}
	Picture.Material = GetLivingWorld()->MakeMaterial(TEXT("M_LW_ShipFoam"));
	if (!Picture.Material)
	{
		// Not built yet, do not ask again every frame
		bNoFoamMaterial = true;
		return false;
	}
	const int32 Resolutions[] = { 512, 768, 1024, 1024 };
	const int32 Resolution = Resolutions[FMath::Clamp(LivingQuality, 0, 3)];
	const auto Target = [this, Resolution]()
	{
		UTextureRenderTarget2D* Made = NewObject<UTextureRenderTarget2D>(this, MakeUniqueObjectName(this, UTextureRenderTarget2D::StaticClass(), TEXT("BcsShipFoam")), RF_Transient);
		Made->RenderTargetFormat = RTF_R16f;
		Made->ClearColor = FLinearColor::Black;
		Made->AddressX = TA_Clamp;
		Made->AddressY = TA_Clamp;
		Made->InitAutoFormat(Resolution, Resolution);
		Made->UpdateResourceImmediate(true);
		return Made;
	};
	Picture.Now = Target();
	Picture.Next = Target();
	Picture.Side = Side;
	Picture.bEmpty = true;
	return true;
}

void UBcsLivingShipWater::StopFoam()
{
	SideFoam = FBcsFoamPicture();
	TrailPicture = FBcsFoamPicture();
	if (Sea->GetMaterial())
	{
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("SidePlace"), FLinearColor(0.f, 0.f, 0.f, 0.f));
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("TrailPlace"), FLinearColor(0.f, 0.f, 0.f, 0.f));
	}
}

void UBcsLivingShipWater::StepFoam(FBcsFoamPicture& Picture, const BcsLiving::FFoamMaker& Maker, double Back, double Noise, double Time, double Rough)
{
	const FVector2D Place(ShipLocation.X, ShipLocation.Y);
	// Only the picture beside the hull reaches the bow
	const FBcsBowPush Extra = &Picture == &SideFoam ? GetBowPush() : FBcsBowPush();
	Picture.Left = FMath::Max3(Maker.Strength, Extra.FoamLeft, Extra.FoamRight) > 0.01 ? 1.0 / FMath::Max(Maker.Loss, 0.001) : Picture.Left - Time;
	if (Picture.Left <= 0.0)
	{
		// The ship lies still and all foam is gone, nothing to draw
		Picture.bEmpty = true;
		return;
	}
	const int32 Size = Picture.Now->SizeX;
	const double Cell = Picture.Side / Size;
	const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
	const FVector2D Forward(FMath::Cos(Course), FMath::Sin(Course));
	const auto Snap = [Cell](double Value) { return FMath::RoundToDouble(Value / Cell) * Cell; };
	// Most of the picture lies behind the ship. Its middle follows slowly when the ship starts or turns
	const FVector2D Wanted = Place - Forward * (Picture.Side * Back * BcsLiving::Smooth(100.0, 500.0, ShipVelocity.Size2D()));
	const double Follow = FMath::Min(1.0, Time * 2.0);
	const FVector2D Next = Picture.bEmpty ? Wanted : FMath::Lerp(Picture.Center, Wanted, Follow) + (Place - FoamShip) * (1.0 - Follow);
	const FVector2D Center(Snap(Next.X), Snap(Next.Y));
	const FVector2D Shift = Picture.bEmpty ? FVector2D::ZeroVector : (Center - Picture.Center) / Picture.Side;
	const FVector2D Where = (Place - Center) / Cell + FVector2D(Size * 0.5, Size * 0.5);
	using BcsLivingFoam::Color;
	Picture.Material->SetTextureParameterValue(TEXT("Before"), Picture.Now);
	Picture.Material->SetTextureParameterValue(TEXT("HullShape"), HullTexture);
	Picture.Material->SetVectorParameterValue(TEXT("HullSpan"), GetHull().Span);
	Picture.Material->SetVectorParameterValue(TEXT("HullLook"), Color(Cell, HullWater, HullStern, HullBow));
	Picture.Material->SetVectorParameterValue(TEXT("Hull"), Color(Where.X, Where.Y, Forward.X, Forward.Y));
	Picture.Material->SetVectorParameterValue(TEXT("Shift"), Color(Shift.X, Shift.Y, 1.0 / Size, Picture.bEmpty ? 1.0 : 0.0));
	Picture.Material->SetVectorParameterValue(TEXT("Wide"), Color(Maker.WideStern, Maker.WideBow, Maker.From, Maker.To));
	Picture.Material->SetVectorParameterValue(TEXT("Bow"), Color(Extra.FoamLeft, Extra.FoamRight, 0.0, 0.0));
	Picture.Material->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 100.f));
	Picture.Material->SetScalarParameterValue(TEXT("Under"), static_cast<float>(Maker.Under));
	Picture.Material->SetVectorParameterValue(TEXT("Life"), Color(Maker.Strength, FMath::Exp(-Maker.Share * Time), Maker.Loss * Time, Maker.Spread * Time / (3.0 * Cell)));
	Picture.Material->SetVectorParameterValue(TEXT("Eddy"), Color(BcsLiving::Wrap(Center.X - Picture.Side * 0.5, Noise * 100.0) / Noise, BcsLiving::Wrap(Center.Y - Picture.Side * 0.5, Noise * 100.0) / Noise, Cell / Noise, Maker.Eddies * Time / Cell));
	// Wind draws the holes out into streaks
	Picture.Material->SetVectorParameterValue(TEXT("Tear"), Color(FMath::Cos(Sea->GetSeaWindDirection()), FMath::Sin(Sea->GetSeaWindDirection()), 1.0 / BcsLiving::Mix(1.0, 1.8, Rough), Maker.Tear));
	UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, Picture.Next, Picture.Material);
	Swap(Picture.Now, Picture.Next);
	Picture.Center = Center;
	Picture.bEmpty = false;
}

double UBcsLivingShipWater::GetFoamTearing() const
{
	return BcsLiving::Limit(BcsLiving::Tearing(Sea->GetWaveHeight(), Sea->GetSeaWind(), GetLivingWorld()->GetWeather().Rain) * FoamTearing);
}

void UBcsLivingShipWater::UpdateShipFoam(float DeltaSeconds)
{
	if (!Sea->GetMaterial())
	{
		return;
	}
	const FVector Origin = GetLivingWorld()->GetMaterialOrigin();
	const double Speed = ShipVelocity.Size2D();
	const FVector2D Place(ShipLocation.X, ShipLocation.Y);
	const double Rough = GetFoamTearing();
	const bool bShip = Sea->IsSeaVisible() && Ship.IsValid() && bHullReady && ShipHalfLength > 300.0;
	if (!bShip || (SideFoam.Now && FMath::Abs(FoamHalfLength / ShipHalfLength - 1.0) > 0.1))
	{
		if (SideFoam.Now || TrailPicture.Now)
		{
			StopFoam();
		}
	}
	if (bShip)
	{
		// Only when it goes ahead, otherwise there is no white water behind the stern
		const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
		const double Ahead = FMath::Max(0.0, ShipVelocity.X * FMath::Cos(Course) + ShipVelocity.Y * FMath::Sin(Course));
		const double Time = FMath::Clamp(static_cast<double>(DeltaSeconds), 0.0005, 0.1);
		if (FVector2D::DistSquared(Place, FoamShip) > FMath::Square(FMath::Max(ShipHalfLength, 2000.0)))
		{
			// The ship jumped to another place, the water there is still untouched
			SideFoam.bEmpty = TrailPicture.bEmpty = true;
			SideFoam.Left = TrailPicture.Left = 0.0;
		}
		const auto Draw = [&](FBcsFoamPicture& Picture, const TCHAR* Map, const TCHAR* Where, double Amount, double Side, const BcsLiving::FFoamMaker& Maker, double Back, double Noise)
		{
			if (Amount > 0.0 && (Picture.Now || StartFoam(Picture, Side)))
			{
				StepFoam(Picture, Maker, Back, Noise, Time, Rough);
				Sea->GetMaterial()->SetTextureParameterValue(Map, Picture.Now);
			}
			else
			{
				Picture.bEmpty = true;
			}
			Sea->GetMaterial()->SetVectorParameterValue(Where, Picture.bEmpty ? FLinearColor(0.f, 0.f, 0.f, 0.f) : BcsLivingFoam::Color(Picture.Center.X - Origin.X, Picture.Center.Y - Origin.Y, 1.0 / Picture.Side, Amount));
		};
		Draw(SideFoam, TEXT("SideFoam"), TEXT("SidePlace"), ShipFoam, FMath::Clamp(ShipHalfLength * 5.0, 6000.0, 60000.0), BcsLiving::HullFoam(Ahead, ShipHalfWidth, Rough), BcsLivingFoam::SideBack, BcsLivingFoam::SideNoise);
		Draw(TrailPicture, TEXT("TrailFoam"), TEXT("TrailPlace"), TrailFoam, FMath::Clamp(ShipHalfLength * 16.0, 20000.0, 140000.0), BcsLiving::TrailFoam(Ahead, ShipHalfWidth, TrailTime, Rough), BcsLivingFoam::TrailBack, BcsLivingFoam::TrailNoise);
		FoamHalfLength = ShipHalfLength;
	}
	FoamShip = Place;

	// At rest the waves only leave a thin rim at the hull, under way it covers the step between the hull and the cells of the pictures
	const double Reach = BcsLiving::Mix(FMath::Min(15.0 + Sea->GetSeaWind() * 1.2, 45.0), FoamReach, BcsLiving::Smooth(80.0, 900.0, Speed));
	// One of the two pictures of the threads is turned by 3-4-5, so both fit together again after 5 patterns
	const double Again = LaceTile * 5.0;
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("LacePlace"), BcsLivingFoam::Color(BcsLiving::Wrap(Origin.X, Again) / LaceTile, BcsLiving::Wrap(Origin.Y, Again) / LaceTile, 1.0 / LaceTile, LaceContrast));
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("LaceLook"), BcsLivingFoam::Color(LaceStrength, LaceDensity, LaceFlow, Reach));
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("LaceShare"), FLinearColor(bHullReady ? static_cast<float>(ShipFoam) : 0.f, NinjaLace ? static_cast<float>(NinjaLace->GetSizeX()) : 512.f, static_cast<float>(Rough), 0.f));
	if (NinjaLace)
	{
		Sea->GetMaterial()->SetTextureParameterValue(TEXT("Lace"), NinjaLace);
	}
}

void UBcsLivingShipWater::SetShipFoam(const TArray<double>& Values)
{
	double* const Looks[] = { &FoamReach, &LaceTile, &LaceStrength, &LaceDensity, &LaceContrast, &LaceFlow };
	if (Values.Num() > 0)
	{
		ShipFoam = FMath::Clamp(Values[0], 0.0, 2.0);
	}
	for (int32 Index = 0; Index < FMath::Min(Values.Num() - 1, static_cast<int32>(UE_ARRAY_COUNT(Looks))); ++Index)
	{
		if (Values[Index + 1] >= 0.0)
		{
			*Looks[Index] = Index < 2 ? FMath::Max(Values[Index + 1], 10.0) : Values[Index + 1];
		}
	}
}

void UBcsLivingShipWater::LogShipFoam() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  Foam at the hull %.2f, trail %.2f for %.0f s. The sea tears it %.2f of 1 (waves %.1f m, wind %.0f m/s). Rim %.0f cm, pattern %.0f cm, strength %.1f, density %.1f, contrast %.2f, flow %.2f. Texture %s."), ShipFoam, TrailFoam, TrailTime, GetFoamTearing(), Sea->GetWaveHeight(), Sea->GetSeaWind(), FoamReach, LaceTile, LaceStrength, LaceDensity, LaceContrast, LaceFlow, *GetNameSafe(NinjaLace));
	if (!Ship.IsValid())
	{
		return;
	}
	const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
	const FVector2D Forward(FMath::Cos(Course), FMath::Sin(Course));
	const FBcsFoamPicture* const Pictures[] = { &SideFoam, &TrailPicture };
	for (const FBcsFoamPicture* Picture : Pictures)
	{
		const TCHAR* const Name = Picture == &SideFoam ? TEXT("Beside the hull") : TEXT("Trail");
		FTextureRenderTargetResource* Resource = Picture->Now && !Picture->bEmpty ? Picture->Now->GameThread_GetRenderTargetResource() : nullptr;
		TArray<FLinearColor> Pixels;
		if (!Resource || !Resource->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)))
		{
			UE_LOG(LogBcsLivingWorld, Display, TEXT("    %s: nothing on the water"), Name);
			continue;
		}
		// How much lies to the left and to the right of the ship, and how far to the side the trail lies every 100 m behind the stern
		const int32 Size = Picture->Now->SizeX;
		const double Cell = Picture->Side / Size;
		const double Area = FMath::Square(Cell / 100.0);
		double Left = 0.0;
		double Right = 0.0;
		constexpr int32 Parts = 10;
		double Sum[Parts] = {};
		double Aside[Parts] = {};
		double Covered[Parts] = {};
		for (int32 Index = 0; Index < Pixels.Num(); ++Index)
		{
			const double Foam = Pixels[Index].R;
			if (Foam < 0.02)
			{
				continue;
			}
			const FVector2D Off = Picture->Center + FVector2D((Index % Size + 0.5 - Size * 0.5) * Cell, (Index / Size + 0.5 - Size * 0.5) * Cell) - FVector2D(ShipLocation.X, ShipLocation.Y);
			const double Ahead = Off.X * Forward.X + Off.Y * Forward.Y;
			const double Beside = Off.Y * Forward.X - Off.X * Forward.Y;
			(Beside > 0.0 ? Right : Left) += Foam * Area;
			const int32 Part = static_cast<int32>(FMath::FloorToDouble((HullStern - Ahead) / 10000.0));
			if (Ahead < HullStern && Part < Parts)
			{
				Sum[Part] += Foam;
				Aside[Part] += Foam * Beside / 100.0;
				Covered[Part] += Foam > 0.3 ? Area / 100.0 : 0.0;
			}
		}
		UE_LOG(LogBcsLivingWorld, Display, TEXT("    %s: left %.0f m2, right %.0f m2"), Name, Left, Right);
		for (int32 Part = 0; Part < Parts; ++Part)
		{
			if (Sum[Part] > 0.0)
			{
				UE_LOG(LogBcsLivingWorld, Display, TEXT("      %4d to %4d m behind the stern: %5.1f m wide, middle %5.1f m to the right"), Part * 100, Part * 100 + 100, Covered[Part], Aside[Part] / Sum[Part]);
			}
		}
	}
#endif
}
