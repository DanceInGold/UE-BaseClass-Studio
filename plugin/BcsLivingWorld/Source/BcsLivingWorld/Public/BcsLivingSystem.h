#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "BcsLivingSystem.generated.h"

class ABcsLivingWorldActor;

/** What is written about one value of a system in the test panel, the console and the log. Filled by scripts/living-world/settings.mjs. */
struct FBcsLivingSetting
{
	const TCHAR* Name;
	const TCHAR* Label;
	const TCHAR* Unit;
	bool bSwitch;
	double Least;
	double Most;
	/** One of the few that everybody sets, the others are details. */
	bool bImportant;
	const TCHAR* Text;
	const TCHAR* Changes;
	const TCHAR* Same;
	/** The value has little or no effect while this number is above or below the limit. */
	const TCHAR* HintOn;
	double HintLimit;
	bool bHintAbove;
	const TCHAR* Hint;
};

namespace BcsLivingSettings
{
	using FSetting = FBcsLivingSetting;
}

/**
 * One system of the living world, e.g. the sea. It hangs on the living world, which gives all systems the same place, time, ship, camera, coast
 * and ground. Every system can be switched and set without the others, has its own console commands and writes its own state to the log.
 */
UCLASS(Abstract)
class BCSLIVINGWORLD_API UBcsLivingSystem : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Switches only this system. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="System", meta=(DisplayName="Eingeschaltet", ToolTip="Schaltet nur dieses System. Alle anderen laufen weiter."))
	bool bSystemOn = true;

	UFUNCTION(BlueprintCallable, Category="System")
	void SetSystemOn(bool bOn);

	/** Switched on, and the living world as well. */
	UFUNCTION(BlueprintPure, Category="System")
	bool IsSystemOn() const;

	/** Writes the state, all values and what keeps them from acting to the log. */
	UFUNCTION(BlueprintCallable, Category="System")
	void LogSystem() const;

	/** Shows or hides what belongs to the system. Called by the living world, too, when it is switched as a whole. */
	virtual void ApplySwitch() {}
	/** All values that can be set, in the order of the test panel. */
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const { return TConstArrayView<FBcsLivingSetting>(); }
	/** The name on the screen. */
	virtual FString GetSystemLabel() const { return FString(); }
	/** What the system does right now, for the screen and the log. */
	virtual TArray<FString> GetSystemLines() const { return TArray<FString>(); }

	/** A value by its name, a switch is 0 or 1. Also numbers that hints ask for. */
	virtual double GetNumber(const FString& Name) const;
	/** Sets a value within its limits. False if there is none with this name. */
	bool SetNumber(const FString& Name, double Value);
	/** Why values have little or no effect at the moment. */
	TArray<FString> GetHints() const;
	/** Is this hint true now? */
	bool IsHintActive(const FBcsLivingSetting& Setting) const;

protected:
	ABcsLivingWorldActor* GetLivingWorld() const;
};
