#pragma once
#include "CoreMinimal.h"

#define SLATE_BEGIN_ARGS(InWidgetType) \
	public: \
	struct FArguments \
	{ \
		FArguments()

#define SLATE_END_ARGS() \
	};

template <typename T, typename... Args>
TSharedRef<T> MakeSlateWidget(Args&&... InArgs)
{
	T* const Widget = new T();
	Widget->Construct(typename T::FArguments(), std::forward<Args>(InArgs)...);
	return TSharedRef<T>();
}

/** Wie in Unreal: legt ein Slate-Widget an, weitere Argumente gehen an Construct. */
#define SNew(WidgetType, ...) MakeSlateWidget<WidgetType>(__VA_ARGS__)
