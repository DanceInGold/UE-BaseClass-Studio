#include "BcsWorldMapPanel.h"

#include "BcsWorldMapSetup.h"
#include "Editor.h"
#include "HAL/PlatformProcess.h"
#include "Misc/MessageDialog.h"
#include "Styling/AppStyle.h"
#include "Styling/StyleColors.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** Das Spiel im Editor haelt die Karte offen, Windows ersetzt sie dann nicht. */
	bool IsMapInUse()
	{
		return GEditor && GEditor->IsPlaySessionInProgress();
	}

	EVisibility VisibleIf(const bool bVisible)
	{
		return bVisible ? EVisibility::Visible : EVisibility::Collapsed;
	}
}

void SBcsWorldMapPanel::Construct(const FArguments& InArgs, const TSharedRef<FBcsWorldMapSetup>& InSetup)
{
	Setup = InSetup;
	StatusHandle = Setup->OnStatusChanged.AddSP(this, &SBcsWorldMapPanel::RebuildOptions);

	const FMargin Below(0.0f, 0.0f, 0.0f, 12.0f);
	ChildSlot
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot()
		.Padding(FMargin(16.0f))
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(Below)
			[
				SNew(STextBlock)
				.AutoWrapText(true)
				.Text(this, &SBcsWorldMapPanel::InstalledText)
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SAssignNew(OptionList, SVerticalBox)
				.IsEnabled_Lambda([this]() { return !Setup->IsWorking(); })
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(Below)
			[
				SNew(STextBlock)
				.AutoWrapText(true)
				.Text(this, &SBcsWorldMapPanel::SummaryText)
				.Visibility_Lambda([this]() { return VisibleIf(!Setup->IsWorking()); })
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(Below)
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([this]() { return VisibleIf(Setup->IsWorking()); })
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(STextBlock)
					.AutoWrapText(true)
					.Text_Lambda([this]() { return FText::FromString(Setup->GetStepText()); })
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SProgressBar)
					.Percent_Lambda([this]() { return Setup->GetProgress(); })
				]
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(Below)
			[
				SNew(STextBlock)
				.AutoWrapText(true)
				.Text_Lambda([this]() { return FText::FromString(Setup->GetMessage()); })
				.ColorAndOpacity_Lambda([this]() { return Setup->HasError() ? FSlateColor(FStyleColors::Error) : FSlateColor(FStyleColors::Success); })
				.Visibility_Lambda([this]() { return VisibleIf(!Setup->IsWorking() && !Setup->GetMessage().IsEmpty()); })
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(Below)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Installieren")))
					.ToolTipText(FText::FromString(TEXT("L\u00e4dt fehlende Rohdaten, baut die Karte und legt sie nach Content/WorldMap/World.bcsmap. Du kannst dabei weiterarbeiten.")))
					.IsEnabled(this, &SBcsWorldMapPanel::CanInstall)
					.OnClicked(this, &SBcsWorldMapPanel::OnInstall)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Abbrechen")))
					.IsEnabled_Lambda([this]() { return Setup->IsWorking(); })
					.OnClicked_Lambda([this]()
					{
						Setup->Cancel();
						return FReply::Handled();
					})
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Neu einlesen")))
					.IsEnabled_Lambda([this]() { return !Setup->IsBusy(); })
					.OnClicked_Lambda([this]()
					{
						Setup->Refresh();
						return FReply::Handled();
					})
				]
			]

			// Nur wenn Node.js nicht gefunden wurde
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(Below)
			[
				SNew(SEditableTextBox)
				.Visibility_Lambda([this]() { return VisibleIf(Setup->IsNodeMissing() || !FBcsWorldMapSetup::ConfiguredNodePath().IsEmpty()); })
				.Text(FText::FromString(FBcsWorldMapSetup::ConfiguredNodePath()))
				.HintText(FText::FromString(TEXT("Pfad zu Node.js (node.exe unter Windows, node unter macOS)")))
				.ToolTipText(FText::FromString(TEXT("Leer lassen, wenn Node.js am \u00fcblichen Ort liegt. Mit Enter \u00fcbernehmen.")))
				.OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type)
				{
					FBcsWorldMapSetup::SetNodePath(Text.ToString());
					Setup->Refresh();
				})
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([this]() { return VisibleIf(Setup->GetStatus().IsSet() && Setup->GetStatus()->CacheMb > 0.0); })
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(STextBlock)
					.AutoWrapText(true)
					.Text_Lambda([this]()
					{
						const double Mb = Setup->GetStatus().IsSet() ? Setup->GetStatus()->CacheMb : 0.0;
						return FText::FromString(FString::Printf(TEXT("Zwischenspeicher mit Rohdaten: %.0f MB"), Mb));
					})
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Ordner zeigen")))
					.OnClicked_Lambda([this]()
					{
						if (Setup->GetStatus().IsSet())
						{
							FPlatformProcess::ExploreFolder(*Setup->GetStatus()->CacheDir);
						}
						return FReply::Handled();
					})
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Leeren")))
					.ToolTipText(FText::FromString(TEXT("L\u00f6scht die Rohdaten. Die Karte im Projekt bleibt. Die n\u00e4chste genaue Karte l\u00e4dt sie neu, dann mit dem neuesten Stand von OpenStreetMap.")))
					.IsEnabled_Lambda([this]() { return !Setup->IsWorking(); })
					.OnClicked(this, &SBcsWorldMapPanel::OnClean)
				]
			]
		]
	];

	RebuildOptions();
	Setup->Refresh();
}

SBcsWorldMapPanel::~SBcsWorldMapPanel()
{
	if (Setup.IsValid())
	{
		Setup->OnStatusChanged.Remove(StatusHandle);
	}
}

void SBcsWorldMapPanel::RebuildOptions()
{
	OptionList->ClearChildren();
	if (!Setup->GetStatus().IsSet())
	{
		return;
	}
	const FBcsMapStatus& Status = Setup->GetStatus().GetValue();
	if (!bTouched)
	{
		Selected = TSet<FString>(Status.InstalledSelection);
	}
	for (const FBcsMapGroup& Group : Status.Groups)
	{
		// In einer Gruppe mit genau einer Option gilt ohne Auswahl die erste, wie im Skript.
		const bool bAny = Group.Options.ContainsByPredicate([this](const FBcsMapOption& Option) { return Selected.Contains(Option.Id); });
		if (Group.bSingle && !bAny && Group.Options.Num() > 0)
		{
			Selected.Add(Group.Options[0].Id);
		}

		OptionList->AddSlot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, 4.0f)
		[
			SNew(STextBlock)
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
			.Text(FText::FromString(Group.Name))
		];
		for (const FBcsMapOption& Option : Group.Options)
		{
			OptionList->AddSlot()
			.AutoHeight()
			.Padding(8.0f, 0.0f, 0.0f, 6.0f)
			[
				MakeOption(Group, Option)
			];
		}
		OptionList->AddSlot()
		.AutoHeight()
		[
			SNew(SBox)
			.HeightOverride(8.0f)
		];
	}
}

TSharedRef<SWidget> SBcsWorldMapPanel::MakeOption(const FBcsMapGroup& Group, const FBcsMapOption& Option)
{
	const FString Id = Option.Id;
	TArray<FString> Others;
	if (Group.bSingle)
	{
		for (const FBcsMapOption& Other : Group.Options)
		{
			if (Other.Id != Id)
			{
				Others.Add(Other.Id);
			}
		}
	}
	return SNew(SCheckBox)
		.Style(FAppStyle::Get(), FName(Group.bSingle ? TEXT("RadioButton") : TEXT("Checkbox")))
		.IsChecked_Lambda([this, Id]() { return Selected.Contains(Id) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Id, Others, bSingle = Group.bSingle](const ECheckBoxState State)
		{
			for (const FString& Other : Others)
			{
				Select(Other, false);
			}
			Select(Id, bSingle || State == ECheckBoxState::Checked);
		})
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.Text(FText::FromString(FString::Printf(TEXT("%s, etwa %.0f MB\n%s"), *Option.Name, Option.SizeMb, *Option.Description)))
		];
}

void SBcsWorldMapPanel::Select(const FString& Id, const bool bOn)
{
	bTouched = true;
	if (bOn)
	{
		Selected.Add(Id);
	}
	else
	{
		Selected.Remove(Id);
	}
}

TArray<FString> SBcsWorldMapPanel::SelectedIds() const
{
	TArray<FString> Out;
	if (Setup->GetStatus().IsSet())
	{
		for (const FBcsMapGroup& Group : Setup->GetStatus()->Groups)
		{
			for (const FBcsMapOption& Option : Group.Options)
			{
				if (Selected.Contains(Option.Id))
				{
					Out.Add(Option.Id);
				}
			}
		}
	}
	return Out;
}

FText SBcsWorldMapPanel::InstalledText() const
{
	if (!Setup->GetStatus().IsSet())
	{
		return FText::FromString(Setup->IsBusy() ? TEXT("Wird eingelesen \u2026") : TEXT("Die Karten lie\u00dfen sich nicht einlesen."));
	}
	const FBcsMapStatus& Status = Setup->GetStatus().GetValue();
	if (!Status.bInstalled)
	{
		return FText::FromString(TEXT("Im Projekt liegt noch keine Weltkarte. Ohne sie hat das Weltsystem keine K\u00fcsten."));
	}
	FString Out = FString::Printf(TEXT("Im Projekt: %s, %.0f MB."), *Status.InstalledName, Status.InstalledMb);
	if (!Status.InstalledAttribution.IsEmpty())
	{
		Out += FString::Printf(TEXT("\nIm Spiel nennen, z. B. im Abspann: %s"), *Status.InstalledAttribution);
	}
	return FText::FromString(Out);
}

FText SBcsWorldMapPanel::SummaryText() const
{
	if (!Setup->GetStatus().IsSet())
	{
		return FText::GetEmpty();
	}
	const FBcsMapStatus& Status = Setup->GetStatus().GetValue();
	double DownloadMb = 0.0;
	double MemoryGb = 0.0;
	TSet<FString> Needs;
	for (const FBcsMapGroup& Group : Status.Groups)
	{
		for (const FBcsMapOption& Option : Group.Options)
		{
			if (Selected.Contains(Option.Id))
			{
				Needs.Append(Option.Needs);
				MemoryGb = FMath::Max(MemoryGb, Option.MemoryGb);
			}
		}
	}
	for (const FBcsMapSource& Source : Status.Sources)
	{
		if (!Source.bPresent && Needs.Contains(Source.Id))
		{
			DownloadMb += Source.DownloadMb;
		}
	}

	TArray<FString> Lines;
	if (DownloadMb > 0.0)
	{
		Lines.Add(FString::Printf(TEXT("L\u00e4dt vorher einmalig etwa %.0f MB. Danach gehen weitere Karten ohne Internet."), DownloadMb));
	}
	else if (Needs.Num() > 0)
	{
		Lines.Add(TEXT("Die Rohdaten sind schon geladen."));
	}
	if (MemoryGb > 0.0)
	{
		Lines.Add(FString::Printf(TEXT("Das Bauen braucht etwa %.0f GB freien Arbeitsspeicher, dieser Rechner hat insgesamt %.0f GB."), MemoryGb, Status.MemoryGb));
	}
	if (IsMapInUse())
	{
		Lines.Add(TEXT("Erst das Spiel im Editor beenden, es benutzt die Karte."));
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
}

bool SBcsWorldMapPanel::CanInstall() const
{
	return !Setup->IsBusy() && Setup->GetStatus().IsSet() && !IsMapInUse();
}

FReply SBcsWorldMapPanel::OnInstall()
{
	Setup->Install(SelectedIds());
	return FReply::Handled();
}

FReply SBcsWorldMapPanel::OnClean()
{
	const FText Question = FText::FromString(TEXT("Rohdaten der Weltkarte l\u00f6schen? Die Karte im Projekt bleibt. F\u00fcr die n\u00e4chste genaue Karte wird alles neu geladen."));
	if (FMessageDialog::Open(EAppMsgType::YesNo, Question) == EAppReturnType::Yes)
	{
		Setup->Clean();
	}
	return FReply::Handled();
}
