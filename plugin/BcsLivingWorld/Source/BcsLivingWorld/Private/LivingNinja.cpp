// FluidNinja LIVE, if the project has it: a water simulation around the ship. Its rain belongs to the weather, see LivingNinjaRain.cpp.
// It is a product of its own and not part of this plugin, so it is only found by path and its variables are only written by name.
#include "BcsLivingShipWater.h"

#include "BcsLivingSea.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/MeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraDataInterfaceRigidMeshCollisionQuery.h"
#include "NiagaraSystem.h"
#include "TextureResource.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

namespace BcsLivingNinja
{
	/** "Folder/Name" becomes "/Game/FluidNinjaLive/Folder/Name.Name". */
	FString FullPath(const FString& Path)
	{
		int32 Slash = INDEX_NONE;
		Path.FindLastChar(TEXT('/'), Slash);
		return TEXT("/Game/FluidNinjaLive/") + Path + TEXT(".") + Path.RightChop(Slash + 1);
	}

	/** Writes a variable of a Blueprint by its name. As text, that works for every type. */
	bool Write(UObject& Object, const TCHAR* Name, const FString& Value)
	{
		const FProperty* Property = FindFProperty<FProperty>(Object.GetClass(), Name);
		if (!Property || !Property->ImportText_Direct(*Value, Property->ContainerPtrToValuePtr<void>(&Object), &Object, PPF_None))
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("FluidNinja LIVE: %s can not be set to %s in this version."), Name, *Value);
			return false;
		}
		return true;
	}

	bool WriteObject(UObject& Object, const TCHAR* Name, UObject* Value)
	{
		const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Object.GetClass(), Name);
		if (!Property)
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("FluidNinja LIVE has no %s in this version."), Name);
			return false;
		}
		Property->SetObjectPropertyValue_InContainer(&Object, Value);
		return true;
	}

	/** Far from the middle of the map FluidNinja makes Niagara warn in every frame that a place does not fit into an FVector3f. It is right by centimeters, so only errors get through. */
	void QuietLog(UWorld& World, bool bQuiet)
	{
#if !UE_BUILD_SHIPPING
		if (GEngine)
		{
			GEngine->Exec(&World, bQuiet ? TEXT("Log LogNiagara Error") : TEXT("Log LogNiagara Log"));
		}
#endif
	}

	struct FSetting
	{
		const TCHAR* Name;
		const TCHAR* Value;
	};
	/** Calm open water that keeps what the ship does to it for a while. Everything not listed stays as FluidNinja has it. */
	const FSetting Water[] = {
		{ TEXT("SimSpeed"), TEXT("0.35") },
		{ TEXT("DensityAccumulation"), TEXT("0.996") },
		{ TEXT("VelocityFeedback"), TEXT("0.995") },
		// FluidNinja holds the flow below 4, along X and along Y on its own. A hull that pushes harder makes it run at 45 degrees to the map wherever the ship goes
		{ TEXT("VeloFromBrushMotion"), TEXT("-0.01") },
		{ TEXT("VeloFromBitmaps"), TEXT("0.0") },
		{ TEXT("VeloDirNoise"), TEXT("0.0") },
		{ TEXT("PressureEdgeMasking"), TEXT("True") },
		{ TEXT("PressureEdgeMaskWidth"), TEXT("0.25") },
		{ TEXT("EdgeMaskPow"), TEXT("1.0") },
		{ TEXT("EnableMeshDistanceFieldReader"), TEXT("True") },
		{ TEXT("RecollectMeshSDFSoucesDuringGameTime"), TEXT("True") },
		{ TEXT("OverlapBasedInteraction"), TEXT("False") },
		{ TEXT("UserInputBasedInteraction"), TEXT("0") },
		{ TEXT("MovementLockedOnAxis"), TEXT("2") },
		{ TEXT("PauseSimWhenNotVisible"), TEXT("False") },
		{ TEXT("ForceHideVisualizationMesh"), TEXT("True") },
		// Would limit the whole game to 60 pictures a second, and to 30 afterwards
		{ TEXT("ExecuteCommandsAtStart"), TEXT("()") },
		{ TEXT("ExecuteCommandsAtEnd"), TEXT("()") },
	};
	/** Ships carry this tag so that the simulation knows their shape. */
	const FName HullTag(TEXT("SDFSource"));

	/** The simulation takes every mesh of a ship, also hidden ones, and one large hidden mesh would make a rectangle of foam. So only what one sees gets the tag. */
	void TagHull(AActor& Body, bool bTag)
	{
		TArray<UMeshComponent*> Meshes;
		Body.GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* Mesh : Meshes)
		{
			Mesh->ComponentTags.Remove(HullTag);
			if (bTag && Mesh->IsVisible())
			{
				Mesh->ComponentTags.Add(HullTag);
			}
		}
	}
}

void UBcsLivingShipWater::LoadNinja()
{
	if (!bUseFluidNinja || bNoNinja || NinjaKind)
	{
		return;
	}
	NinjaKind = LoadObject<UClass>(nullptr, *(BcsLivingNinja::FullPath(TEXT("NinjaLiveComponent")) + TEXT("_C")), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!NinjaKind || !NinjaKind->IsChildOf(UNiagaraComponent::StaticClass()))
	{
		NinjaKind = nullptr;
		bNoNinja = true;
		UE_LOG(LogBcsLivingWorld, Display, TEXT("FluidNinja LIVE is not in this project, the sea does without its simulation."));
		return;
	}
	NinjaLace = LoadObject<UTexture2D>(nullptr, *BcsLivingNinja::FullPath(TEXT("Textures/T_foam5")), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (NinjaLace)
	{
		LaceContrast = 0.7;
	}
#if WITH_EDITORONLY_DATA
	// The editor would compile them when they start, in the middle of the game
	UNiagaraSystem* System = GetDefault<UNiagaraComponent>(NinjaKind)->GetAsset();
	if (System && System->RequestCompile(false))
	{
		System->WaitForCompilationComplete(true, false);
	}
#endif
}

void UBcsLivingShipWater::StartNinja()
{
	if (!bUseFluidNinja || bNoNinja || NinjaSim || !Sea->GetMaterial() || !Ship.IsValid())
	{
		return;
	}
	LoadNinja();
	if (!NinjaKind)
	{
		return;
	}
	const int32 Resolutions[] = { 512, 768, 1024, 2048 };
	const int32 Resolution = SimulationResolution > 0.5 ? FMath::Max(FMath::RoundToInt32(SimulationResolution), 64) : Resolutions[FMath::Clamp(LivingQuality, 0, 3)];
	NinjaSize = SimulationSize > 0.0 ? SimulationSize : FMath::Clamp(ShipHalfLength * 0.07, 60.0, 400.0);
	const auto Target = [this](const TCHAR* Name, ETextureRenderTargetFormat Format, int32 Size)
	{
		// The name must not look like one of the engine, or FluidNinja takes a target of its own
		UTextureRenderTarget2D* Made = NewObject<UTextureRenderTarget2D>(this, MakeUniqueObjectName(this, UTextureRenderTarget2D::StaticClass(), Name), RF_Transient);
		Made->RenderTargetFormat = Format;
		Made->ClearColor = FLinearColor::Black;
		Made->bCanCreateUAV = true;
		Made->AddressX = TA_Clamp;
		Made->AddressY = TA_Clamp;
		Made->InitAutoFormat(Size, Size);
		Made->UpdateResourceImmediate(true);
		return Made;
	};
	NinjaFlow = Target(TEXT("BcsSeaFlow"), RTF_RGBA16f, Resolution);
	NinjaPress = Target(TEXT("BcsSeaPress"), RTF_RG16f, Resolution);

	// The simulation reads the hull itself, no brush has to be set up
	Ship->Tags.AddUnique(BcsLivingNinja::HullTag);
	BcsLivingNinja::TagHull(*Ship, true);
	NinjaShip = Ship;

	UNiagaraComponent* Made = NewObject<UNiagaraComponent>(GetOwner(), NinjaKind, NAME_None, RF_Transient);
	using namespace BcsLivingNinja;
	for (const FSetting& Setting : Water)
	{
		Write(*Made, Setting.Name, Setting.Value);
	}
	Write(*Made, TEXT("ResolutionX"), FString::FromInt(Resolution));
	Write(*Made, TEXT("ResolutionY"), FString::FromInt(Resolution));
	Write(*Made, TEXT("ExtentsXYZ"), FString::Printf(TEXT("(X=%.1f,Y=%.1f,Z=50.0)"), NinjaSize, NinjaSize));
	if (!WriteObject(*Made, TEXT("RT_VelocityDensity"), NinjaFlow) || !WriteObject(*Made, TEXT("RT_PressureDivergence"), NinjaPress))
	{
		bNoNinja = true;
		return;
	}
	Made->SetMobility(EComponentMobility::Movable);
	Made->SetupAttachment(GetOwner()->GetRootComponent());
	Made->SetWorldLocation(FVector(ShipLocation.X, ShipLocation.Y, SeaLevel));
	Made->RegisterComponent();
	for (UNiagaraDataInterface* Interface : Made->GetOverrideParameters().GetDataInterfaces())
	{
		if (UNiagaraDataInterfaceRigidMeshCollisionQuery* Query = Cast<UNiagaraDataInterfaceRigidMeshCollisionQuery>(Interface))
		{
			Query->ComponentTags = { HullTag };
		}
	}
	NinjaSim = Made;
	BcsLivingNinja::QuietLog(*GetWorld(), true);
	NinjaPush = -0.01;
	NinjaStart = GetWorld()->GetTimeSeconds();
	NinjaCenter = FVector(ShipLocation.X, ShipLocation.Y, SeaLevel);
	Sea->GetMaterial()->SetTextureParameterValue(TEXT("SimFlow"), NinjaFlow);
	Sea->GetMaterial()->SetTextureParameterValue(TEXT("SimPress"), NinjaPress);
	UE_LOG(LogBcsLivingWorld, Display, TEXT("FluidNinja LIVE simulates %.0f m of water around the ship with %d cells."), NinjaSize, Resolution);
}

void UBcsLivingShipWater::StopNinja()
{
	if (NinjaSim)
	{
		NinjaSim->DestroyComponent();
		BcsLivingNinja::QuietLog(*GetWorld(), false);
		NinjaSim = nullptr;
		NinjaStart = GetWorld()->GetTimeSeconds();
		if (NinjaShip.IsValid())
		{
			NinjaShip->Tags.Remove(BcsLivingNinja::HullTag);
			BcsLivingNinja::TagHull(*NinjaShip, false);
		}
	}
	if (Sea->GetMaterial())
	{
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("SimPlace"), FLinearColor(0.f, 0.f, 0.f, 0.f));
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("SimHeight"), FLinearColor(0.f, 30.f, 0.f, 0.f));
	}
	NinjaFlow = nullptr;
	NinjaPress = nullptr;
}

void UBcsLivingShipWater::UpdateNinja()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bWanted = bUseFluidNinja && !bNoNinja && IsSystemOn() && Sea->IsSeaVisible() && SimulationStrength > 0.0 && LivingQuality > 0;
	if (!bWanted)
	{
		if (NinjaSim)
		{
			StopNinja();
		}
		return;
	}
	if (!NinjaSim)
	{
		// A ship that still falls into the water at the start of the level would send a ring around itself
		if (ShipVelocity.Z < -130.0 && Now < 40.0)
		{
			NinjaStart = Now;
		}
		if (Now > NinjaStart + 4.0)
		{
			StartNinja();
		}
		return;
	}
	if (Ship.IsValid() && Ship.Get() != NinjaShip.Get())
	{
		// Another ship, another size
		StopNinja();
		return;
	}
	const FVector Wanted(ShipLocation.X, ShipLocation.Y, SeaLevel);
	if (FVector::DistSquared2D(Wanted, NinjaSim->GetComponentLocation()) > FMath::Square(NinjaSize * 40.0))
	{
		// The ship jumped to another place, the water there is still untouched
		StopNinja();
		return;
	}
	NinjaSim->SetWorldLocation(Wanted);
	// FluidNinja moves in whole cells so that the waves stay where they are. The pictures belong to that place, not to the ship
	if (const FStructProperty* Property = FindFProperty<FStructProperty>(NinjaSim->GetClass(), TEXT("SimPositionDouble")))
	{
		const FVector4& Exact = *Property->ContainerPtrToValuePtr<FVector4>(NinjaSim.Get());
		if (FMath::Square(Exact.X - Wanted.X) + FMath::Square(Exact.Y - Wanted.Y) < FMath::Square(NinjaSize * 50.0))
		{
			NinjaCenter = FVector(Exact.X, Exact.Y, SeaLevel);
		}
	}
	// The further the hull moves in one frame, the less it may push, or the flow reaches the limit of FluidNinja, see VeloFromBrushMotion above
	NinjaFrame = FMath::Lerp(NinjaFrame, FMath::Clamp(static_cast<double>(GetWorld()->GetDeltaSeconds()), 1.0 / 120.0, 1.0 / 15.0), 0.05);
	const double HullPush = -0.127 / (FMath::Max(ShipVelocity.Size2D(), 760.0) * NinjaFrame);
	if (FMath::Abs(HullPush / NinjaPush - 1.0) > 0.1)
	{
		NinjaPush = HullPush;
		BcsLivingNinja::Write(*NinjaSim, TEXT("VeloFromBrushMotion"), FString::Printf(TEXT("%.6f"), HullPush));
	}
	const FVector Rest = NinjaCenter - GetLivingWorld()->GetMaterialOrigin();
	const double Side = NinjaSize * 100.0;
	// A ship that lies still only rocks, there is not much to see
	const double Strength = SimulationStrength * BcsLiving::Smooth(1.0, 4.0, Now - NinjaStart) * BcsLiving::Mix(0.3, 1.0, BcsLiving::Smooth(60.0, 350.0, ShipVelocity.Size2D()));
	NinjaPlace = FLinearColor(static_cast<float>(Rest.X), static_cast<float>(Rest.Y), static_cast<float>(1.0 / Side), static_cast<float>(FMath::Min(Strength, 1.0)));
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("SimPlace"), NinjaPlace);
	const double Push = FMath::Max(1.0, SimulationStrength);
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("SimLook"), FLinearColor(static_cast<float>(SimulationRise * Push), static_cast<float>(SimulationDrag * Push), 1.f, static_cast<float>(1.5 / FMath::Max(NinjaFlow->SizeX, 1))));
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("SimHeight"), FLinearColor(static_cast<float>(SimulationRise * Push), 40.f, 0.f, 0.f));
	Sea->GetMaterial()->SetVectorParameterValue(TEXT("SimRise"), FLinearColor(static_cast<float>(SimulationSlope), 40.f, 0.f, 0.f));
}

void UBcsLivingShipWater::DrawFlow(UMaterialInstanceDynamic& Material) const
{
	Material.SetVectorParameterValue(TEXT("SimPlace"), NinjaSim ? NinjaPlace : FLinearColor(0.f, 0.f, 0.f, 0.f));
	if (NinjaSim)
	{
		Material.SetTextureParameterValue(TEXT("SimFlow"), NinjaFlow);
		Material.SetScalarParameterValue(TEXT("SimPush"), static_cast<float>(SimulationDrag * FMath::Max(1.0, SimulationStrength) * 8.0));
	}
}

void UBcsLivingShipWater::SetSimulation(double Strength, double Slope, double Rise, double Drag)
{
	SimulationStrength = Strength >= 0.0 ? FMath::Min(Strength, 3.0) : SimulationStrength;
	SimulationSlope = Slope >= 0.0 ? Slope : SimulationSlope;
	SimulationRise = Rise >= 0.0 ? Rise : SimulationRise;
	SimulationDrag = Drag >= 0.0 ? Drag : SimulationDrag;
}

void UBcsLivingShipWater::LogNinja() const
{
#if !UE_BUILD_SHIPPING
	if (!NinjaSim)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  FluidNinja LIVE: %s"), bUseFluidNinja && !bNoNinja ? TEXT("waits") : TEXT("off or not in this project"));
		return;
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  FluidNinja LIVE: %.0f m, center %s, ship %s"), NinjaSize, *NinjaCenter.ToString(), *ShipLocation.ToString());
	const UTextureRenderTarget2D* const Targets[] = { NinjaFlow, NinjaPress };
	for (const UTextureRenderTarget2D* Target : Targets)
	{
		TArray<FLinearColor> Pixels;
		FTextureRenderTargetResource* Resource = const_cast<UTextureRenderTarget2D*>(Target)->GameThread_GetRenderTargetResource();
		if (!Resource || !Resource->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)) || Pixels.Num() == 0)
		{
			continue;
		}
		FLinearColor Low = Pixels[0], High = Pixels[0], Sum(0.f, 0.f, 0.f, 0.f);
		for (const FLinearColor& Pixel : Pixels)
		{
			Low = FLinearColor(FMath::Min(Low.R, Pixel.R), FMath::Min(Low.G, Pixel.G), FMath::Min(Low.B, Pixel.B), FMath::Min(Low.A, Pixel.A));
			High = FLinearColor(FMath::Max(High.R, Pixel.R), FMath::Max(High.G, Pixel.G), FMath::Max(High.B, Pixel.B), FMath::Max(High.A, Pixel.A));
			Sum += FLinearColor(FMath::Abs(Pixel.R), FMath::Abs(Pixel.G), FMath::Abs(Pixel.B), FMath::Abs(Pixel.A));
		}
		UE_LOG(LogBcsLivingWorld, Display, TEXT("    %s %dx%d: least %s, most %s, mean size %s"), *Target->GetName(), Target->SizeX, Target->SizeY, *Low.ToString(), *High.ToString(), *(Sum * (1.f / Pixels.Num())).ToString());
	}
#endif
}
