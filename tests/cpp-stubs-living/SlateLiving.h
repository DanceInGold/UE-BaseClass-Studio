#pragma once
#include "CoreMinimal.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#undef SNew
/** Wie in Unreal: SNew(Widget).Argument(Wert)[Inhalt] ergibt ein TSharedRef auf das Widget. */
template <typename WidgetType>
struct TLivingArgs
{
	using FArgs = typename WidgetType::FArguments;
	FArgs Args;
};
template <typename WidgetType> struct TLivingDecl { TSharedRef<WidgetType> operator<<=(const typename WidgetType::FArguments&) const { return TSharedRef<WidgetType>(); } };
#define SNew(WidgetType, ...) TLivingDecl<WidgetType>() <<= WidgetType::FArguments()
#define LIVING_ARG(Type, Name) FArguments& Name(const Type&) { return *this; }
#define LIVING_CONTENT() FArguments& operator[](const TSharedRef<SWidget>&) { return *this; }
struct FLivingSlot
{
	FLivingSlot& AutoHeight() { return *this; }
	FLivingSlot& Padding(const FMargin&) { return *this; }
	FLivingSlot& operator[](const TSharedRef<SWidget>&) { return *this; }
	FLivingSlot&& Move() { return static_cast<FLivingSlot&&>(*this); }
};
struct EVisibility { static const EVisibility SelfHitTestInvisible; };
inline const EVisibility EVisibility::SelfHitTestInvisible;
