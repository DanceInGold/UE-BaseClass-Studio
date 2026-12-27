#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BcsLivingWorldEditorLibrary.generated.h"

class UMaterialInterface;

/**
 * Turns the calculated models and textures of the plugin (Resources/models.bin, Resources/textures.bin) into assets.
 * Content/Python/bcs_living_world/build.py calls these functions when the editor starts.
 */
UCLASS()
class BCSLIVINGWORLDEDITOR_API UBcsLivingWorldEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Names of all models in models.bin. Empty if the file is missing or broken. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Editor")
	static TArray<FString> GetModelNames();

	/** Names of all textures in textures.bin. Empty if the file is missing or broken. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Editor")
	static TArray<FString> GetTextureNames();

	/** Creates or updates the static meshes in the folder, several at once. Returns the paths of the assets, not yet saved. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Editor")
	static TArray<FString> BuildModels(const TArray<FString>& Names, const FString& Folder, const FString& MaterialFolder);

	/**
	 * Creates or updates the static meshes of a building kit from Blender (modules.bin, see blender/bcs_building_kit/export.py).
	 * Materials by slot, a material that somebody has chosen on the mesh stays. Returns the paths of the assets, not yet saved.
	 */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Editor")
	static TArray<FString> BuildKitModules(const FString& File, const FString& Folder, const TMap<FString, UMaterialInterface*>& Materials);

	/** Creates or updates the textures in the folder. Returns the paths of the assets, not yet saved. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Editor")
	static TArray<FString> BuildTextures(const TArray<FString>& Names, const FString& Folder);

	/** Gives the memory of the two files back. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Editor")
	static void Finish();

	/** Writes to the log what the files hold. */
	UFUNCTION(BlueprintCallable, Category = "BCS|Living World|Debug")
	static void LogLivingWorldFiles();
};
