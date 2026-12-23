#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class FBcsWorldMapSetup;
class SVerticalBox;
struct FBcsMapGroup;
struct FBcsMapOption;

/** Fenster "Weltkarte installieren": Karte und Reviere waehlen, laden, bauen und ins Projekt legen. */
class SBcsWorldMapPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBcsWorldMapPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const TSharedRef<FBcsWorldMapSetup>& InSetup);
	virtual ~SBcsWorldMapPanel() override;

private:
	/** Baut die Liste der Karten neu auf und uebernimmt die Auswahl der installierten Karte. */
	void RebuildOptions();
	TSharedRef<SWidget> MakeOption(const FBcsMapGroup& Group, const FBcsMapOption& Option);
	void Select(const FString& Id, bool bOn);

	/** Gewaehlte Ids in der Reihenfolge der Liste. */
	TArray<FString> SelectedIds() const;

	FText InstalledText() const;
	/** Was die Auswahl laedt, wie gross sie wird, und ob der Arbeitsspeicher reicht. */
	FText SummaryText() const;
	bool CanInstall() const;

	FReply OnInstall();
	FReply OnClean();

	TSharedPtr<FBcsWorldMapSetup> Setup;
	TSharedPtr<SVerticalBox> OptionList;
	TSet<FString> Selected;
	/** Hat der Benutzer selbst gewaehlt? Dann aendert neues Einlesen seine Auswahl nicht. */
	bool bTouched = false;
	FDelegateHandle StatusHandle;
};
