// The wave at the bow as a system: how high the water climbs, where the bow hits it, the model of the sheet, spray, console and debug. The numbers come
// from LivingBow.h, the shape from bow.hlsl. Ship, hull and sea are only read, see BcsLivingShipWater.h and BcsLivingSea.h.
#include "BcsLivingBowWave.h"

#include "BcsBowSpray.h"
#include "BcsLivingSea.h"
#include "BcsLivingShipWater.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "LivingSettingTexts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/Class.h"
#include "UObject/UObjectGlobals.h"

namespace BcsLivingBow
{
	/** Name for SetBowPush. */
	const TCHAR* const Source = TEXT("BowWave");
	/** cm of one pattern of the foam, and after how many of them all layers of it start again. */
	constexpr double Pattern = 900.0;
	constexpr double Again = Pattern * 20.0;
	/** A wave lower than this is not drawn, cm. */
	constexpr double Lowest = 12.0;

	FLinearColor Color(double R, double G, double B, double A)
	{
		return FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), static_cast<float>(A));
	}
}

FTransform FBcsBowLook::GetTransform() const
{
	return FTransform(FRotator(0.0, FMath::RadiansToDegrees(Course), 0.0), FVector(Place.X + FMath::Cos(Course) * Root, Place.Y + FMath::Sin(Course) * Root, SeaLevel));
}

void FBcsBowLook::Draw(UMaterialInstanceDynamic& Material) const
{
	Material.SetVectorParameterValue(TEXT("BowSize"), Size);
	Material.SetVectorParameterValue(TEXT("BowTall"), Tall);
	Material.SetScalarParameterValue(TEXT("BowRoot"), static_cast<float>(Root));
	Material.SetVectorParameterValue(TEXT("HullSpan"), HullSpan);
	Material.SetVectorParameterValue(TEXT("HullLean"), HullLean);
	if (HullShape.IsValid())
	{
		Material.SetTextureParameterValue(TEXT("HullShape"), HullShape.Get());
	}
}

UBcsLivingBowWave::UBcsLivingBowWave()
{
	SprayEffect = ABcsBowSpray::StaticClass();
	ImpactEffectLight = ABcsBowSpray::StaticClass();
	ImpactEffectMedium = ABcsBowSpray::StaticClass();
	ImpactEffectHard = ABcsBowSpray::StaticClass();
}

void UBcsLivingBowWave::ApplySwitch()
{
	if (!IsSystemOn())
	{
		StopBowWave();
	}
}

void UBcsLivingBowWave::StopBowWave()
{
	Hide();
	SeenShip = nullptr;
}

void UBcsLivingBowWave::Hide()
{
	StopSpray();
	Look.bReady = false;
	Sides[0].Forget();
	Sides[1].Forget();
	if (Sheet)
	{
		Sheet->SetVisibility(false);
	}
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (Living && Living->GetShipWater())
	{
		Living->GetShipWater()->ClearBowPush(FName(BcsLivingBow::Source));
	}
}

void UBcsLivingBowWave::UpdateBowWave(float DeltaSeconds)
{
	using namespace BcsLiving;
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	UBcsLivingSea* Sea = Living ? Living->GetSea() : nullptr;
	UBcsLivingShipWater* ShipWater = Living ? Living->GetShipWater() : nullptr;
	if (!IsSystemOn() || !Sea || !ShipWater || DeltaSeconds <= 0.f)
	{
		return;
	}
	const FBcsShipView View = Living->GetShipView();
	const FBcsHullView Hull = ShipWater->GetHull();
	AActor* Ship = View.Ship.Get();
	if (!Ship || !Hull.bReady || !Sea->GetMaterial() || !Sea->IsSeaVisible())
	{
		if (Look.bReady)
		{
			Hide();
		}
		return;
	}
	const double Time = DeltaSeconds;
	const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
	const FVector2D Forward(FMath::Cos(Course), FMath::Sin(Course));
	// Another ship, or a jump over the map: nothing of the last frame counts
	const bool bSame = SeenShip == Ship && FVector::Dist2D(SeenPlace, View.Location) < 2000.0 + 5000.0 * Time;
	if (!bSame)
	{
		Sides[0].Forget();
		Sides[1].Forget();
		Turn = 0.0;
		Curve = 0.0;
		Tall[0] = Tall[1] = 0.0;
		Spread[0] = Spread[1] = 1.0;
	}
	else
	{
		Turn += (std::remainder(Course - SeenCourse, TwoPi) / Time - Turn) * (1.0 - FMath::Exp(-Time * 3.0));
	}
	SeenShip = View.Ship;
	SeenPlace = View.Location;
	SeenCourse = Course;

	// The bow: how sharp it is, and how deep the hull goes. Ships have about 0.4 of their width, the wave hardly depends on it
	const double Long = FMath::Max(Hull.Bow - Hull.Stern, 100.0);
	const double Behind = FMath::Clamp(Long * 0.1, 80.0, 1500.0);
	Draft = View.HalfWidth * 0.8;
	double Slopes = 0.0;
	int32 Found = 0;
	for (const double Share : { 0.7, 1.0, 1.3 })
	{
		const FVector2D Half = ShipWater->GetHullWidths(Hull.Bow - Behind * Share);
		if (Half.X + Half.Y > 0.0)
		{
			Slopes += (Half.X + Half.Y) * 0.5 / (Behind * Share);
			++Found;
		}
	}
	BowAngle = FMath::Clamp(Found > 0 ? FMath::Atan(Slopes / Found) : 0.2, 0.08, 0.6);

	const double Ahead = View.Velocity.X * Forward.X + View.Velocity.Y * Forward.Y;
	Speed = TestSpeed >= 0.0 ? TestSpeed * 100.0 : FMath::Max(Ahead, 0.0);
	const double Pace = BowPace(Speed);
	Shape = BowWave(Pace, Draft, BowAngle);
	// Where the bow also moves sideways, one side meets the water steeper
	const double Sideways = TestSpeed >= 0.0 ? 0.0 : -View.Velocity.X * Forward.Y + View.Velocity.Y * Forward.X;
	const double Drift = FMath::Clamp(FMath::Atan2(Sideways, FMath::Max(Speed, 200.0)), -0.35, 0.35);

	const FTransform Space(Ship->GetActorQuat(), Ship->GetActorLocation());
	const FVector2D Half = ShipWater->GetHullWidths(Hull.Bow - Behind);
	const FBowLimits Limits{ ImpactThreshold * 100.0, ImpactCooldown };
	double Hits[2] = { 0.0, 0.0 };
	double Heights[2] = { 0.0, 0.0 };
	double Closing = 0.0;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const double Wide = Index == 0 ? FMath::Max(Half.X, 0.0) : -FMath::Max(Half.Y, 0.0);
		const FVector Point = Space.TransformPosition(FVector(Hull.Bow - Behind, Wide, Hull.Water));
		Hits[Index] = Sides[Index].Step(Point.Z - Sea->GetSeaHeight(Point), Speed, Time, Limits) * FMath::Min(ImpactStrength, 1.0);
		if (Hits[Index] > 0.0)
		{
			Closing = FMath::Max(Closing, Sides[Index].Closing);
		}
		Heights[Index] = BowWave(Pace, Draft, BowAngle + (Index == 0 ? Drift : -Drift)).Height * BowDip(Sides[Index].Gap, Draft);
	}

	// How hard the ship turns. A curve comes and goes slowly
	Curve += ((TestTurn != 0.0 ? TestTurn : BowTurn(Speed, Turn)) - Curve) * (1.0 - FMath::Exp(-Time));
	// Higher than most of the way to the deck water does not climb, from there it only goes outward
	const double Deck = ShipWater->GetHullTop(Hull.Bow - Behind);
	const double Most = FMath::Max(Deck > 0.0 ? 0.62 * Deck : 0.6 * Draft, 60.0);

	const FVector Up = Ship->GetActorUpVector();
	Look.Place = View.Location;
	Look.Course = Course;
	Look.Root = Hull.Bow;
	Look.SeaLevel = Living->GetSeaLevel();
	Look.HullSpan = Hull.Span;
	Look.HullShape = Hull.Shape;
	Look.HullLean = BcsLivingBow::Color(View.Location.Z - Look.SeaLevel, -Up.X * Forward.X - Up.Y * Forward.Y, Up.X * Forward.Y - Up.Y * Forward.X, 1.0);
	const FWeather& Weather = Living->GetWeather();
	const FVector2D Wind = FVector2D(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection)) * (Weather.Wind * 100.0) - (TestSpeed >= 0.0 ? Forward * Speed : FVector2D(View.Velocity.X, View.Velocity.Y));
	Look.Air = FVector2D(Wind.X * Forward.X + Wind.Y * Forward.Y, -Wind.X * Forward.Y + Wind.Y * Forward.X);
	double Kick = 0.0;
	const double Settle = 1.0 - FMath::Exp(-Time / 0.1);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const double Own = Sides[Index].Kick * ImpactStrength;
		Kick = FMath::Max(Kick, Own);
		const FBowCurve Bend = BowCurve(Curve, Index == 0);
		const double Wanted = BowLimit((Heights[Index] * Bend.Height * (1.0 + 0.6 * Own) + 0.5 * FMath::Min(Draft, 450.0) * Own) * BowHeight, Most);
		Tall[Index] += (Wanted - Tall[Index]) * Settle;
		Spread[Index] += (Bend.Spread + 0.9 * FMath::Min(Own, 1.5) - Spread[Index]) * Settle;
	}
	const double Highest = FMath::Max(Tall[0], Tall[1]);
	const double Way = FMath::Min(FMath::Max(Shape.Way, 0.8 * Highest), Long * 0.35);
	const double Length = FMath::Clamp(Shape.Length * (1.0 + 0.6 * FMath::Abs(Curve)), Way * 3.0, FMath::Max(Long * 0.9, Way * 3.0));
	Look.Size = BcsLivingBow::Color(Highest, Way, Length, Mix(0.4, 0.85, Smooth(300.0, 1200.0, Speed)));
	Look.Tall = BcsLivingBow::Color(Tall[0], Tall[1], Spread[0], Spread[1]);
	// Spray starts at the sheet, so it has to know the water there as well
	const auto WaterAt = [&](double X, double Side)
	{
		return Sea->GetSeaHeight(FVector(View.Location.X + Forward.X * X - Forward.Y * Side, View.Location.Y + Forward.Y * X + Forward.X * Side, 0.0)) - View.Location.Z;
	};
	const FVector2D AtCrest = ShipWater->GetHullWidths(Hull.Bow - Way);
	Look.Water = FVector(WaterAt(Hull.Bow, 0.0), WaterAt(Hull.Bow - Way, AtCrest.X), WaterAt(Hull.Bow - Way, -AtCrest.Y));
	const double Calm = FMath::Max(Shape.Height * BowHeight, 1.0);
	Look.SprayRight = Smooth(0.15, 0.9, Tall[0] / Calm);
	Look.SprayLeft = Smooth(0.15, 0.9, Tall[1] / Calm);
	const double Count[] = { 0.4, 0.7, 1.0, 1.0 };
	Look.Spray = SprayAmount > 0.0 ? FMath::Min(SprayAmount, 1.0) * Smooth(400.0, 1400.0, Speed) * Mix(0.6, 1.0, Smooth(4.0, 16.0, Weather.Wind)) * Count[FMath::Clamp(Living->GetLivingQuality(), 0, 3)] : 0.0;
	Look.SprayHeight = (40.0 + 0.45 * Highest) * FMath::Max(SprayAmount, 1.0);

	Look.bReady = true;
	if (Hits[0] > 0.0 || Hits[1] > 0.0)
	{
		HitWater(Hits[0], Hits[1], Closing);
	}
	Sailed = Wrap(Sailed + Speed * Time, BcsLivingBow::Again);
	DrawSheet(Highest > BcsLivingBow::Lowest);
	if (SheetMaterial && Highest > BcsLivingBow::Lowest)
	{
		SheetMaterial->SetVectorParameterValue(TEXT("BowFlow"), BcsLivingBow::Color(Sailed, 1.0 / BcsLivingBow::Pattern, BowFoam * FMath::Max(Smooth(150.0, 900.0, Speed), FMath::Min(Kick, 1.0)), FMath::Min(Kick, 1.0)));
	}
	UpdateSpray();

	// The sea itself also rises and foams where the bow has hit it
	FBcsBowPush Push;
	Push.RiseRight = 100.0 * Sides[0].Kick * ImpactStrength;
	Push.RiseLeft = 100.0 * Sides[1].Kick * ImpactStrength;
	const double Steady = 0.4 * Smooth(400.0, 1400.0, Speed);
	Push.FoamRight = BowFoam * FMath::Max3(Steady, Sides[0].Kick, 0.9 * BowCurve(Curve, true).Foam);
	Push.FoamLeft = BowFoam * FMath::Max3(Steady, Sides[1].Kick, 0.9 * BowCurve(Curve, false).Foam);
	ShipWater->SetBowPush(FName(BcsLivingBow::Source), Push);
}

void UBcsLivingBowWave::DrawSheet(bool bShow)
{
	ABcsLivingWorldActor* Living = GetLivingWorld();
	if (bShow && !Sheet && !bNoModel)
	{
		SheetMaterial = Living->MakeMaterial(TEXT("M_LW_BowWave"));
		Sheet = Living->AddMesh(TEXT("SM_LW_BowWave"), SheetMaterial);
		// Without the model spray and impacts still work. The missing one is already in the log
		bNoModel = !Sheet;
		if (Sheet)
		{
			// The wave of a fast ship is longer than the model
			Sheet->SetBoundsScale(4.f);
		}
	}
	if (!Sheet)
	{
		return;
	}
	Sheet->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	Sheet->SetWorldTransform(Look.GetTransform());
	Look.Draw(*SheetMaterial);
	SheetMaterial->SetVectorParameterValue(TEXT("BowCourse"), BcsLivingBow::Color(FMath::Cos(Look.Course), FMath::Sin(Look.Course), 0.0, 0.0));
	// The water below the sheet has to be the one of the sea, so take over what the sea is drawn with
	UMaterialInstanceDynamic& Water = *Living->GetSea()->GetMaterial();
	for (int32 Index = 0; Index < BcsLiving::WaveSlots; ++Index)
	{
		const FName Wave(TEXT("Wave"), Index + 1);
		SheetMaterial->SetVectorParameterValue(Wave, Water.K2_GetVectorParameterValue(Wave));
	}
	for (const TCHAR* Name : { TEXT("Hull"), TEXT("SeaState"), TEXT("WakePlace"), TEXT("WakeRise") })
	{
		SheetMaterial->SetVectorParameterValue(FName(Name), Water.K2_GetVectorParameterValue(FName(Name)));
	}
	if (UTexture* Map = Water.K2_GetTextureParameterValue(TEXT("WakeMap")))
	{
		SheetMaterial->SetTextureParameterValue(TEXT("WakeMap"), Map);
	}
	const FLinearColor Scatter = Water.K2_GetVectorParameterValue(TEXT("Scattering"));
	const FLinearColor Absorb = Water.K2_GetVectorParameterValue(TEXT("Absorption"));
	const auto Share = [](float Back, float Lost) { return Back / FMath::Max(Back + Lost, 0.0001f); };
	SheetMaterial->SetVectorParameterValue(TEXT("DeepColor"), FLinearColor(Share(Scatter.R, Absorb.R), Share(Scatter.G, Absorb.G), Share(Scatter.B, Absorb.B), 0.f));
}

namespace BcsLivingBow
{
	/** Ends an effect like the ones of the generated classes: nothing new, sounds and particles fade out, the event OnEffectStop runs, then it is removed. */
	void StopEffect(AActor* Effect, double LingerTime)
	{
		if (!IsValid(Effect) || Effect->IsActorBeingDestroyed())
		{
			return;
		}
		if (LingerTime <= 0.0)
		{
			Effect->Destroy();
			return;
		}
		if (ABcsBowSpray* Own = Cast<ABcsBowSpray>(Effect))
		{
			Own->FadeOut();
		}
		const UClass* ParticleClass = FindObject<UClass>(nullptr, TEXT("/Script/Engine.FXSystemComponent"));
		TInlineComponentArray<UActorComponent*> Components(Effect);
		for (UActorComponent* Component : Components)
		{
			if (UAudioComponent* Audio = Cast<UAudioComponent>(Component))
			{
				Audio->FadeOut(static_cast<float>(LingerTime), 0.f);
			}
			else if (Component && ParticleClass && Component->IsA(ParticleClass))
			{
				Component->Deactivate();
			}
		}
		Effect->SetLifeSpan(static_cast<float>(LingerTime));
		UFunction* StopEvent = Effect->FindFunction(TEXT("OnEffectStop"));
		if (StopEvent && StopEvent->ParmsSize == 0)
		{
			Effect->ProcessEvent(StopEvent, nullptr);
		}
	}
}

AActor* UBcsLivingBowWave::SpawnEffect(TSubclassOf<AActor> Kind, const FTransform& At, double LifeSpan, double LingerTime)
{
	UWorld* World = GetWorld();
	if (!Kind || !World)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = GetOwner();
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Effect = World->SpawnActor<AActor>(Kind, At, Parameters);
	if (Effect && LifeSpan > 0.0)
	{
		// Both belong to the effect and the world, so they go on when the bow wave is switched off
		Effect->SetLifeSpan(static_cast<float>(LifeSpan + FMath::Max(LingerTime, 0.0)));
		if (LingerTime > 0.0)
		{
			FTimerHandle StopTimer;
			World->GetTimerManager().SetTimer(StopTimer, FTimerDelegate::CreateWeakLambda(Effect, [Effect, LingerTime]() { BcsLivingBow::StopEffect(Effect, LingerTime); }), static_cast<float>(LifeSpan), false);
		}
	}
	return Effect;
}

void UBcsLivingBowWave::UpdateSpray()
{
	if (Spray.IsValid())
	{
		if (Look.Spray < 0.01)
		{
			StopSpray();
		}
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Look.Spray < 0.03 || !SprayEffect || Now < NextSpray)
	{
		return;
	}
	NextSpray = Now + 1.0;
	FTransform At = Look.GetTransform();
	At.SetLocation(FVector(At.GetLocation().X, At.GetLocation().Y, Look.Place.Z + Look.Water.X));
	AActor* Effect = SpawnEffect(SprayEffect, At, SprayLifeSpan, SprayLingerTime);
	Spray = Effect;
	if (ABcsBowSpray* Own = Cast<ABcsBowSpray>(Effect))
	{
		Own->StartSailing(this);
	}
	else if (Effect && SeenShip.IsValid())
	{
		Effect->AttachToActor(SeenShip.Get(), FAttachmentTransformRules::KeepWorldTransform);
	}
}

void UBcsLivingBowWave::StopSpray()
{
	BcsLivingBow::StopEffect(Spray.Get(), SprayLingerTime);
	Spray = nullptr;
}

void UBcsLivingBowWave::HitWater(double Right, double Left, double Closing)
{
	Sides[0].Hit(Right);
	Sides[1].Hit(Left);
	const double Hard = FMath::Max(Right, Left);
	FTransform At = Look.GetTransform();
	At.SetLocation(FVector(At.GetLocation().X, At.GetLocation().Y, Look.Place.Z + Look.Water.X));
	LastImpact.Right = Right;
	LastImpact.Left = Left;
	LastImpact.Location = At.GetLocation();
	LastImpact.Speed = Closing / 100.0;
	++ImpactCount;
	const TSubclassOf<AActor> Kind = Hard < 0.34 ? ImpactEffectLight : Hard < 0.67 ? ImpactEffectMedium : ImpactEffectHard;
	if (ABcsBowSpray* Own = Cast<ABcsBowSpray>(SprayAmount > 0.0 ? SpawnEffect(Kind, At, ImpactLifeSpan, ImpactLingerTime) : nullptr))
	{
		Own->StartImpact(this, Right, Left);
	}
	OnBowImpact.Broadcast(LastImpact);
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Verbose, TEXT("Bow hits the water: left %.2f, right %.2f at %.1f m/s"), Left, Right, Closing / 100.0);
#endif
}

void UBcsLivingBowWave::TriggerImpact(double Left, double Right)
{
	if (Look.bReady && (Left > 0.0 || Right > 0.0))
	{
		HitWater(BcsLiving::Limit(Right), BcsLiving::Limit(Left), 0.0);
	}
}

double UBcsLivingBowWave::GetBowWaveHeight() const
{
	return Look.bReady ? Look.Size.R / 100.0 : 0.0;
}

TConstArrayView<FBcsLivingSetting> UBcsLivingBowWave::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::BowWave);
}

FString UBcsLivingBowWave::GetSystemLabel() const
{
	return TEXT("Bugwelle");
}

double UBcsLivingBowWave::GetNumber(const FString& Name) const
{
	if (Name == TEXT("Speed"))
	{
		return Speed / 100.0;
	}
	if (Name == TEXT("Waves"))
	{
		const ABcsLivingWorldActor* Living = GetLivingWorld();
		return Living && Living->GetSea() ? Living->GetSea()->GetWaveHeight() : 0.0;
	}
	return Super::GetNumber(Name);
}

TArray<FString> UBcsLivingBowWave::GetSystemLines() const
{
	TArray<FString> Lines;
	if (!Look.bReady)
	{
		Lines.Add(TEXT("Wartet auf Schiff, gemessenen Rumpf und Meer"));
		return Lines;
	}
	Lines.Add(FString::Printf(TEXT("%.0f kn%s, Bug %.0f\u00B0 je Seite, Tiefgang etwa %.1f m"), Speed / 100.0 * 1.944, TestSpeed >= 0.0 ? TEXT(" (Test)") : TEXT(""), FMath::RadiansToDegrees(BowAngle), Draft / 100.0));
	Lines.Add(FString::Printf(TEXT("Kamm links %.1f m, rechts %.1f m, %.0f m hinter dem Steven, Gischt %.0f %%"), Look.Tall.G / 100.0, Look.Tall.R / 100.0, Look.Size.G / 100.0, Look.Spray * 100.0));
	Lines.Add(FString::Printf(TEXT("Kurve %.0f %%%s, nach au\u00DFen links %.1f-fach, rechts %.1f-fach"), Curve * 100.0, TestTurn != 0.0 ? TEXT(" (Test)") : TEXT(""), Spread[1], Spread[0]));
	Lines.Add(FString::Printf(TEXT("Bug \u00FCber Wasser links %.1f m, rechts %.1f m, trifft mit %.1f und %.1f m/s"), Sides[1].Gap / 100.0, Sides[0].Gap / 100.0, Sides[1].Closing / 100.0, Sides[0].Closing / 100.0));
	Lines.Add(FString::Printf(TEXT("%d Einschl\u00E4ge, zuletzt links %.2f, rechts %.2f"), ImpactCount, LastImpact.Left, LastImpact.Right));
	return Lines;
}

void UBcsLivingBowWave::LogBowWave() const
{
#if !UE_BUILD_SHIPPING
	LogSystem();
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  Sheet %s, wave %.1f m high at %.1f m behind the stem, %.0f m long, wind over the deck %.1f m/s"), !Sheet ? TEXT("not made") : Sheet->IsVisible() ? TEXT("drawn") : TEXT("hidden"), Shape.Height / 100.0, Shape.Way / 100.0, Shape.Length / 100.0, Look.Air.Size() / 100.0);
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  Effects: sailing %s (%s), light %s, medium %s, hard %s"), *GetNameSafe(SprayEffect.Get()), *GetNameSafe(Spray.Get()), *GetNameSafe(ImpactEffectLight.Get()), *GetNameSafe(ImpactEffectMedium.Get()), *GetNameSafe(ImpactEffectHard.Get()));
	if (const ABcsBowSpray* Own = Cast<ABcsBowSpray>(Spray.Get()))
	{
		Own->LogBowSpray();
	}
#endif
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarBowWaveDebug(
	TEXT("bcs.BowWave.Debug"),
	0,
	TEXT("1 = show speed, height of the wave and impacts on the screen, and the crest and both sides of the bow in the picture."));

/** Runs an action on the bow wave of the living world whose name contains the last argument. The numbers come first, whatever is left is the filter. */
static void ForBowWave(const TArray<FString>& Args, UWorld* World, TFunctionRef<void(UBcsLivingBowWave&, const TArray<double>&)> Action)
{
	TArray<double> Values;
	while (Args.IsValidIndex(Values.Num()) && Args[Values.Num()].IsNumeric())
	{
		Values.Add(FCString::Atod(*Args[Values.Num()]));
	}
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(Values.Num()) && !Actor->GetName().Contains(Args[Values.Num()])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetBowWave(), Values);
}

/** Sets values in this order, as many as there are numbers. */
static void SetBowNumbers(UBcsLivingBowWave& BowWave, const TArray<double>& Values, std::initializer_list<const TCHAR*> Names)
{
	int32 Index = 0;
	for (const TCHAR* Name : Names)
	{
		if (Values.IsValidIndex(Index))
		{
			BowWave.SetNumber(Name, Values[Index]);
		}
		++Index;
	}
	BowWave.LogBowWave();
}

static FAutoConsoleCommandWithWorldAndArgs BowWaveEnableCommand(TEXT("bcs.BowWave.Enable"), TEXT("Switches only the bow wave with its spray: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values)
		{
			BowWave.SetSystemOn(Values.Num() > 0 ? Values[0] > 0.5 : !BowWave.bSystemOn);
			BowWave.LogBowWave();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveHeightCommand(TEXT("bcs.BowWave.Height"), TEXT("Height of the wave: <0-2>, 1 is as in reality [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values) { SetBowNumbers(BowWave, Values, { TEXT("BowHeight") }); });
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveFoamCommand(TEXT("bcs.BowWave.Foam"), TEXT("Foam on the wave: <0-1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values) { SetBowNumbers(BowWave, Values, { TEXT("BowFoam") }); });
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveSprayCommand(TEXT("bcs.BowWave.Spray"), TEXT("Spray: <0-2>, optional seconds it runs (0 as long as the ship sails) and seconds it lingers [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values) { SetBowNumbers(BowWave, Values, { TEXT("SprayAmount"), TEXT("SprayLifeSpan"), TEXT("SprayLingerTime") }); });
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveImpactCommand(TEXT("bcs.BowWave.Impact"), TEXT("Lets the bow hit the water now: <0-1> left and <0-1> right, one number is for both sides [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values)
		{
			const double Left = Values.Num() > 0 ? Values[0] : 0.8;
			BowWave.TriggerImpact(Left, Values.Num() > 1 ? Values[1] : Left);
			BowWave.LogBowWave();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveLimitsCommand(TEXT("bcs.BowWave.Limits"), TEXT("When an impact counts: strength <0-2>, speed in m/s from which on it does, seconds of rest for each side [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values) { SetBowNumbers(BowWave, Values, { TEXT("ImpactStrength"), TEXT("ImpactThreshold"), TEXT("ImpactCooldown") }); });
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveSpeedCommand(TEXT("bcs.BowWave.Speed"), TEXT("Draws the wave as if the ship made <knots>, also while it lies still. Without a number it ends [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values)
		{
			BowWave.TestSpeed = Values.Num() > 0 && Values[0] >= 0.0 ? FMath::Min(Values[0], 60.0) * 0.5144 : -1.0;
			BowWave.LogBowWave();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveTurnCommand(TEXT("bcs.BowWave.Turn"), TEXT("Draws the wave as in a curve: <-1..1>, 1 is hard to the right, 0 or no number ends it. The ship does not lean by itself [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>& Values)
		{
			BowWave.TestTurn = Values.Num() > 0 ? FMath::Clamp(Values[0], -1.0, 1.0) : 0.0;
			BowWave.LogBowWave();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs BowWaveListCommand(TEXT("bcs.BowWave.List"), TEXT("Writes the state of the bow wave, its values, effects and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForBowWave(Args, World, [](UBcsLivingBowWave& BowWave, const TArray<double>&) { BowWave.LogBowWave(); });
	}));
#endif

void UBcsLivingBowWave::DrawBowWaveDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarBowWaveDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7600;
	for (const FString& Line : GetSystemLines())
	{
		GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(170, 230, 255), Line);
	}
	for (const FString& Hint : GetHints())
	{
		GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(255, 190, 90), Hint);
	}
	if (!Look.bReady)
	{
		return;
	}
	const FTransform Space = Look.GetTransform();
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const double Side = Index == 0 ? 1.0 : -1.0;
		const double Crest = Index == 0 ? Look.Tall.R : Look.Tall.G;
		// A pole as high as the crest, red after an impact
		FVector Foot = Space.TransformPosition(FVector(-static_cast<double>(Look.Size.G), Side * (static_cast<double>(Look.Size.G) * FMath::Tan(BowAngle) + 50.0), 0.0));
		Foot.Z = Living->GetSeaHeight(Foot);
		const FColor Shade = Sides[Index].Kick > 0.05 ? FColor(255, 80, 60) : FColor(170, 230, 255);
		DrawDebugLine(GetWorld(), Foot, Foot + FVector(0.0, 0.0, Crest), Shade, false, 0.f, 0, 8.f);
		DrawDebugLine(GetWorld(), Space.TransformPosition(FVector::ZeroVector), Foot + FVector(0.0, 0.0, Crest), Shade, false, 0.f, 0, 4.f);
	}
#endif
}
