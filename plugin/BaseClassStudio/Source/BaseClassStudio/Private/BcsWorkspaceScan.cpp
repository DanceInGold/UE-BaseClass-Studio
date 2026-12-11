#include "BcsWorkspaceScan.h"

#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "BcsJson.h"
#include "BcsStamp.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Blueprint.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Interfaces/IProjectManager.h"
#include "Misc/App.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ModuleDescriptor.h"
#include "Modules/ModuleManager.h"
#include "ProjectDescriptor.h"
#include "UObject/Class.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Name einer Klasse, wie er in C++ steht, z. B. AActor oder UHealthComponent. */
	FString CppName(const UClass* Class)
	{
		return FString::Printf(TEXT("%s%s"), Class->GetPrefixCPP(), *Class->GetName());
	}

	/**
	 * Macht aus dem Wert eines Asset-Registry-Tags wie
	 * /Script/CoreUObject.Class'/Script/SpaceGame.ShipPawn' den C++-Namen AShipPawn.
	 */
	FString ParentFromTag(const FString& TagValue)
	{
		if (TagValue.IsEmpty() || TagValue == TEXT("None"))
		{
			return FString();
		}
		const FString ObjectPath = FPackageName::ExportTextPathToObjectPath(TagValue);
		if (const UClass* Class = FindObject<UClass>(nullptr, *ObjectPath))
		{
			return CppName(Class);
		}
		// Klasse nicht geladen: wenigstens den Namen hinter dem letzten Punkt liefern.
		int32 Dot = INDEX_NONE;
		return ObjectPath.FindLastChar(TEXT('.'), Dot) ? ObjectPath.Mid(Dot + 1) : ObjectPath;
	}

	FString NativeParent(const FAssetData& Asset)
	{
		static const FName NativeParentTag(TEXT("NativeParentClass"));
		static const FName ParentTag(TEXT("ParentClass"));
		FString Value;
		if (Asset.GetTagValue(NativeParentTag, Value) || Asset.GetTagValue(ParentTag, Value))
		{
			return ParentFromTag(Value);
		}
		return FString();
	}

	void FindAssets(IAssetRegistry& Registry, const FTopLevelAssetPath& ClassPath, const bool bRecursiveClasses, TArray<FAssetData>& OutAssets)
	{
		FARFilter Filter;
		Filter.ClassPaths.Add(ClassPath);
		Filter.bRecursiveClasses = bRecursiveClasses;
		Filter.PackagePaths.Add(FName(TEXT("/Game")));
		Filter.bRecursivePaths = true;
		Registry.GetAssets(Filter, OutAssets);
		OutAssets.Sort([](const FAssetData& A, const FAssetData& B)
		{
			return A.PackageName.LexicalLess(B.PackageName);
		});
	}

	/** Art einer C++-Klasse, wie die App sie kennt (WorkspaceCppClass.kind). */
	FString KindOf(const UClass* Class)
	{
		static const UClass* UserWidgetClass = FindObject<UClass>(nullptr, TEXT("/Script/UMG.UserWidget"));
		if (Class->IsChildOf(ACharacter::StaticClass()))
		{
			return TEXT("Character");
		}
		if (Class->IsChildOf(APawn::StaticClass()))
		{
			return TEXT("Pawn");
		}
		if (Class->IsChildOf(AActor::StaticClass()))
		{
			return TEXT("Actor");
		}
		if (Class->IsChildOf(USceneComponent::StaticClass()))
		{
			return TEXT("SceneComponent");
		}
		if (Class->IsChildOf(UActorComponent::StaticClass()))
		{
			return TEXT("ActorComponent");
		}
		if (UserWidgetClass && Class->IsChildOf(UserWidgetClass))
		{
			return TEXT("UserWidget");
		}
		return TEXT("Object");
	}

	/** Pfad fuer #include: ModuleRelativePath ohne Public/, Classes/ oder Private/ am Anfang. */
	FString IncludePath(const FString& ModuleRelativePath)
	{
		FString Path = ModuleRelativePath;
		for (const TCHAR* Prefix : { TEXT("Public/"), TEXT("Classes/"), TEXT("Private/") })
		{
			if (Path.RemoveFromStart(Prefix, ESearchCase::CaseSensitive))
			{
				break;
			}
		}
		return Path;
	}

	/** Woher der Header einer Klasse stammt. Fehlt er, gilt er als fremd. */
	EBcsFileOrigin HeaderOrigin(const FString& Module, const FString& ModuleRelativePath)
	{
		const FString Header = FPaths::Combine(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), TEXT("Source"), Module, ModuleRelativePath);
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Header))
		{
			return EBcsFileOrigin::Foreign;
		}
		return BcsStamp::Inspect(Text);
	}

	TArray<TSharedPtr<FJsonValue>> CppClasses(const TArray<FString>& Modules)
	{
		struct FEntry
		{
			FString Name;
			TSharedPtr<FJsonObject> Json;
		};
		TArray<FEntry> Entries;

		for (TObjectIterator<UClass> It; It; ++It)
		{
			const UClass* Class = *It;
			if (!Class->HasAnyClassFlags(CLASS_Native) || Class->HasAnyClassFlags(CLASS_Deprecated | CLASS_NewerVersionExists))
			{
				continue;
			}
			const FString PackageName = Class->GetOutermost()->GetName();
			FString Module = PackageName;
			if (!Module.RemoveFromStart(TEXT("/Script/"), ESearchCase::CaseSensitive) || !Modules.Contains(Module))
			{
				continue;
			}
			const FString ModuleRelativePath = Class->GetMetaData(TEXT("ModuleRelativePath"));
			if (ModuleRelativePath.IsEmpty())
			{
				continue;
			}
			// Generierte Bases gehoeren dem Tool und sind keine "vorhandenen" Klassen. Die eigene Klasse dazu
			// erscheint mit bcsOwned, damit Neu-Generieren sie nicht als Namenskonflikt meldet.
			const EBcsFileOrigin Origin = HeaderOrigin(Module, ModuleRelativePath);
			if (Origin == EBcsFileOrigin::Tool || Origin == EBcsFileOrigin::ToolEdited)
			{
				continue;
			}

			TArray<TSharedPtr<FJsonValue>> Properties;
			for (TFieldIterator<FProperty> PropertyIt(Class, EFieldIteratorFlags::ExcludeSuper); PropertyIt; ++PropertyIt)
			{
				const FProperty* Property = *PropertyIt;
				// Nur was Blueprints lesen duerfen und in C++ public ist, taugt als Quelle (FR-W06).
				if (!Property->HasAnyPropertyFlags(CPF_BlueprintVisible) || Property->HasAnyPropertyFlags(CPF_NativeAccessSpecifierProtected | CPF_NativeAccessSpecifierPrivate))
				{
					continue;
				}
				FString ExtendedType;
				const FString Type = Property->GetCPPType(&ExtendedType) + ExtendedType;
				const TSharedRef<FJsonObject> PropertyJson = MakeShared<FJsonObject>();
				PropertyJson->SetStringField(TEXT("type"), Type);
				PropertyJson->SetStringField(TEXT("name"), Property->GetName());
				Properties.Add(MakeShared<FJsonValueObject>(PropertyJson));
			}

			const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
			Json->SetStringField(TEXT("name"), CppName(Class));
			Json->SetStringField(TEXT("kind"), KindOf(Class));
			Json->SetStringField(TEXT("include"), IncludePath(ModuleRelativePath));
			Json->SetStringField(TEXT("module"), Module);
			Json->SetArrayField(TEXT("properties"), Properties);
			Json->SetStringField(TEXT("header"), FString::Printf(TEXT("Source/%s/%s"), *Module, *ModuleRelativePath));
			if (Origin == EBcsFileOrigin::User)
			{
				Json->SetBoolField(TEXT("bcsOwned"), true);
			}
			Entries.Add({ CppName(Class), Json });
		}

		Entries.Sort([](const FEntry& A, const FEntry& B)
		{
			return A.Name.Compare(B.Name, ESearchCase::CaseSensitive) < 0;
		});
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FEntry& Entry : Entries)
		{
			Out.Add(MakeShared<FJsonValueObject>(Entry.Json));
		}
		return Out;
	}
}

TArray<FString> BcsWorkspace::ProjectModules()
{
	TArray<FString> Modules;
	if (const FProjectDescriptor* Project = IProjectManager::Get().GetCurrentProject())
	{
		for (const FModuleDescriptor& Module : Project->Modules)
		{
			Modules.Add(Module.Name.ToString());
		}
	}
	return Modules;
}

FString BcsWorkspace::EngineVersion()
{
	const FEngineVersion& Version = FEngineVersion::Current();
	return FString::Printf(TEXT("%d.%d"), Version.GetMajor(), Version.GetMinor());
}

TSharedRef<FJsonObject> BcsWorkspace::BuildSnapshot(int32& OutBlueprintCount)
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	const TArray<FString> Modules = ProjectModules();
	static const FTopLevelAssetPath WidgetBlueprintPath(TEXT("/Script/UMGEditor"), TEXT("WidgetBlueprint"));

	// Blueprints und Widget-Blueprints: Widget-Blueprints sind auch Blueprints und werden hier getrennt.
	TArray<FAssetData> BlueprintAssets;
	FindAssets(Registry, UBlueprint::StaticClass()->GetClassPathName(), true, BlueprintAssets);

	TArray<TSharedPtr<FJsonValue>> Blueprints;
	TArray<TSharedPtr<FJsonValue>> Widgets;
	for (const FAssetData& Asset : BlueprintAssets)
	{
		const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("name"), Asset.AssetName.ToString());
		Json->SetStringField(TEXT("path"), Asset.PackageName.ToString());
		Json->SetStringField(TEXT("parent"), NativeParent(Asset));
		if (Asset.AssetClassPath == WidgetBlueprintPath)
		{
			Widgets.Add(MakeShared<FJsonValueObject>(Json));
			continue;
		}
		// Diese Felder fuellt erst der tiefe Scan (Meilenstein 3). Die App erwartet sie trotzdem.
		Json->SetArrayField(TEXT("levels"), TArray<TSharedPtr<FJsonValue>>());
		Json->SetArrayField(TEXT("tags"), TArray<TSharedPtr<FJsonValue>>());
		Json->SetArrayField(TEXT("components"), TArray<TSharedPtr<FJsonValue>>());
		Json->SetArrayField(TEXT("variables"), TArray<TSharedPtr<FJsonValue>>());
		Blueprints.Add(MakeShared<FJsonValueObject>(Json));
	}
	OutBlueprintCount = Blueprints.Num();

	TArray<FAssetData> LevelAssets;
	FindAssets(Registry, UWorld::StaticClass()->GetClassPathName(), false, LevelAssets);
	TArray<FString> Levels;
	for (const FAssetData& Asset : LevelAssets)
	{
		Levels.Add(Asset.AssetName.ToString());
	}

	const TSharedRef<FJsonObject> Workspace = MakeShared<FJsonObject>();
	Workspace->SetStringField(TEXT("format"), TEXT("bcs-workspace"));
	Workspace->SetNumberField(TEXT("version"), 1);
	Workspace->SetStringField(TEXT("project"), FApp::GetProjectName());
	Workspace->SetStringField(TEXT("engineVersion"), EngineVersion());
	Workspace->SetArrayField(TEXT("modules"), BcsJson::ToJsonArray(Modules));
	Workspace->SetArrayField(TEXT("levels"), BcsJson::ToJsonArray(Levels));
	Workspace->SetArrayField(TEXT("blueprints"), Blueprints);
	Workspace->SetArrayField(TEXT("widgets"), Widgets);
	Workspace->SetArrayField(TEXT("cppClasses"), CppClasses(Modules));
	return Workspace;
}
