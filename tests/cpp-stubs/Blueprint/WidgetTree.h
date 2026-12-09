#pragma once
#include "Components/Widget.h"
class UWidgetTree : public UObject
{
public:
	TObjectPtr<UWidget> RootWidget;
	template <typename WidgetT>
	WidgetT* ConstructWidget(TSubclassOf<UWidget> WidgetClass = nullptr, FName WidgetName = NAME_None)
	{
		static_assert(std::is_base_of_v<UWidget, WidgetT>, "ConstructWidget braucht ein Widget");
		return nullptr;
	}
	UWidget* FindWidget(const FName& Name) const { return nullptr; }
	/** In Unreal mit TFunctionRef<void(UWidget*)>. */
	template <typename Predicate>
	void ForEachWidget(Predicate&& Pred) const { Pred(static_cast<UWidget*>(nullptr)); }
};
