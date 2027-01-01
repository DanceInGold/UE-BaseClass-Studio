#include "BcsBuildingKit.h"

#include "BcsLivingWorldLog.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "QuayLayout.h"

BcsLiving::FKitRules UBcsBuildingKit::MakeRules() const
{
	BcsLiving::FKitRules Rules;
	Rules.Name = TCHAR_TO_UTF8(*GetName());
	Rules.Width = FMath::Clamp(ModuleWidth, 50.0, 2000.0);
	Rules.Height = FMath::Clamp(FloorHeight, 50.0, 2000.0);
	Rules.bFlat = bFlatRoof;
	Rules.WallKind = WallSurface;
	Rules.RoofKind = RoofSurface;
	Rules.Share = Share;
	Rules.MinWide = FMath::Clamp(Wide.X, 1, 40);
	Rules.MaxWide = FMath::Clamp(Wide.Y, Rules.MinWide, 40);
	Rules.MinDeep = FMath::Clamp(Deep.X, 1, 40);
	Rules.MaxDeep = FMath::Clamp(Deep.Y, Rules.MinDeep, 40);
	Rules.MinFloors = FMath::Clamp(Floors.X, 1, 40);
	Rules.MaxFloors = FMath::Clamp(Floors.Y, Rules.MinFloors, 40);
	Rules.Verge = FMath::Clamp(Verge, 0.25, 4.0);
	Rules.RowStep = FMath::Clamp(RowStep, -300.0, 300.0);
	Rules.RowStepHouses = FMath::Clamp(RowStepHouses, 2, 40);
	if (Regions.Num() > 0)
	{
		Rules.Styles = 0;
		for (const EBcsTownStyle Region : Regions)
		{
			Rules.Styles |= 1u << static_cast<unsigned>(Region);
		}
	}
	if (Kinds.Num() > 0)
	{
		Rules.Kinds = 0;
		for (const EBcsBuildingKind Kind : Kinds)
		{
			Rules.Kinds |= 1u << static_cast<unsigned>(Kind);
		}
	}
	for (int32 Index = 0; Index < BcsLiving::SlotCount; ++Index)
	{
		const FString Slot(ANSI_TO_TCHAR(BcsLiving::SlotName(static_cast<BcsLiving::ESlot>(Index))));
		std::vector<std::string>& List = Rules.Modules[static_cast<size_t>(Index)];
		for (const TPair<FName, TObjectPtr<UStaticMesh>>& Module : Modules)
		{
			const FString Name = Module.Key.ToString();
			if (Module.Value && (Name == Slot || Name.StartsWith(Slot + TEXT("_"))))
			{
				List.push_back(TCHAR_TO_UTF8(*Name));
			}
		}
		// The order of a map is not fixed, the houses shall be
		std::sort(List.begin(), List.end());
	}
	return Rules;
}

bool UBcsBuildingKit::FitsTown(const FString& TownName) const
{
	return Towns.Num() == 0 || Towns.ContainsByPredicate([&TownName](const FString& Known) { return Known.Equals(TownName, ESearchCase::IgnoreCase); });
}

UMaterialInterface* UBcsBuildingKit::FindRoofMaterial(const UMaterialInterface* BuiltIn) const
{
	if (RoofMaterial)
	{
		return RoofMaterial;
	}
	const BcsLiving::FKitRules Rules = MakeRules();
	for (const BcsLiving::ESlot Slot : { BcsLiving::ESlot::Flat, BcsLiving::ESlot::Roof2, BcsLiving::ESlot::Roof3, BcsLiving::ESlot::Roof4 })
	{
		for (const std::string& Module : Rules.Modules[static_cast<size_t>(Slot)])
		{
			const TObjectPtr<UStaticMesh>* Mesh = Modules.Find(FName(*FString(UTF8_TO_TCHAR(Module.c_str()))));
			for (int32 Index = 0; Mesh && *Mesh && Index < (*Mesh)->GetStaticMaterials().Num(); ++Index)
			{
				UMaterialInterface* Material = (*Mesh)->GetMaterial(Index);
				if (Material && (!BuiltIn || Material->GetMaterial() != BuiltIn->GetMaterial()))
				{
					return Material;
				}
			}
		}
	}
	return nullptr;
}

TArray<FString> UBcsBuildingKit::FindProblems() const
{
	TArray<FString> Problems;
	const BcsLiving::FKitRules Rules = MakeRules();
	if (BcsLiving::IsQuayKit(Rules) || BcsLiving::IsStructureKit(Rules))
	{
		// Everything else may be missing
		return Problems;
	}
	for (const BcsLiving::ESlot Slot : { BcsLiving::ESlot::Wall, BcsLiving::ESlot::Window, BcsLiving::ESlot::Door })
	{
		if (!Rules.Has(Slot))
		{
			Problems.Add(FString::Printf(TEXT("%s is missing"), ANSI_TO_TCHAR(BcsLiving::SlotName(Slot))));
		}
	}
	if (Problems.Num() == 0 && BcsLiving::SizeHouse(Rules, 0.0, 0.0, 1, false, 0).Deep == 0)
	{
		Problems.Add(Rules.bFlat ? TEXT("Flat is missing") : TEXT("no depth has both Roof and RoofEnd"));
	}
	return Problems;
}

void UBcsBuildingKit::LogKit() const
{
#if !UE_BUILD_SHIPPING
	const BcsLiving::FKitRules Rules = MakeRules();
	if (BcsLiving::IsQuayKit(Rules))
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: %d modules for quays, %.0f cm wide, upper edge %.0f cm above the water, share %.2f"), *GetName(), Modules.Num(), Rules.Width, Rules.Height, Rules.Share);
	}
	else if (BcsLiving::IsStructureKit(Rules))
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: %d structures that stand in for the built-in models, share %.2f"), *GetName(), Modules.Num(), Rules.Share);
	}
	else
	{
		const auto HasAny = [&Rules](BcsLiving::ESlot First, BcsLiving::ESlot Last)
		{
			bool bFound = false;
			for (int32 Slot = static_cast<int32>(First); Slot <= static_cast<int32>(Last); ++Slot)
			{
				bFound = bFound || Rules.Has(static_cast<BcsLiving::ESlot>(Slot));
			}
			return bFound;
		};
		const bool bGround = HasAny(BcsLiving::ESlot::GroundWall, BcsLiving::ESlot::GroundCorner);
		const bool bTop = HasAny(BcsLiving::ESlot::TopWall, BcsLiving::ESlot::TopCorner);
		const bool bOpen = HasAny(BcsLiving::ESlot::RoofEndOpen2, BcsLiving::ESlot::RoofEndOpen4);
		UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: %d modules of %.0f x %.0f cm, houses %d-%d wide, %d-%d deep, %d-%d floors, share %.2f, from far away walls of surface %d and roofs of %d"), *GetName(), Modules.Num(), Rules.Width, Rules.Height, Rules.MinWide, Rules.MaxWide, Rules.MinDeep, Rules.MaxDeep, Rules.MinFloors, Rules.MaxFloors, Rules.Share, WallSurface, RoofSurface);
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  own ground floor: %s, own top floor: %s, free gables with a roof of their own: %s (overhang x %.2f), rows: %.0f cm per house, new after %d"), bGround ? TEXT("yes") : TEXT("no"), bTop ? TEXT("yes") : TEXT("no"), bOpen ? TEXT("yes") : TEXT("no"), Rules.Verge, Rules.RowStep, Rules.RowStepHouses);
	}
	for (int32 Index = 0; Index < BcsLiving::SlotCount; ++Index)
	{
		for (const std::string& Module : Rules.Modules[static_cast<size_t>(Index)])
		{
			const FName Name(*FString(UTF8_TO_TCHAR(Module.c_str())));
			const TObjectPtr<UStaticMesh>* Mesh = Modules.Find(Name);
			const FVector Size = Mesh && *Mesh ? (*Mesh)->GetBounds().BoxExtent * 2.0 : FVector::ZeroVector;
			UE_LOG(LogBcsLivingWorld, Display, TEXT("  %-16s %.0f x %.0f x %.0f cm"), *Name.ToString(), Size.X, Size.Y, Size.Z);
		}
	}
	for (const FString& Problem : FindProblems())
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("  no house can be built: %s"), *Problem);
	}
#endif
}
