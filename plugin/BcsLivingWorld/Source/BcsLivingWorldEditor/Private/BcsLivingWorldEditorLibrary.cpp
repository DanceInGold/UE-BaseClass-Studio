#include "BcsLivingWorldEditorLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#if __has_include("Engine/StaticMeshSourceData.h")
#include "Engine/StaticMeshSourceData.h"
#endif
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Engine/VolumeTexture.h"
#include "ImageCore.h"
#include "ImageUtils.h"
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
			Read(FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), FileName), Letters, ListName, TEXT("Please run 'pnpm living-world' again."));
		}

		void Read(const FString& Path, const char* Letters, const TCHAR* ListName, const TCHAR* Help)
		{
			bTried = true;
			if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 12 || FMemory::Memcmp(Bytes.GetData(), Letters, 8) != 0)
			{
				UE_LOG(LogBcsLivingWorldEditor, Error, TEXT("%s is missing or broken. %s"), *Path, Help);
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
			if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !Root->TryGetArrayField(ListName, List))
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

	/** One map of a set as Size x Size pixels, the numbers as they are in the file. False if the file can not be read. */
	static bool ReadMap(const FString& Path, int32 Size, FImage& Out)
	{
		FImage Now;
		if (!FImageUtils::LoadImage(*Path, Now) || Now.SizeX < 1 || Now.SizeY < 1)
		{
			return false;
		}
		// Linear on both sides means that no number changes, neither of a color nor of a normal
		Now.GammaSpace = EGammaSpace::Linear;
		while (Now.SizeX >= Size * 2 && Now.SizeY >= Size * 2)
		{
			// Half by half, so that every pixel counts
			FImage Half;
			Now.ResizeTo(Half, Now.SizeX / 2, Now.SizeY / 2, ERawImageFormat::BGRA8, EGammaSpace::Linear);
			Now = MoveTemp(Half);
		}
		Now.ResizeTo(Out, Size, Size, ERawImageFormat::BGRA8, EGammaSpace::Linear);
		return Out.RawData.Num() == static_cast<int64>(Size) * Size * 4;
	}

	static UTexture2DArray* FillArray(const FString& Folder, const FString& Name, int32 Size, int32 Slices, const TArray64<uint8>& Pixels, bool bColor)
	{
		UTexture2DArray* Texture = FindOrCreate<UTexture2DArray>(Folder, Name);
		Texture->PreEditChange(nullptr);
		Texture->Source.Init(Size, Size, Slices, 1, TSF_BGRA8, Pixels.GetData());
		Texture->SRGB = bColor;
		Texture->CompressionSettings = bColor ? TC_Default : TC_BC7;
		Texture->MipGenSettings = TMGS_SimpleAverage;
		Texture->LODGroup = TEXTUREGROUP_World;
		Texture->AddressX = TA_Wrap;
		Texture->AddressY = TA_Wrap;
		Texture->PostEditChange();
		Texture->MarkPackageDirty();
		return Texture;
	}

	/** Triangles in a row that share a material. */
	struct FSection
	{
		FName Slot;
		int64 Triangles = 0;
	};

	/** The sections of an entry. Without a list everything has the one material. */
	static TArray<FSection> ReadSections(const FJsonObject& Entry, FName OnlySlot)
	{
		TArray<FSection> Result;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Entry.TryGetArrayField(TEXT("sections"), List))
		{
			for (const TSharedPtr<FJsonValue>& Value : *List)
			{
				if (const TSharedPtr<FJsonObject> Section = Value->AsObject())
				{
					Result.Add({ FName(*Section->GetStringField(TEXT("slot"))), static_cast<int64>(Section->GetNumberField(TEXT("triangles"))) });
				}
			}
		}
		if (Result.Num() == 0)
		{
			Result.Add({ OnlySlot, static_cast<int64>(Entry.GetNumberField(TEXT("triangles"))) });
		}
		return Result;
	}

	/** Fills the mesh from the raw data. False if the entry does not fit the file. */
	static bool Describe(const FPackedFile& File, const FJsonObject& Entry, FMeshDescription& Description, const TArray<FSection>& Sections)
	{
		const int64 VertexCount = static_cast<int64>(Entry.GetNumberField(TEXT("vertices")));
		const int64 TriangleCount = static_cast<int64>(Entry.GetNumberField(TEXT("triangles")));
		const int64 Start = File.DataStart + static_cast<int64>(Entry.GetNumberField(TEXT("offset")));
		const int64 VertexBytes = VertexCount * FloatsPerVertex * static_cast<int64>(sizeof(float));
		const int64 IndexBytes = TriangleCount * 3 * static_cast<int64>(sizeof(uint32));
		if (VertexCount < 3 || TriangleCount < 1 || Start < File.DataStart || Start + VertexBytes + IndexBytes > File.Bytes.Num())
		{
			return false;
		}
		TArray<float> Numbers;
		Numbers.SetNumUninitialized(static_cast<int32>(VertexCount * FloatsPerVertex));
		FMemory::Memcpy(Numbers.GetData(), File.Bytes.GetData() + Start, VertexBytes);
		TArray<uint32> Indices;
		Indices.SetNumUninitialized(static_cast<int32>(TriangleCount * 3));
		FMemory::Memcpy(Indices.GetData(), File.Bytes.GetData() + Start + VertexBytes, IndexBytes);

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
		TArray<FPolygonGroupID> Groups;
		TArray<int64> Ends;
		int64 End = 0;
		for (const FSection& Section : Sections)
		{
			const FPolygonGroupID Group = Description.CreatePolygonGroup();
			Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Section.Slot;
			End += Section.Triangles * 3;
			Groups.Add(Group);
			Ends.Add(End);
		}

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
		int32 Current = 0;
		for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
		{
			while (Current + 1 < Groups.Num() && Index >= Ends[Current])
			{
				++Current;
			}
			const uint32 A = Indices[Index];
			const uint32 B = Indices[Index + 1];
			const uint32 C = Indices[Index + 2];
			if (A >= VertexCount || B >= VertexCount || C >= VertexCount || A == B || B == C || A == C)
			{
				continue;
			}
			const FVertexInstanceID Triangle[3] = { Corners[static_cast<int32>(A)], Corners[static_cast<int32>(B)], Corners[static_cast<int32>(C)] };
			Description.CreateTriangle(Groups[Current], MakeArrayView(Triangle, 3));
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
		if (!BcsLivingEditor::Describe(BcsLivingEditor::Models, *Entry, Description, BcsLivingEditor::ReadSections(*Entry, Slot)))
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

TArray<FString> UBcsLivingWorldEditorLibrary::BuildKitModules(const FString& File, const FString& Folder, const TMap<FString, UMaterialInterface*>& Materials)
{
	BcsLivingEditor::FPackedFile Kit;
	Kit.Read(File, "BCSLW001", TEXT("meshes"), TEXT("Please hand the kit over from Blender again."));
	TArray<FString> Result;
	TArray<UStaticMesh*> Meshes;
	for (const TSharedPtr<FJsonObject>& Entry : Kit.Entries)
	{
		const FString Name = Entry->GetStringField(TEXT("name"));
		const TArray<BcsLivingEditor::FSection> Sections = BcsLivingEditor::ReadSections(*Entry, FName(TEXT("BCS_Surface")));
		FMeshDescription Description;
		if (!BcsLivingEditor::Describe(Kit, *Entry, Description, Sections))
		{
			UE_LOG(LogBcsLivingWorldEditor, Warning, TEXT("Module %s does not fit the file."), *Name);
			continue;
		}
		UStaticMesh* Mesh = BcsLivingEditor::FindOrCreate<UStaticMesh>(Folder, Name);
		TArray<FStaticMaterial> Slots;
		bool bOwnMaterials = false;
		for (const BcsLivingEditor::FSection& Section : Sections)
		{
			const FString SlotName = Section.Slot.ToString();
			bOwnMaterials |= SlotName != TEXT("BCS_Surface");
			// What somebody has chosen on the mesh stays
			UMaterialInterface* Material = nullptr;
			for (const FStaticMaterial& Known : Mesh->GetStaticMaterials())
			{
				if (Known.MaterialSlotName == Section.Slot)
				{
					Material = Known.MaterialInterface;
				}
			}
			if (!Material)
			{
				Material = Materials.FindRef(SlotName);
			}
			Slots.Add(FStaticMaterial(Material, Section.Slot, Section.Slot));
		}
		Mesh->SetStaticMaterials(Slots);
		Mesh->SetNumSourceModels(1);
		FMeshBuildSettings& Settings = Mesh->GetSourceModel(0).BuildSettings;
		Settings.bRecomputeNormals = false;
		// The surfaces of the game calculate in world space, only own normal maps need the direction of the coordinates
		Settings.bRecomputeTangents = bOwnMaterials;
		Settings.bUseMikkTSpace = bOwnMaterials;
		Settings.bGenerateLightmapUVs = false;
		Settings.bRemoveDegenerates = true;
		Settings.bUseFullPrecisionUVs = true;
		Settings.DistanceFieldResolutionScale = 1.f;
		BcsLivingEditor::SetOption(Mesh, TEXT("NaniteSettings"), TEXT("bEnabled"), TEXT("True"));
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

TArray<FString> UBcsLivingWorldEditorLibrary::BuildSurfaceTextures(const TArray<FString>& Colors, const TArray<FString>& Normals, const TArray<FString>& Roughness, const TArray<FString>& Metallic, const TArray<bool>& NormalsUp, int32 Size, const FString& Folder, const FString& ColorName, const FString& DetailName)
{
	TArray<FString> Broken;
	const int32 Sets = Colors.Num();
	if (Normals.Num() != Sets || Roughness.Num() != Sets || Metallic.Num() != Sets || NormalsUp.Num() != Sets)
	{
		UE_LOG(LogBcsLivingWorldEditor, Error, TEXT("Surface textures: every set needs an entry in all lists."));
		return Colors;
	}
	// Without sets a small empty slice, so that the materials have something to hold on to
	const int32 Slices = FMath::Max(1, Sets);
	const int32 Side = Sets > 0 ? FMath::RoundUpToPowerOfTwo(FMath::Clamp(Size, 64, 4096)) : 4;
	const int64 SliceBytes = static_cast<int64>(Side) * Side * 4;
	TArray64<uint8> Color;
	TArray64<uint8> Detail;
	Color.Init(128, SliceBytes * Slices);
	Detail.SetNumUninitialized(SliceBytes * Slices);
	for (int32 Set = 0; Set < Slices; ++Set)
	{
		uint8* ColorTo = Color.GetData() + SliceBytes * Set;
		uint8* DetailTo = Detail.GetData() + SliceBytes * Set;
		for (int64 At = 0; At < SliceBytes; At += 4)
		{
			// Blue roughness, green and red the normal, alpha metallic
			DetailTo[At] = 204;
			DetailTo[At + 1] = 128;
			DetailTo[At + 2] = 128;
			DetailTo[At + 3] = 0;
		}
		if (Sets == 0)
		{
			break;
		}
		const auto Read = [&Broken, Side](const FString& Path, FImage& Out)
		{
			if (Path.IsEmpty())
			{
				return false;
			}
			if (!BcsLivingEditor::ReadMap(Path, Side, Out))
			{
				Broken.Add(Path);
				return false;
			}
			return true;
		};
		FImage Map;
		if (Read(Colors[Set], Map))
		{
			FMemory::Memcpy(ColorTo, Map.RawData.GetData(), SliceBytes);
		}
		if (Read(Normals[Set], Map))
		{
			for (int64 At = 0; At < SliceBytes; At += 4)
			{
				const uint8 Green = Map.RawData[At + 1];
				DetailTo[At + 1] = NormalsUp[Set] ? static_cast<uint8>(255 - Green) : Green;
				DetailTo[At + 2] = Map.RawData[At + 2];
			}
		}
		if (Read(Roughness[Set], Map))
		{
			for (int64 At = 0; At < SliceBytes; At += 4)
			{
				DetailTo[At] = Map.RawData[At + 2];
			}
		}
		if (Read(Metallic[Set], Map))
		{
			for (int64 At = 0; At < SliceBytes; At += 4)
			{
				DetailTo[At + 3] = Map.RawData[At + 2];
			}
		}
	}
	BcsLivingEditor::FillArray(Folder, ColorName, Side, Slices, Color, true);
	BcsLivingEditor::FillArray(Folder, DetailName, Side, Slices, Detail, false);
	return Broken;
}

bool UBcsLivingWorldEditorLibrary::BuildSurfaceList(const TArray<uint8>& Pixels, int32 Width, int32 Height, const FString& Folder, const FString& Name)
{
	if (Width < 1 || Height < 1 || Pixels.Num() != Width * Height * 4)
	{
		return false;
	}
	UTexture2D* Texture = BcsLivingEditor::FindOrCreate<UTexture2D>(Folder, Name);
	Texture->PreEditChange(nullptr);
	Texture->Source.Init(Width, Height, 1, 1, TSF_BGRA8, Pixels.GetData());
	Texture->SRGB = false;
	Texture->CompressionSettings = TC_VectorDisplacementmap;
	Texture->MipGenSettings = TMGS_NoMipmaps;
	Texture->Filter = TF_Nearest;
	Texture->LODGroup = TEXTUREGROUP_World;
	Texture->NeverStream = true;
	Texture->PostEditChange();
	Texture->MarkPackageDirty();
	return true;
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
