#include "BcsLivingSystem.h"

#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "UObject/UnrealType.h"

ABcsLivingWorldActor* UBcsLivingSystem::GetLivingWorld() const
{
	return Cast<ABcsLivingWorldActor>(GetOwner());
}

void UBcsLivingSystem::SetSystemOn(bool bOn)
{
	bSystemOn = bOn;
	ApplySwitch();
}

bool UBcsLivingSystem::IsSystemOn() const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	return bSystemOn && Living && Living->IsLivingWorldEnabled();
}

double UBcsLivingSystem::GetNumber(const FString& Name) const
{
	if (const FBoolProperty* Switch = FindFProperty<FBoolProperty>(GetClass(), FName(*Name)))
	{
		return Switch->GetPropertyValue_InContainer(this) ? 1.0 : 0.0;
	}
	const FDoubleProperty* Number = FindFProperty<FDoubleProperty>(GetClass(), FName(*Name));
	return Number ? Number->GetPropertyValue_InContainer(this) : 0.0;
}

bool UBcsLivingSystem::SetNumber(const FString& Name, double Value)
{
	for (const FBcsLivingSetting& Setting : GetSettings())
	{
		if (!Name.Equals(Setting.Name, ESearchCase::IgnoreCase))
		{
			continue;
		}
		if (const FBoolProperty* Switch = FindFProperty<FBoolProperty>(GetClass(), FName(Setting.Name)))
		{
			Switch->SetPropertyValue_InContainer(this, Value > 0.5);
			return true;
		}
		if (const FDoubleProperty* Number = FindFProperty<FDoubleProperty>(GetClass(), FName(Setting.Name)))
		{
			Number->SetPropertyValue_InContainer(this, FMath::Clamp(Value, Setting.Least, Setting.Most));
			return true;
		}
	}
	return false;
}

bool UBcsLivingSystem::IsHintActive(const FBcsLivingSetting& Setting) const
{
	if (!Setting.HintOn)
	{
		return false;
	}
	const double Now = GetNumber(Setting.HintOn);
	return Setting.bHintAbove ? Now > Setting.HintLimit : Now < Setting.HintLimit;
}

TArray<FString> UBcsLivingSystem::GetHints() const
{
	TArray<FString> Hints;
	if (!IsSystemOn())
	{
		Hints.Add(FString::Printf(TEXT("%s ist ausgeschaltet, kein Wert wirkt."), *GetSystemLabel()));
		return Hints;
	}
	for (const FBcsLivingSetting& Setting : GetSettings())
	{
		if (IsHintActive(Setting))
		{
			Hints.Add(FString::Printf(TEXT("%s: %s"), Setting.Label, Setting.Hint));
		}
	}
	return Hints;
}

void UBcsLivingSystem::LogSystem() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Display, TEXT("%s (%s): %s"), *GetSystemLabel(), *GetName(), IsSystemOn() ? TEXT("on") : TEXT("off"));
	for (const FString& Line : GetSystemLines())
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s"), *Line);
	}
	for (const FBcsLivingSetting& Setting : GetSettings())
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s = %.2f %s (%s)"), Setting.Name, GetNumber(Setting.Name), Setting.Unit, Setting.Label);
	}
	for (const FString& Hint : GetHints())
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  Hinweis: %s"), *Hint);
	}
#endif
}
