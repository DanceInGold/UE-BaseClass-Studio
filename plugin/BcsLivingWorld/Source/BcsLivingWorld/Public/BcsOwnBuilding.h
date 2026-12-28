#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BcsOwnBuilding.generated.h"

class UStaticMesh;

/** An own model that stands instead of a real house. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsOwnHouse
{
	GENERATED_BODY()

	/** None: the house is only taken away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="House", meta=(DisplayName="Modell"))
	TObjectPtr<UStaticMesh> Mesh;

	/** Degrees. 0: X of the model looks to the north. The add-on for Blender fills it in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="House", meta=(DisplayName="Drehung"))
	double Yaw = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="House", meta=(DisplayName="Größe", ClampMin="0.01", ClampMax="100"))
	double Scale = 1.0;

	/** Its middle stands on the middle of the house and its lowest point on the floor, wherever the model has its origin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="House", meta=(DisplayName="Von selbst mittig"))
	bool bCenter = true;

	/** In cm: north, east, up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="House", meta=(DisplayName="Verschiebung"))
	FVector Offset = FVector::ZeroVector;

	/** More real houses that this model covers and that go away. Names from bcs.Towns.Which. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="House", meta=(DisplayName="Ersetzt auch"))
	TArray<FName> Others;
};

/**
 * Replaces one real house by an own model, usually from the Blender add-on "BCS Gebäude-Bausatz" or from bcs.Towns.Replace. Every
 * one below /Game/BuildingKits counts by itself.
 */
UCLASS(BlueprintType)
class BCSLIVINGWORLD_API UBcsOwnBuilding : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Name of the real house from bcs.Towns.Which, e.g. HH_J0000PTK_160. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="House", meta=(DisplayName="Kennung"))
	FName Building;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="House", meta=(DisplayName="Haus"))
	FBcsOwnHouse House;

	/** Where the house stands. Finds it again when newer data of the city gives it another name. 0, 0: only by its name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="House", meta=(DisplayName="Breite"))
	double Latitude = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="House", meta=(DisplayName="Länge"))
	double Longitude = 0.0;

	/** What is replaced by what. */
	UFUNCTION(BlueprintCallable, Category="House|Debug")
	void LogBuilding() const;
};
