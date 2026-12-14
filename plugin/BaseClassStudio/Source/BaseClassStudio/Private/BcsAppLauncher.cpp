#include "BcsAppLauncher.h"

#include "BcsLog.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

namespace BcsAppLauncher
{
	namespace
	{
		const TCHAR* LauncherSection = TEXT("BaseClassStudio");
		const TCHAR* LauncherAppPathKey = TEXT("AppPath");
		const TCHAR* LauncherProductName = TEXT("UE BaseClass Studio");

		bool AppExists(const FString& Path)
		{
			// Unter macOS ist die App ein Ordner (.app), unter Windows eine .exe.
			return !Path.IsEmpty() && (IFileManager::Get().FileExists(*Path) || IFileManager::Get().DirectoryExists(*Path));
		}

		/** Standardorte der Installer (Tauri: NSIS und MSI unter Windows, DMG unter macOS). */
		TArray<FString> DefaultLocations()
		{
			TArray<FString> Out;
#if PLATFORM_WINDOWS
			const FString LocalAppData = FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"));
			const FString ProgramFiles = FPlatformMisc::GetEnvironmentVariable(TEXT("ProgramFiles"));
			for (const FString& Base : { LocalAppData, ProgramFiles })
			{
				if (Base.IsEmpty())
				{
					continue;
				}
				Out.Add(FPaths::Combine(Base, LauncherProductName, FString(LauncherProductName) + TEXT(".exe")));
				Out.Add(FPaths::Combine(Base, LauncherProductName, TEXT("bcs-studio.exe")));
			}
#elif PLATFORM_MAC
			Out.Add(FString(TEXT("/Applications/")) + LauncherProductName + TEXT(".app"));
			Out.Add(FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT("Applications"), FString(LauncherProductName) + TEXT(".app")));
#endif
			return Out;
		}
	}

	FString ConfiguredAppPath()
	{
		FString Path;
		if (GConfig)
		{
			GConfig->GetString(LauncherSection, LauncherAppPathKey, Path, GEditorSettingsIni);
		}
		return Path.TrimStartAndEnd().TrimQuotes();
	}

	FString AppPath()
	{
		const FString Configured = ConfiguredAppPath();
		if (!Configured.IsEmpty())
		{
			return Configured;
		}
		for (const FString& Candidate : DefaultLocations())
		{
			if (AppExists(Candidate))
			{
				return Candidate;
			}
		}
		return FString();
	}

	void SetAppPath(const FString& Path)
	{
		if (GConfig)
		{
			GConfig->SetString(LauncherSection, LauncherAppPathKey, *Path.TrimStartAndEnd().TrimQuotes(), GEditorSettingsIni);
			GConfig->Flush(false, GEditorSettingsIni);
		}
	}

	bool Launch(FString& OutError)
	{
		const FString App = AppPath();
		if (App.IsEmpty() || !AppExists(App))
		{
			OutError = App.IsEmpty()
				? FString(TEXT("Die App wurde am Standardort nicht gefunden. Bitte den Pfad zur App eintragen."))
				: FString::Printf(TEXT("Die App gibt es unter %s nicht."), *App);
			return false;
		}
		const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());

#if PLATFORM_MAC
		// Eine .app startet macOS ueber open. -n waere ein zweites Fenster, ohne -n holt open die laufende App nach vorn.
		const FString Program = TEXT("/usr/bin/open");
		const FString Args = FString::Printf(TEXT("-a \"%s\" --args --project \"%s\""), *App, *Project);
#else
		const FString& Program = App;
		const FString Args = FString::Printf(TEXT("--project \"%s\""), *Project);
#endif
		FProcHandle Handle = FPlatformProcess::CreateProc(*Program, *Args, true, false, false, nullptr, 0, nullptr, nullptr);
		if (!Handle.IsValid())
		{
			OutError = FString::Printf(TEXT("Die App liess sich nicht starten: %s"), *App);
			return false;
		}
		FPlatformProcess::CloseProc(Handle);
		UE_LOG(LogBaseClassStudio, Log, TEXT("App gestartet: %s %s"), *Program, *Args);
		return true;
	}
}
