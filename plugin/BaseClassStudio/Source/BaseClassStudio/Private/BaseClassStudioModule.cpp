#include "BaseClassStudioModule.h"

#include "BcsAppLauncher.h"
#include "BcsBridgeServer.h"
#include "BcsCameraVisualizer.h"
#include "BcsWorldMapPanel.h"
#include "BcsWorldMapSetup.h"
#include "Components/SceneComponent.h"
#include "BcsLog.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/CoreDelegates.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Modules/ModuleManager.h"
#include "UnrealEdGlobals.h"
#include "Editor/UnrealEdEngine.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

DEFINE_LOG_CATEGORY(LogBaseClassStudio);

namespace
{
	const FName StatusTabName(TEXT("BaseClassStudioStatus"));
	const FName WorldMapTabName(TEXT("BaseClassStudioWorldMap"));

	FText StatusText(const TWeakPtr<FBcsBridgeServer>& WeakServer)
	{
		const TSharedPtr<FBcsBridgeServer> Server = WeakServer.Pin();
		if (!Server.IsValid() || !Server->IsRunning())
		{
			return FText::FromString(TEXT("Der Bridge-Server l\u00e4uft nicht. Der Grund steht im Output Log unter LogBaseClassStudio."));
		}
		const int32 Clients = Server->NumClients();
		const FString Connected = Clients == 0
			? FString(TEXT("Keine App verbunden."))
			: (Clients == 1 ? FString(TEXT("Eine App ist verbunden.")) : FString::Printf(TEXT("%d Apps sind verbunden."), Clients));
		return FText::FromString(FString::Printf(TEXT("Der Bridge-Server l\u00e4uft auf 127.0.0.1, Port %d.\n%s"), Server->GetPort(), *Connected));
	}

	FText SessionText(const TWeakPtr<FBcsBridgeServer>& WeakServer)
	{
		const TSharedPtr<FBcsBridgeServer> Server = WeakServer.Pin();
		if (!Server.IsValid() || !Server->IsRunning())
		{
			return FText::GetEmpty();
		}
		return FText::FromString(FString::Printf(
			TEXT("In der App auf \"Verbinden\" klicken und diesen Projektordner angeben. Port und Token liest sie selbst aus:\n%s\nDas Token wechselt bei jedem Start des Editors."),
			*Server->GetSessionFile()));
	}

	/** Meldung unten rechts, wenn die Karte fertig ist. Das Fenster kann dann laengst zu sein. */
	void NotifyWorldMap(const bool bInstall, const TWeakPtr<FBcsWorldMapSetup> WeakSetup)
	{
		const TSharedPtr<FBcsWorldMapSetup> Setup = WeakSetup.Pin();
		if (!bInstall || !Setup.IsValid())
		{
			return;
		}
		FNotificationInfo Info(FText::FromString(Setup->HasError() ? FString(TEXT("Die Weltkarte lie\u00df sich nicht installieren. Der Grund steht unter Tools > Weltkarte installieren.")) : Setup->GetMessage()));
		Info.ExpireDuration = 8.0f;
		if (const TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
		{
			Item->SetCompletionState(Setup->HasError() ? SNotificationItem::CS_Fail : SNotificationItem::CS_Success);
		}
	}

	/** Startet die App mit diesem Projekt, auf Wunsch gleich in einer Ansicht ("world": Weltkarte). */
	FReply OpenApp(const TWeakPtr<FBcsBridgeServer>& WeakServer, const FString& View)
	{
		// Ohne gebaute Desktop-App im Repo oeffnet der Knopf die App im Browser, wenn der Entwicklermodus an ist.
		FString BrowserLink;
		if (const TSharedPtr<FBcsBridgeServer> Pinned = WeakServer.Pin())
		{
			if (Pinned->IsRunning() && Pinned->AllowsDevOrigins())
			{
				BrowserLink = FString::Printf(TEXT("http://localhost:1420/#connect=%d:%s"), Pinned->GetPort(), *Pinned->GetToken());
				if (!View.IsEmpty())
				{
					BrowserLink += FString::Printf(TEXT("&view=%s"), *View);
				}
			}
		}
		FString Message;
		if (BcsAppLauncher::Launch(View, BrowserLink, Message))
		{
			UE_LOG(LogBaseClassStudio, Log, TEXT("%s"), *Message);
			FNotificationInfo Info(FText::FromString(Message));
			Info.ExpireDuration = 6.0f;
			FSlateNotificationManager::Get().AddNotification(Info);
		}
		else
		{
			UE_LOG(LogBaseClassStudio, Warning, TEXT("App \u00f6ffnen: %s"), *Message);
			FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Message));
		}
		return FReply::Handled();
	}
}

#if !UE_BUILD_SHIPPING
namespace
{
	/** Server fuer den Konsolenbefehl. Gesetzt, solange das Modul laeuft. */
	TWeakPtr<FBcsBridgeServer> GStatusServer;

	/** bcs.Studio.Status: Port, Sitzungsdatei und verbundene Apps ins Output Log, zum Vergleich mit verbindung.log der App. */
	FAutoConsoleCommand StudioStatusCommand(
		TEXT("bcs.Studio.Status"),
		TEXT("Zeigt Port, Sitzungsdatei, verbundene Apps und den Pfad der App von BaseClass Studio."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			const TSharedPtr<FBcsBridgeServer> Pinned = GStatusServer.Pin();
			if (!Pinned.IsValid() || !Pinned->IsRunning())
			{
				UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Status: Der Bridge-Server laeuft nicht."));
				return;
			}
			UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Status: 127.0.0.1:%d, Apps verbunden: %d, Entwicklermodus: %s"),
				Pinned->GetPort(), Pinned->NumClients(), Pinned->AllowsDevOrigins() ? TEXT("an") : TEXT("aus"));
			UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Status: Sitzungsdatei %s (%s)"),
				*Pinned->GetSessionFile(), IFileManager::Get().FileExists(*Pinned->GetSessionFile()) ? TEXT("vorhanden") : TEXT("FEHLT"));
			UE_LOG(LogBaseClassStudio, Display, TEXT("bcs.Studio.Status: App %s, Projekt %s"),
				*BcsAppLauncher::AppPath(), *FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()));
		}));

	/** Installation der Weltkarte fuer den Konsolenbefehl. Gesetzt, solange das Modul laeuft. */
	TWeakPtr<FBcsWorldMapSetup> GWorldMapSetup;

	/** bcs.Studio.Map: dasselbe wie das Fenster "Weltkarte installieren", ohne Fenster. */
	FAutoConsoleCommand StudioMapCommand(
		TEXT("bcs.Studio.Map"),
		TEXT("Weltkarte installieren. Ohne Argument: Zustand und Ids der Karten. install <Id,Id>: laden, bauen, ins Projekt legen. cancel: abbrechen. clean: Rohdaten loeschen."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			const TSharedPtr<FBcsWorldMapSetup> Setup = GWorldMapSetup.Pin();
			if (!Setup.IsValid())
			{
				return;
			}
			const FString Command = Args.Num() > 0 ? Args[0].ToLower() : FString();
			if (Command == TEXT("install"))
			{
				TArray<FString> Ids;
				if (Args.Num() > 1)
				{
					Args[1].ParseIntoArray(Ids, TEXT(","));
				}
				Setup->Install(Ids);
			}
			else if (Command == TEXT("cancel"))
			{
				Setup->Cancel();
			}
			else if (Command == TEXT("clean"))
			{
				Setup->Clean();
			}
			else
			{
				Setup->LogStatus();
				Setup->Refresh();
			}
		}));
}
#endif

void FBaseClassStudioModule::StartupModule()
{
	// Beim Kochen, im Build-Server und in anderen Commandlets gibt es niemanden, der sich verbindet.
	if (!GIsEditor || IsRunningCommandlet())
	{
		return;
	}

	Server = MakeShared<FBcsBridgeServer>();
	Server->Start();
#if !UE_BUILD_SHIPPING
	GStatusServer = Server;
#endif

	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(StatusTabName, FOnSpawnTab::CreateRaw(this, &FBaseClassStudioModule::SpawnStatusTab))
		.SetDisplayName(FText::FromString(TEXT("BaseClass Studio")))
		.SetTooltipText(FText::FromString(TEXT("Zeigt, ob die App UE BaseClass Studio mit diesem Editor verbunden ist.")))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory());

	WorldMapSetup = MakeShared<FBcsWorldMapSetup>();
	WorldMapSetup->OnFinished.AddStatic(&NotifyWorldMap, TWeakPtr<FBcsWorldMapSetup>(WorldMapSetup));
#if !UE_BUILD_SHIPPING
	GWorldMapSetup = WorldMapSetup;
#endif
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(WorldMapTabName, FOnSpawnTab::CreateRaw(this, &FBaseClassStudioModule::SpawnWorldMapTab))
		.SetDisplayName(FText::FromString(TEXT("Weltkarte installieren")))
		.SetTooltipText(FText::FromString(TEXT("Karte f\u00fcr das Weltsystem w\u00e4hlen, laden, bauen und ins Projekt legen.")))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory());

	// Gizmo fuer Kameras aus dem Baustein cam. GUnrealEd gibt es erst nach dem Start der Engine
	if (GUnrealEd)
	{
		RegisterVisualizers();
	}
	else
	{
		PostEngineInitHandle = FCoreDelegates::OnPostEngineInit.AddRaw(this, &FBaseClassStudioModule::RegisterVisualizers);
	}
}

void FBaseClassStudioModule::RegisterVisualizers()
{
	if (!GUnrealEd || CameraVisualizer.IsValid())
	{
		return;
	}
	// Fuer USceneComponent: Unreal sucht den Visualizer entlang der Elternklassen, so erreicht er jede
	// generierte Komponente. Der Visualizer selbst zeichnet nur bei Klassen mit GetCameraTransform und CameraOffset.
	// Hat eine Klasse einen eigenen Visualizer (z. B. Spline, Licht), gewinnt der.
	CameraVisualizer = MakeShared<FBcsCameraVisualizer>();
	GUnrealEd->RegisterComponentVisualizer(USceneComponent::StaticClass()->GetFName(), CameraVisualizer);
	CameraVisualizer->OnRegister();
}

void FBaseClassStudioModule::ShutdownModule()
{
	FCoreDelegates::OnPostEngineInit.Remove(PostEngineInitHandle);
	if (GUnrealEd && CameraVisualizer.IsValid())
	{
		GUnrealEd->UnregisterComponentVisualizer(USceneComponent::StaticClass()->GetFName());
	}
	CameraVisualizer.Reset();
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(StatusTabName);
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(WorldMapTabName);
	}
	// Bricht eine laufende Installation ab. Sie geht beim naechsten Mal weiter.
	if (WorldMapSetup.IsValid())
	{
		WorldMapSetup->Stop();
		WorldMapSetup.Reset();
	}
	if (Server.IsValid())
	{
		Server->Stop();
		Server.Reset();
	}
}

TSharedRef<SDockTab> FBaseClassStudioModule::SpawnWorldMapTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SBcsWorldMapPanel, WorldMapSetup.ToSharedRef())
		];
}

TSharedRef<SDockTab> FBaseClassStudioModule::SpawnStatusTab(const FSpawnTabArgs& Args)
{
	const TWeakPtr<FBcsBridgeServer> WeakServer = Server;

	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SBox)
			.Padding(FMargin(16.0f))
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					SNew(STextBlock)
					.AutoWrapText(true)
					.Text_Lambda([WeakServer]() { return StatusText(WeakServer); })
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					SNew(STextBlock)
					.AutoWrapText(true)
					.Text_Lambda([WeakServer]() { return SessionText(WeakServer); })
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 8.0f)
				[
					SNew(SCheckBox)
					.ToolTipText(FText::FromString(TEXT("Nur zum Entwickeln am Tool: l\u00e4sst auch die App im Browser zu, die \"pnpm dev\" unter http://localhost:1420 startet. Die fertige Desktop-App braucht das nicht.")))
					.IsChecked_Lambda([WeakServer]()
					{
						const TSharedPtr<FBcsBridgeServer> Pinned = WeakServer.Pin();
						return Pinned.IsValid() && Pinned->AllowsDevOrigins() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
					})
					.OnCheckStateChanged_Lambda([WeakServer](const ECheckBoxState State)
					{
						if (const TSharedPtr<FBcsBridgeServer> Pinned = WeakServer.Pin())
						{
							Pinned->SetAllowDevOrigins(State == ECheckBoxState::Checked);
						}
					})
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Entwicklermodus: App im Browser zulassen (pnpm dev)")))
					]
				]

				// App aus dem Editor oeffnen (FR-E07). Sie bekommt das Projekt mit und verbindet sich selbst.
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(SButton)
						.Text(FText::FromString(TEXT("App \u00f6ffnen")))
						.ToolTipText_Lambda([]()
						{
							const FString App = BcsAppLauncher::AppPath();
							return FText::FromString(App.IsEmpty()
								? FString(TEXT("Die App wurde am Standardort nicht gefunden. Pfad rechts eintragen."))
								: FString::Printf(TEXT("Startet %s mit diesem Projekt. Die App verbindet sich von selbst."), *App));
						})
						.OnClicked_Lambda([WeakServer]() { return OpenApp(WeakServer, FString()); })
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(SButton)
						.Text(FText::FromString(TEXT("Weltkarte \u00f6ffnen")))
						.ToolTipText(FText::FromString(TEXT("\u00d6ffnet die App gleich an der Weltkarte. Dort Seegebiete oder eigene Zonen einer Seite zuordnen. Die Zonen landen in Content/WorldMap/WorldZones.json.")))
						.OnClicked_Lambda([WeakServer]() { return OpenApp(WeakServer, TEXT("world")); })
					]
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					[
						SNew(SEditableTextBox)
						.Text(FText::FromString(BcsAppLauncher::ConfiguredAppPath()))
						.HintText_Lambda([]()
						{
							const FString Found = BcsAppLauncher::AppPath();
							return FText::FromString(Found.IsEmpty() ? FString(TEXT("Pfad zur App (.exe oder .app) oder zum Repo-Ordner des Tools")) : Found);
						})
						.ToolTipText(FText::FromString(TEXT("Die installierte App (.exe unter Windows, .app unter macOS) oder der Repo-Ordner des Tools. Im Repo-Ordner nimmt der Knopf die gebaute Desktop-App, ohne sie die App im Browser (pnpm dev, Entwicklermodus an). Leer lassen, wenn die App am Standardort des Installers liegt.")))
						// Schon beim Tippen speichern: Wer danach direkt auf den Knopf klickt, hat nie Enter gedrueckt.
						.OnTextChanged_Lambda([](const FText& Text)
						{
							BcsAppLauncher::SetAppPath(Text.ToString());
						})
					]
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Left)
				.Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Weltkarte installieren")))
					.ToolTipText(FText::FromString(TEXT("Karte f\u00fcr das Weltsystem w\u00e4hlen, laden, bauen und ins Projekt legen. Steht auch im Men\u00fc Tools.")))
					.OnClicked_Lambda([]()
					{
						FGlobalTabmanager::Get()->TryInvokeTab(WorldMapTabName);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Left)
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Link f\u00fcr den Browser kopieren")))
					.ToolTipText(FText::FromString(TEXT("Kopiert einen Link mit Port und Token in die Zwischenablage. Im Browser ge\u00f6ffnet, verbindet sich die App von selbst.")))
					.IsEnabled_Lambda([WeakServer]()
					{
						const TSharedPtr<FBcsBridgeServer> Pinned = WeakServer.Pin();
						return Pinned.IsValid() && Pinned->IsRunning() && Pinned->AllowsDevOrigins();
					})
					.OnClicked_Lambda([WeakServer]()
					{
						if (const TSharedPtr<FBcsBridgeServer> Pinned = WeakServer.Pin())
						{
							const FString Link = FString::Printf(TEXT("http://localhost:1420/#connect=%d:%s"), Pinned->GetPort(), *Pinned->GetToken());
							FPlatformApplicationMisc::ClipboardCopy(*Link);
						}
						return FReply::Handled();
					})
				]
			]
		];
}

IMPLEMENT_MODULE(FBaseClassStudioModule, BaseClassStudio)
