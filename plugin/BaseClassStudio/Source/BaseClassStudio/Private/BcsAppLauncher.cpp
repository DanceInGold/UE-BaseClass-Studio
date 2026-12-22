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
		const TCHAR* LauncherBinaryName = TEXT("bcs-studio");
		const TCHAR* LauncherBuildHint = TEXT("pnpm --filter @bcs/app tauri build");

		bool IsFile(const FString& Path)
		{
			return !Path.IsEmpty() && IFileManager::Get().FileExists(*Path);
		}

		bool IsDir(const FString& Path)
		{
			return !Path.IsEmpty() && IFileManager::Get().DirectoryExists(*Path);
		}

		/** Unter macOS ist die App ein Ordner mit der Endung .app. */
		bool IsAppBundle(const FString& Path)
		{
			return Path.EndsWith(TEXT(".app"), ESearchCase::IgnoreCase) && IsDir(Path);
		}

		bool IsStartable(const FString& Path)
		{
#if PLATFORM_MAC
			return IsAppBundle(Path) || IsFile(Path);
#else
			return IsFile(Path);
#endif
		}

		/** Ist das der Repo-Ordner des Tools? Erkennbar an der Tauri-Huelle. */
		bool IsRepoDir(const FString& Dir)
		{
			return IsFile(FPaths::Combine(Dir, TEXT("app"), TEXT("src-tauri"), TEXT("tauri.conf.json")));
		}

		/** Die im Repo gebaute Desktop-App (Release, mit eingebauter Oberflaeche). Leer, wenn es keine gibt. */
		FString BuiltAppInRepo(const FString& Repo)
		{
			const FString Release = FPaths::Combine(Repo, TEXT("app"), TEXT("src-tauri"), TEXT("target"), TEXT("release"));
			TArray<FString> Candidates;
#if PLATFORM_WINDOWS
			Candidates.Add(FPaths::Combine(Release, FString(LauncherBinaryName) + TEXT(".exe")));
#elif PLATFORM_MAC
			Candidates.Add(FPaths::Combine(Release, TEXT("bundle"), TEXT("macos"), FString(LauncherProductName) + TEXT(".app")));
			Candidates.Add(FPaths::Combine(Release, LauncherBinaryName));
#else
			Candidates.Add(FPaths::Combine(Release, LauncherBinaryName));
#endif
			for (const FString& Candidate : Candidates)
			{
				if (IsStartable(Candidate))
				{
					return Candidate;
				}
			}
			return FString();
		}

		/** Programm in einem Installationsordner. */
		FString AppInInstallDir(const FString& Dir)
		{
#if PLATFORM_WINDOWS
			for (const FString& Name : { FString(LauncherProductName) + TEXT(".exe"), FString(LauncherBinaryName) + TEXT(".exe") })
			{
				const FString Candidate = FPaths::Combine(Dir, Name);
				if (IsFile(Candidate))
				{
					return Candidate;
				}
			}
#elif PLATFORM_MAC
			const FString Candidate = FPaths::Combine(Dir, FString(LauncherProductName) + TEXT(".app"));
			if (IsAppBundle(Candidate))
			{
				return Candidate;
			}
#endif
			return FString();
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
				Out.Add(FPaths::Combine(Base, LauncherProductName, FString(LauncherBinaryName) + TEXT(".exe")));
			}
#elif PLATFORM_MAC
			Out.Add(FString(TEXT("/Applications/")) + LauncherProductName + TEXT(".app"));
			Out.Add(FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT("Applications"), FString(LauncherProductName) + TEXT(".app")));
#endif
			return Out;
		}

		/** Startet das Programm. Unter macOS eine .app ueber open, damit Fehler zurueckkommen statt still zu verpuffen. */
		bool StartProgram(const FString& App, const FString& Project, const FString& View, FString& OutMessage)
		{
			const FString ViewArg = View.IsEmpty() ? FString() : FString::Printf(TEXT(" --view %s"), *View);
			if (IsAppBundle(App))
			{
				const FString Args = FString::Printf(TEXT("-a \"%s\" --args --project \"%s\"%s"), *App, *Project, *ViewArg);
				UE_LOG(LogBaseClassStudio, Log, TEXT("App \u00f6ffnen: /usr/bin/open %s"), *Args);
				int32 ReturnCode = -1;
				FString StdOut;
				FString StdErr;
				FPlatformProcess::ExecProcess(TEXT("/usr/bin/open"), *Args, &ReturnCode, &StdOut, &StdErr);
				if (ReturnCode != 0)
				{
					OutMessage = FString::Printf(TEXT("macOS konnte %s nicht \u00f6ffnen (open, Exit %d): %s"), *App, ReturnCode, *StdErr.TrimStartAndEnd());
					return false;
				}
				OutMessage = FString::Printf(TEXT("App gestartet: %s"), *App);
				return true;
			}
			// Pfad in der Schreibweise des Systems (unter Windows mit Backslashes), so wie ihn die App auch selbst sieht.
			FString NativeProject = Project;
			FPaths::MakePlatformFilename(NativeProject);
			const FString Args = FString::Printf(TEXT("--project \"%s\"%s"), *NativeProject, *ViewArg);
			const FString WorkingDir = FPaths::GetPath(App);
			UE_LOG(LogBaseClassStudio, Log, TEXT("App \u00f6ffnen: \"%s\" %s"), *App, *Args);
			FProcHandle Handle = FPlatformProcess::CreateProc(*App, *Args, true, false, false, nullptr, 0, *WorkingDir, nullptr);
			if (!Handle.IsValid())
			{
				OutMessage = FString::Printf(TEXT("Die App lie\u00df sich nicht starten: %s"), *App);
				return false;
			}
			FPlatformProcess::CloseProc(Handle);
			OutMessage = FString::Printf(TEXT("App gestartet: %s"), *App);
			return true;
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
			if (IsStartable(Candidate))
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

	bool Launch(const FString& View, const FString& BrowserLink, FString& OutMessage)
	{
		FString Path = AppPath();
		FPaths::NormalizeDirectoryName(Path);
		const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());

		if (Path.IsEmpty())
		{
			OutMessage = TEXT("Die App wurde am Standardort nicht gefunden. Rechts den Pfad zur App (.exe bzw. .app) oder zum Repo-Ordner des Tools eintragen.");
			return false;
		}
		if (!IsFile(Path) && !IsDir(Path))
		{
			OutMessage = FString::Printf(TEXT("Den Pfad gibt es nicht: %s"), *Path);
			return false;
		}

		// Repo-Ordner: die dort gebaute App, sonst die App im Browser (pnpm dev).
		if (IsDir(Path) && !IsAppBundle(Path) && IsRepoDir(Path))
		{
			const FString Built = BuiltAppInRepo(Path);
			if (!Built.IsEmpty())
			{
				return StartProgram(Built, Project, View, OutMessage);
			}
			if (BrowserLink.IsEmpty())
			{
				OutMessage = FString::Printf(TEXT(
					"%s ist der Repo-Ordner, darin gibt es aber keine gebaute Desktop-App.\n\n"
					"Entweder: unten den Entwicklermodus einschalten, im Repo-Ordner \"pnpm dev\" starten und noch einmal klicken. Dann \u00f6ffnet sich die App im Browser und verbindet sich.\n\n"
					"Oder die Desktop-App einmal bauen: %s"), *Path, LauncherBuildHint);
				return false;
			}
			FString Error;
			FPlatformProcess::LaunchURL(*BrowserLink, nullptr, &Error);
			if (!Error.IsEmpty())
			{
				OutMessage = FString::Printf(TEXT("Der Browser lie\u00df sich nicht \u00f6ffnen: %s"), *Error);
				return false;
			}
			OutMessage = TEXT("App im Browser ge\u00f6ffnet. Bleibt die Seite leer, l\u00e4uft \"pnpm dev\" im Repo-Ordner noch nicht.");
			return true;
		}

		// Installationsordner statt Programm angegeben.
		if (IsDir(Path) && !IsAppBundle(Path))
		{
			const FString Inside = AppInInstallDir(Path);
			if (Inside.IsEmpty())
			{
				OutMessage = FString::Printf(TEXT("In %s liegt keine App. Erwartet: die .exe (Windows) bzw. .app (macOS) oder der Repo-Ordner des Tools."), *Path);
				return false;
			}
			Path = Inside;
		}
		return StartProgram(Path, Project, View, OutMessage);
	}
}
