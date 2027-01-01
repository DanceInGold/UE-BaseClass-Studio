#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HouseLayout.h"
#include "BcsBuildingKit.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** How houses are built, in the order of TownPlanner.h. */
UENUM(BlueprintType)
enum class EBcsTownStyle : uint8
{
	North UMETA(DisplayName="Nordeuropa"),
	British UMETA(DisplayName="England"),
	Med UMETA(DisplayName="Mittelmeer"),
	Nordic UMETA(DisplayName="Skandinavien"),
	Asia UMETA(DisplayName="Ostasien"),
	Orient UMETA(DisplayName="Orient"),
	Tropic UMETA(DisplayName="Tropen"),
	America UMETA(DisplayName="Amerika"),
	Modern UMETA(DisplayName="Modern")
};

/** What a house is for, in the order of HouseLayout.h. */
UENUM(BlueprintType)
enum class EBcsBuildingKind : uint8
{
	Home UMETA(DisplayName="Wohnhaus"),
	Shop UMETA(DisplayName="Geschäftshaus"),
	Warehouse UMETA(DisplayName="Speicher am Hafen"),
	Flats UMETA(DisplayName="Wohnblock"),
	Factory UMETA(DisplayName="Fabrik"),
	Hall UMETA(DisplayName="Halle")
};

/**
 * Own modules that together make houses, usually from the Blender add-on "BCS Gebäude-Bausatz". Every kit below /Game/BuildingKits
 * takes part in the building of towns by itself. The add-on writes all values here, a new handover replaces them.
 */
UCLASS(BlueprintType)
class BCSLIVINGWORLD_API UBcsBuildingKit : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The modules by slot and variant, e.g. Window_A. Slots: see bcs.Towns.Kits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit", meta=(DisplayName="Module"))
	TMap<FName, TObjectPtr<UStaticMesh>> Modules;

	/** Empty: all regions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Where", meta=(DisplayName="Regionen"))
	TArray<EBcsTownStyle> Regions;

	/** Empty: all kinds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Where", meta=(DisplayName="Gebäudearten"))
	TArray<EBcsBuildingKind> Kinds;

	/** Only in these places, e.g. Hamburg. Empty: everywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Where", meta=(DisplayName="Nur in diesen Orten"))
	TArray<FString> Towns;

	/** How many of the houses it fits are built from it. 0 switches the kit off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Where", meta=(DisplayName="Anteil", ClampMin="0", ClampMax="1"))
	double Share = 1.0;

	/** In cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Size", meta=(DisplayName="Breite eines Moduls", ClampMin="50", ClampMax="2000"))
	double ModuleWidth = 300.0;

	/** In cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Size", meta=(DisplayName="Höhe eines Stockwerks", ClampMin="50", ClampMax="2000"))
	double FloorHeight = 300.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Size", meta=(DisplayName="Flachdach"))
	bool bFlatRoof = false;

	/** Number of the surface on most of the walls, for houses far away. -1: not known. Comes from Blender. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category="Kit|Size", meta=(DisplayName="Oberfläche der Wände von fern"))
	int32 WallSurface = -1;

	/** The same for the roofs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category="Kit|Size", meta=(DisplayName="Oberfläche der Dächer von fern"))
	int32 RoofSurface = -1;

	/** Smallest and largest number of modules along the front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Size", meta=(DisplayName="Module breit"))
	FIntPoint Wide = FIntPoint(2, 5);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Size", meta=(DisplayName="Module tief"))
	FIntPoint Deep = FIntPoint(2, 4);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Size", meta=(DisplayName="Stockwerke"))
	FIntPoint Floors = FIntPoint(1, 4);

	/** Times the overhang that the modules RoofEndOpen have. They stand at gables without a neighbour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Roof", meta=(DisplayName="Dachüberstand am Giebel", ClampMin="0.25", ClampMax="4"))
	double Verge = 1.0;

	/** In cm. In a closed row every house stands this much further ahead than the one on its left. 0: in one line, below 0 the other way round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Rows", meta=(DisplayName="Versatz je Haus", ClampMin="-300", ClampMax="300"))
	double RowStep = 0.0;

	/** After so many houses the row begins again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Rows", meta=(DisplayName="Häuser je Treppe", ClampMin="2", ClampMax="40"))
	int32 RowStepHouses = 5;

	/** Lies on the roofs of real houses, which have shapes that no module fits. Empty: the material of the roof modules, if it is an own one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Kit|Roof", meta=(DisplayName="Material für echte Dächer"))
	TObjectPtr<UMaterialInterface> RoofMaterial;

	/** Why no house can be built from it. Empty: everything is there. */
	UFUNCTION(BlueprintCallable, Category="Kit")
	TArray<FString> FindProblems() const;

	/** Modules, sizes and problems. */
	UFUNCTION(BlueprintCallable, Category="Kit|Debug")
	void LogKit() const;

	/** For the planner of the towns. Leaves out modules without a mesh and names that no slot knows. */
	BcsLiving::FKitRules MakeRules() const;
	bool FitsTown(const FString& TownName) const;
	/** nullptr: the roofs look like those of the built-in parts. BuiltIn is their material. */
	UMaterialInterface* FindRoofMaterial(const UMaterialInterface* BuiltIn) const;
};
