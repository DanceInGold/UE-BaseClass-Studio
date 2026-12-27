// Pictures without a player: moves a camera of its own around the ship, sets time and weather and saves every view as a file.
// So a change of the looks can be compared before and after, and flicker shows up as jumps between neighbouring pictures.
#include "BcsLivingWorldActor.h"

#include "BcsLivingAnimals.h"
#include "BcsLivingSea.h"
#include "BcsLivingWorldLog.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING
namespace BcsLivingShots
{
	struct FShot
	{
		const TCHAR* Name;
		EBcsLivingWeather Weather;
		double Hour;
		/** Distance to the ship in half lengths of the ship, and where the camera looks. */
		double Away;
		double Yaw;
		double Pitch;
	};
	const FShot Views[] = {
		{ TEXT("top_low_sun"), EBcsLivingWeather::Fair, 7.6, 2.2, 40.0, -62.0 },
		{ TEXT("top_noon"), EBcsLivingWeather::Fair, 12.5, 2.2, 40.0, -62.0 },
		{ TEXT("top_evening"), EBcsLivingWeather::Clear, 17.0, 2.2, 220.0, -62.0 },
		{ TEXT("side_morning"), EBcsLivingWeather::Fair, 8.5, 3.0, 100.0, -9.0 },
		{ TEXT("side_noon"), EBcsLivingWeather::Clear, 12.0, 3.0, 200.0, -9.0 },
		{ TEXT("side_sunset"), EBcsLivingWeather::Fair, 17.6, 3.0, 250.0, -6.0 },
		{ TEXT("side_against_sun"), EBcsLivingWeather::Clear, 16.0, 3.0, 230.0, -9.0 },
		{ TEXT("overcast"), EBcsLivingWeather::Overcast, 13.0, 3.0, 300.0, -9.0 },
		{ TEXT("storm"), EBcsLivingWeather::Storm, 13.0, 3.0, 20.0, -7.0 },
		{ TEXT("rain"), EBcsLivingWeather::Rain, 11.0, 2.0, 60.0, -10.0 },
		{ TEXT("fog"), EBcsLivingWeather::Fog, 9.0, 2.5, 140.0, -8.0 },
		{ TEXT("night"), EBcsLivingWeather::Clear, 0.5, 3.0, 180.0, -5.0 },
	};
	/** Pictures of one turn, 4 degrees each. The first turn is seen from the side, the second from a drone. */
	constexpr int32 TurnFrames = 90;

	/** Asked for on the command line, before there is a world. */
	FString Folder;
	bool bOnlyTurn = false;
	bool bQuit = false;

	TWeakObjectPtr<ACameraActor> Camera;
	int32 Step = -1;
	double Next = 0.0;
	bool bPlaced = false;

	void Save(const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder, Name + TEXT(".png")), false, false);
	}
}

void ABcsLivingWorldActor::UpdateShots()
{
	using namespace BcsLivingShots;
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Folder.IsEmpty() || !Player || !Ship.IsValid())
	{
		return;
	}
	if (Step >= 0 && !Camera.IsValid())
	{
		// The game was stopped in between
		Step = -1;
	}
	if (Step < 0)
	{
		// Land, water and shaders of the level need a moment at the start
		if (Now < 15.0)
		{
			return;
		}
		Camera = GetWorld()->SpawnActor<ACameraActor>();
		if (!Camera.IsValid())
		{
			Folder.Reset();
			return;
		}
		Camera->GetCameraComponent()->SetFieldOfView(75.f);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		Player->SetViewTargetWithBlend(Camera.Get());
		SkySystem->TimeSpeed = 0.0;
		// The day when night and day are equally long, so the hours mean the same everywhere
		SkySystem->SetUnixTime(GetUnixTime() + (79.0 - BcsLiving::Wrap(GetUnixTime() / 86400.0, 365.2425)) * 86400.0);
		WeatherSystem->WeatherBlendTime = 0.05f;
		AnimalSystem->bAnimalsVisit = false;
		Step = bOnlyTurn ? static_cast<int32>(UE_ARRAY_COUNT(Views)) : 0;
		Next = Now;
		bPlaced = false;
	}
	const int32 Count = static_cast<int32>(UE_ARRAY_COUNT(Views));
	const auto Place = [this](double Away, double Yaw, double Pitch)
	{
		const FRotator Look(Pitch, Yaw, 0.0);
		const FVector Target = FVector(ShipLocation.X, ShipLocation.Y, SeaLevel + ShipHalfLength * 0.12);
		Camera->SetActorLocationAndRotation(Target - Look.Vector() * ShipHalfLength * Away, Look);
	};
	if (Step < Count)
	{
		const FShot& Shot = Views[Step];
		if (!bPlaced)
		{
			bPlaced = true;
			SetHour(Shot.Hour);
			SetWeather(Shot.Weather);
			// Long enough for the eye of the camera, the light of the sky and the waves
			Next = Now + 6.0;
		}
		// The ship drifts, the camera stays with it. The sea does not wait for the slow wind
		Place(Shot.Away, Shot.Yaw, Shot.Pitch);
		Sea->SkipRise();
		if (Now >= Next)
		{
			Save(FString::Printf(TEXT("%02d_%s"), Step, Shot.Name));
			UE_LOG(LogBcsLivingWorld, Display, TEXT("Shot %s: hour %.1f, sun %.1f degrees, moon %.1f degrees, clouds %.2f, rain %.2f, waves %.1f m, %s, camera %s"), Shot.Name, GetHour(), GetSky().SunHeight, GetSky().MoonHeight, GetWeather().Clouds, GetWeather().Rain, Sea->GetWaveHeight(), ANSI_TO_TCHAR(BcsLiving::BiomeName(Biome)), *CameraLocation.ToString());
			++Step;
			bPlaced = false;
		}
		return;
	}
	// Two turns around the ship, every frame a picture, as fast as a player looks around
	const int32 Frame = Step - Count;
	if (!bPlaced)
	{
		bPlaced = true;
		SetHour(10.0);
		SetWeather(EBcsLivingWeather::Fair);
		Next = Now + 5.0;
	}
	const bool bHigh = Frame >= TurnFrames;
	Place(bHigh ? 5.0 : 3.0, Frame * 4.0, bHigh ? -58.0 : -14.0);
	if (Now < Next)
	{
		return;
	}
	if (Frame < TurnFrames * 2)
	{
		Save(FString::Printf(TEXT("%s_%03d"), bHigh ? TEXT("drone") : TEXT("turn"), Frame % TurnFrames));
		++Step;
		return;
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Shots are done: %s"), *Folder);
	Player->SetViewTargetWithBlend(Player->GetPawn());
	Camera->Destroy();
	Camera = nullptr;
	Folder.Reset();
	Step = -1;
	if (bQuit && GEngine)
	{
		GEngine->Exec(GetWorld(), TEXT("quit"));
	}
}

static FAutoConsoleCommand LivingWorldShotsCommand(TEXT("bcs.LivingWorld.Shots"), TEXT("Saves pictures of all kinds of light and weather and two turns around the ship: <folder> [turn] [quit]"),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		BcsLivingShots::Folder = Args.Num() > 0 ? Args[0] : FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BcsLivingWorld/Shots"));
		BcsLivingShots::bOnlyTurn = Args.Contains(TEXT("turn"));
		BcsLivingShots::bQuit = Args.Contains(TEXT("quit"));
	}));
#else
void ABcsLivingWorldActor::UpdateShots()
{
}
#endif
