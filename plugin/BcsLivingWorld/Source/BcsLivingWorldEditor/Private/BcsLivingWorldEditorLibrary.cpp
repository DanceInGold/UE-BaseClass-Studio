#include "BcsLivingWorldEditorLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#if __has_include("Engine/StaticMeshSourceData.h")
#include "Engine/StaticMeshSourceData.h"
#endif
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "Interfaces/IPluginManager.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogBcsLivingWorldEditor, Log, All);

namespace BcsLivingEditor
{
	/** Position, normal and three pairs of UVs. */
	constexpr int64 FloatsPerVertex = 12;

	/** One of the two files: eight letters, the length of the JSON text, the JSON text, then the raw data. */
	struct FPackedFile
	{
		TArray64<uint8> Bytes;
		TArray<TSharedPtr<FJsonObject>> Entries;
		int64 DataStart = 0;
		bool bTried = false;

		void Load(const TCHAR* FileName, const char* Letters, const TCHAR* ListName)
		{
			if (bTried)
			{
				return;
			}
			bTried = true;
			const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BcsLivingWorld"));
			if (!Plugin.IsValid())
			{
				return;
			}
			const FString Path = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), FileName);
			if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 12 || FMemory::Memcmp(Bytes.GetData(), Letters, 8) != 0)
			{
				UE_LOG(LogBcsLivingWorldEditor, Error, TEXT("%s is missing or broken. Please run 'pnpm living-world' again."), *Path);
				Bytes.Empty();
				return;
			}
			uint32 TextLength = 0;
			FMemory::Memcpy(&TextLength, Bytes.GetData() + 8, sizeof(TextLength));
			DataStart = 12 + static_cast<int64>(TextLength);
			if (DataStart > Bytes.Num())
			{
				Bytes.Empty();
				return;
			}
			const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(Bytes.GetData() + 12), static_cast<int32>(TextLength));
			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(FString(FStringView(Text.Get(), Text.Length())));
			const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
			if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !Root->TryGetArrayField(FString(ListName), List))
			{
				UE_LOG(LogBcsLivingWorldEditor, Error, TEXT("The list in %s can not be read."), *Path);
				return;
			}
			for (const TSharedPtr<FJsonValue>& Value : *List)
			{
				if (const TSharedPtr<FJsonObject> Entry = Value->AsObject())
				{
					Entries.Add(Entry);
				}
			}
		}

		TArray<FString> Names() const
		{
			TArray<FString> Result;
			for (const TSharedPtr<FJsonObject>& Entry : Entries)
			{
				Result.Add(Entry->GetStringField(TEXT("name")));
			}
			return Result;
		}

		TSharedPtr<FJsonObject> Find(const FString& Name) const
		{
			for (const TSharedPtr<FJsonObject>& Entry : Entries)
			{
				if (Entry->GetStringField(TEXT("name")) == Name)
				{
					return Entry;
				}
			}
			return nullptr;
		}
	};

	static FPackedFile Models;
	static FPackedFile Images;

	static void LoadFiles()
	{
		Models.Load(TEXT("models.bin"), "BCSLW001", TEXT("meshes"));
		Images.Load(TEXT("textures.bin"), "BCSLWT01", TEXT("textures"));
	}

	/** Sets a member by name, so that a name that changes between engine versions only costs a line in the log. */
	static void SetOption(UObject* Object, const TCHAR* StructName, const TCHAR* Name, const TCHAR* Value)
	{
		const FStructProperty* Outer = FindFProperty<FStructProperty>(Object->GetClass(), StructName);
		if (!Outer)
		{
			return;
		}
		void* Data = Outer->ContainerPtrToValuePtr<void>(Object);
		if (const FProperty* Property = Outer->Struct->FindPropertyByName(FName(Name)))
		{
			Property->ImportText_Direct(Value, Property->ContainerPtrToValuePtr<void>(Data), Object, PPF_None);
		}
	}

	template <typename T>
	static T* FindOrCreate(const FString& Folder, const FString& Name)
	{
		const FString PackageName = Folder / Name;
		if (T* Known = LoadObject<T>(nullptr, *(PackageName + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Known;
		}
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		T* Created = NewObject<T>(Package, FName(*Name), RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Created);
		return Created;
	}

	/** Fills the mesh from the raw data. False if the entry does not fit the file. */
	static bool Describe(const FJsonObject& Entry, FMeshDescription& Description, FName Slot)
	{
		const int64 VertexCount = static_cast<int64>(Entry.GetNumberField(TEXT("vertices")));
		const int64 TriangleCount = static_cast<int64>(Entry.GetNumberField(TEXT("triangles")));
		const int64 Start = Models.DataStart + static_cast<int64>(Entry.GetNumberField(TEXT("offset")));
		const int64 VertexBytes = VertexCount * FloatsPerVertex * static_cast<int64>(sizeof(float));
		const int64 IndexBytes = TriangleCount * 3 * static_cast<int64>(sizeof(uint32));
		if (VertexCount < 3 || TriangleCount < 1 || Start < Models.DataStart || Start + VertexBytes + IndexBytes > Models.Bytes.Num())
		{
			return false;
		}
		TArray<float> Numbers;
		Numbers.SetNumUninitialized(static_cast<int32>(VertexCount * FloatsPerVertex));
		FMemory::Memcpy(Numbers.GetData(), Models.Bytes.GetData() + Start, VertexBytes);
		TArray<uint32> Indices;
		Indices.SetNumUninitialized(static_cast<int32>(TriangleCount * 3));
		FMemory::Memcpy(Indices.GetData(), Models.Bytes.GetData() + Start + VertexBytes, IndexBytes);

		FStaticMeshAttributes Attributes(Description);
		Attributes.Register();
		Attributes.GetVertexInstanceUVs().SetNumChannels(3);
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();
		TVertexInstanceAttributesRef<FVector2f> Coordinates = Attributes.GetVertexInstanceUVs();
		Description.ReserveNewVertices(static_cast<int32>(VertexCount));
		Description.ReserveNewVertexInstances(static_cast<int32>(VertexCount));
		Description.ReserveNewTriangles(static_cast<int32>(TriangleCount));
		const FPolygonGroupID Group = Description.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;

		TArray<FVertexInstanceID> Corners;
		Corners.Reserve(static_cast<int32>(VertexCount));
		for (int32 Index = 0; Index < static_cast<int32>(VertexCount); ++Index)
		{
			const float* Number = Numbers.GetData() + static_cast<int64>(Index) * FloatsPerVertex;
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = FVector3f(Number[0], Number[1], Number[2]);
			const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertex);
			const FVector3f Normal = FVector3f(Number[3], Number[4], Number[5]).GetSafeNormal();
			// The materials work in world space, any tangent at a right angle to the normal will do
			const FVector3f Side = FMath::Abs(Normal.Z) < 0.95f ? FVector3f(0.f, 0.f, 1.f) : FVector3f(1.f, 0.f, 0.f);
			Normals[Corner] = Normal;
			Tangents[Corner] = FVector3f::CrossProduct(Side, Normal).GetSafeNormal();
			Signs[Corner] = 1.f;
			Colors[Corner] = FVector4f(1.f, 1.f, 1.f, 1.f);
			for (int32 Channel = 0; Channel < 3; ++Channel)
			{
				Coordinates.Set(Corner, Channel, FVector2f(Number[6 + Channel * 2], Number[7 + Channel * 2]));
			}
			Corners.Add(Corner);
		}
		for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
		{
			const uint32 A = Indices[Index];
			const uint32 B = Indices[Index + 1];
			const uint32 C = Indices[Index + 2];
			if (A >= VertexCount || B >= VertexCount || C >= VertexCount || A == B || B == C || A == C)
			{
				continue;
			}
			const FVertexInstanceID Triangle[3] = { Corners[static_cast<int32>(A)], Corners[static_cast<int32>(B)], Corners[static_cast<int32>(C)] };
			Description.CreateTriangle(Group, MakeArrayView(Triangle, 3));
		}
		return true;
	}
}

TArray<FString> UBcsLivingWorldEditorLibrary::GetModelNames()
{
	BcsLivingEditor::LoadFiles();
	return BcsLivingEditor::Models.Names();
}

TArray<FString> UBcsLivingWorldEditorLibrary::GetTextureNames()
{
	BcsLivingEditor::LoadFiles();
	return BcsLivingEditor::Images.Names();
}

TArray<FString> UBcsLivingWorldEditorLibrary::BuildModels(const TArray<FString>& Names, const FString& Folder, const FString& MaterialFolder)
{
	BcsLivingEditor::LoadFiles();
	TArray<FString> Result;
	TArray<UStaticMesh*> Meshes;
	for (const FString& Name : Names)
	{
		const TSharedPtr<FJsonObject> Entry = BcsLivingEditor::Models.Find(Name);
		if (!Entry.IsValid())
		{
			continue;
		}
		const FName Slot(TEXT("Surface"));
		FMeshDescription Description;
		if (!BcsLivingEditor::Describe(*Entry, Description, Slot))
		{
			UE_LOG(LogBcsLivingWorldEditor, Warning, TEXT("Model %s does not fit the file."), *Name);
			continue;
		}
		UStaticMesh* Mesh = BcsLivingEditor::FindOrCreate<UStaticMesh>(Folder, Name);
		const FString Kind = Entry->GetStringField(TEXT("material"));
		const FString MaterialName = TEXT("M_LW_") + Kind;
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *(MaterialFolder / MaterialName + TEXT(".") + MaterialName), nullptr, LOAD_NoWarn | LOAD_Quiet);
		TArray<FStaticMaterial> Slots;
		Slots.Add(FStaticMaterial(Material, Slot, Slot));
		Mesh->SetStaticMaterials(Slots);
		Mesh->SetNumSourceModels(1);
		FMeshBuildSettings& Settings = Mesh->GetSourceModel(0).BuildSettings;
		Settings.bRecomputeNormals = false;
		Settings.bRecomputeTangents = false;
		Settings.bUseMikkTSpace = false;
		Settings.bGenerateLightmapUVs = false;
		Settings.bRemoveDegenerates = true;
		// Walls count their coordinates in metres along the whole side
		Settings.bUseFullPrecisionUVs = Kind == TEXT("Building");
		// Lumen and distant shadows only need the houses as distance fields, leaves and water would only cost memory
		Settings.DistanceFieldResolutionScale = Kind == TEXT("Building") ? 1.f : 0.f;
		const bool bNanite = Entry->GetBoolField(TEXT("nanite"));
		BcsLivingEditor::SetOption(Mesh, TEXT("NaniteSettings"), TEXT("bEnabled"), bNanite ? TEXT("True") : TEXT("False"));
		if (bNanite && Kind == TEXT("Foliage"))
		{
			// Leaves get larger instead of vanishing when Nanite simplifies them in the distance
			BcsLivingEditor::SetOption(Mesh, TEXT("NaniteSettings"), TEXT("bPreserveArea"), TEXT("True"));
			BcsLivingEditor::SetOption(Mesh, TEXT("NaniteSettings"), TEXT("ShapePreservation"), TEXT("PreserveArea"));
		}
		Mesh->CreateMeshDescription(0, MoveTemp(Description));
		Mesh->CommitMeshDescription(0);
		Mesh->SetLightMapCoordinateIndex(0);
		Mesh->MarkPackageDirty();
		Meshes.Add(Mesh);
		Result.Add(Mesh->GetPathName());
	}
	if (Meshes.Num() > 0)
	{
		UStaticMesh::BatchBuild(Meshes, true);
	}
	return Result;
}

TArray<FString> UBcsLivingWorldEditorLibrary::BuildTextures(const TArray<FString>& Names, const FString& Folder)
{
	BcsLivingEditor::LoadFiles();
	const BcsLivingEditor::FPackedFile& File = BcsLivingEditor::Images;
	TArray<FString> Result;
	for (const FString& Name : Names)
	{
		const TSharedPtr<FJsonObject> Entry = File.Find(Name);
		if (!Entry.IsValid())
		{
			continue;
		}
		const int32 Width = static_cast<int32>(Entry->GetNumberField(TEXT("width")));
		const int32 Height = static_cast<int32>(Entry->GetNumberField(TEXT("height")));
		const int32 Depth = FMath::Max(1, static_cast<int32>(Entry->GetNumberField(TEXT("depth"))));
		const int64 Start = File.DataStart + static_cast<int64>(Entry->GetNumberField(TEXT("offset")));
		if (Start < File.DataStart || Start + static_cast<int64>(Width) * Height * Depth * 4 > File.Bytes.Num())
		{
			UE_LOG(LogBcsLivingWorldEditor, Warning, TEXT("Texture %s does not fit the file."), *Name);
			continue;
		}
		UTexture* Texture = nullptr;
		if (Depth > 1)
		{
			Texture = BcsLivingEditor::FindOrCreate<UVolumeTexture>(Folder, Name);
		}
		else
		{
			Texture = BcsLivingEditor::FindOrCreate<UTexture2D>(Folder, Name);
		}
		const bool bNearest = Entry->GetBoolField(TEXT("nearest"));
		Texture->PreEditChange(nullptr);
		Texture->Source.Init(Width, Height, Depth, 1, TSF_BGRA8, File.Bytes.GetData() + Start);
		Texture->SRGB = false;
		// Without compression: blocks would show in slopes of the water and in the edge of a cloud
		Texture->CompressionSettings = TC_VectorDisplacementmap;
		Texture->MipGenSettings = bNearest ? TMGS_NoMipmaps : TMGS_SimpleAverage;
		Texture->Filter = bNearest ? TF_Nearest : TF_Default;
		Texture->LODGroup = TEXTUREGROUP_World;
		Texture->NeverStream = true;
		Texture->PostEditChange();
		Texture->MarkPackageDirty();
		Result.Add(Texture->GetPathName());
	}
	return Result;
}

void UBcsLivingWorldEditorLibrary::Finish()
{
	BcsLivingEditor::Models = BcsLivingEditor::FPackedFile();
	BcsLivingEditor::Images = BcsLivingEditor::FPackedFile();
}

void UBcsLivingWorldEditorLibrary::LogLivingWorldFiles()
{
	BcsLivingEditor::LoadFiles();
	UE_LOG(LogBcsLivingWorldEditor, Display, TEXT("%d models, %d textures"), BcsLivingEditor::Models.Entries.Num(), BcsLivingEditor::Images.Entries.Num());
}
