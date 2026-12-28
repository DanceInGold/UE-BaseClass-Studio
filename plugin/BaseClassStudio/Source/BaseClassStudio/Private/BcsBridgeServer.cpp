#include "BcsBridgeServer.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "BcsJson.h"
#include "BcsLog.h"
#include "BcsWorkspaceScan.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Editor.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "INetworkingWebSocket.h"
#include "IWebSocketNetworkingModule.h"
#include "IWebSocketServer.h"
#include "Interfaces/IMainFrameModule.h"
#include "Misc/App.h"
#include "Misc/Base64.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#if WITH_LIVE_CODING
#include "ILiveCodingModule.h"
#endif

namespace
{
	const int32 ProtocolVersion = 1;
	const int32 DefaultPort = 38510;
	const int32 PortAttempts = 20;
	const TCHAR* PluginVersion = TEXT("0.1.0");
	/** Zonen der Weltkarte, relativ zum Projektordner. Muss zu packages/core/src/world/zones.ts passen. */
	const TCHAR* ZonesFileName = TEXT("Content/WorldMap/WorldZones.json");
	const TCHAR* WorldMapDir = TEXT("Content/WorldMap");
	/** So viel gibt world.readMap je Anfrage hoechstens heraus. Muss zu MAX_MAP_READ in packages/core/src/world/streamed-map.ts passen. */
	const int64 MaxMapRead = 4 * 1024 * 1024;
	/** Groesste Nachricht, die der Server annimmt. generate.plan traegt alle Dateien eines Arbeitsstands. */
	const int32 MaxMessageBytes = 64 * 1024 * 1024;
	/** Fruehestens so oft meldet der Server Aenderungen am Workspace. */
	const double WorkspaceEventInterval = 2.0;
	/** So lange nach editor.requestRestart gilt ein Schliessen des Editors als von der App gewollt. */
	const double RestartWindowSeconds = 300.0;

	// Fehlercodes wie in packages/protocol/src/types.ts
	const int32 ErrParse = -32700;
	const int32 ErrInvalidRequest = -32600;
	const int32 ErrMethodNotFound = -32601;
	const int32 ErrInvalidParams = -32602;
	const int32 ErrInternal = -32603;
	const int32 ErrNotAuthenticated = -32001;
	const int32 ErrIncompatibleProtocol = -32002;
	const int32 ErrPlanStale = -32020;
	const int32 ErrPathOutsideProject = -32021;
	const int32 ErrEditorBusy = -32030;

	const TCHAR* ConfigSection = TEXT("BaseClassStudio");
	const TCHAR* ConfigAllowDevOrigins = TEXT("bAllowDevOrigins");

#if !UE_BUILD_SHIPPING
	/** bcs.Studio.Debug 1: jeden Verbindungsversuch mit Origin und Adresse ins Output Log schreiben. */
	TAutoConsoleVariable<int32> CVarStudioDebug(
		TEXT("bcs.Studio.Debug"),
		0,
		TEXT("1: Bridge-Server protokolliert jeden Verbindungsversuch der App (Origin, Adresse, angenommen oder abgelehnt)."),
		ECVF_Default);
#endif

	bool StudioDebug()
	{
#if !UE_BUILD_SHIPPING
		return CVarStudioDebug.GetValueOnGameThread() > 0;
#else
		return false;
#endif
	}

	/** Origins der Desktop-App. Programme ohne Origin duerfen auch hinein, fremde Webseiten nicht. */
	bool IsAppOrigin(const FString& Origin)
	{
		return Origin.IsEmpty()
			|| Origin.Equals(TEXT("tauri://localhost"), ESearchCase::IgnoreCase)
			|| Origin.Equals(TEXT("http://tauri.localhost"), ESearchCase::IgnoreCase)
			|| Origin.Equals(TEXT("https://tauri.localhost"), ESearchCase::IgnoreCase);
	}

	/** Origins des Vite-Servers von "pnpm dev". Nur im Entwicklermodus erlaubt. */
	bool IsDevOrigin(const FString& Origin)
	{
		return Origin.Equals(TEXT("http://localhost:1420"), ESearchCase::IgnoreCase)
			|| Origin.Equals(TEXT("http://127.0.0.1:1420"), ESearchCase::IgnoreCase);
	}

	FString ProjectDir()
	{
		FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
		FPaths::NormalizeDirectoryName(Dir);
		return Dir;
	}

	/** Der Arbeitsstand liegt neben der .uproject und heisst wie das Projekt (FR-P11). */
	FString ProjectFileName()
	{
		return FString(FApp::GetProjectName()) + TEXT(".bcsproj");
	}

	FString ToJsonText(const TSharedRef<FJsonObject>& Object)
	{
		FString Text;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
		FJsonSerializer::Serialize(Object, Writer);
		return Text;
	}
}

FBcsBridgeServer::FBcsBridgeServer() = default;

FBcsBridgeServer::~FBcsBridgeServer()
{
	Stop();
}

bool FBcsBridgeServer::Start()
{
	if (Server.IsValid())
	{
		return true;
	}

	if (GConfig)
	{
		GConfig->GetBool(ConfigSection, ConfigAllowDevOrigins, bAllowDevOrigins, GEditorPerProjectIni);
	}

	// Zwei GUIDs ergeben 64 Hex-Zeichen. Das Token gilt nur fuer diesen Start des Editors.
	Token = (FGuid::NewGuid().ToString(EGuidFormats::Digits) + FGuid::NewGuid().ToString(EGuidFormats::Digits)).ToLower();
	SessionFile = FPaths::Combine(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), TEXT("BaseClassStudio"), TEXT("session.json"));

	IWebSocketNetworkingModule& Networking = FModuleManager::LoadModuleChecked<IWebSocketNetworkingModule>(TEXT("WebSocketNetworking"));
	for (int32 Attempt = 0; Attempt < PortAttempts && !Server.IsValid(); ++Attempt)
	{
		const int32 Candidate = DefaultPort + Attempt;
		TUniquePtr<IWebSocketServer> NewServer = Networking.CreateServer();
		if (!NewServer.IsValid())
		{
			break;
		}
		NewServer->SetFilterConnectionCallback(FWebSocketFilterConnectionCallback::CreateRaw(this, &FBcsBridgeServer::FilterConnection));
		// Nur auf der lokalen Schnittstelle lauschen, nie auf allen.
		if (NewServer->Init(static_cast<uint32>(Candidate), FWebSocketClientConnectedCallBack::CreateRaw(this, &FBcsBridgeServer::OnClientConnected), TEXT("127.0.0.1")))
		{
			Server = MoveTemp(NewServer);
			Port = Candidate;
		}
	}
	if (!Server.IsValid())
	{
		UE_LOG(LogBaseClassStudio, Error, TEXT("Kein freier Port zwischen %d und %d. Der Bridge-Server laeuft nicht."), DefaultPort, DefaultPort + PortAttempts - 1);
		return false;
	}

	WriteSessionFile();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FBcsBridgeServer::Tick), 0.0f);

	// Aenderungen an Assets als workspace.changed weitergeben (FR-W07).
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	FilesLoadedHandle = Registry.OnFilesLoaded().AddRaw(this, &FBcsBridgeServer::MarkWorkspaceDirty);
	AssetAddedHandle = Registry.OnAssetAdded().AddRaw(this, &FBcsBridgeServer::OnAssetChanged);
	AssetRemovedHandle = Registry.OnAssetRemoved().AddRaw(this, &FBcsBridgeServer::OnAssetChanged);
	AssetRenamedHandle = Registry.OnAssetRenamed().AddRaw(this, &FBcsBridgeServer::OnAssetRenamed);

	UE_LOG(LogBaseClassStudio, Log, TEXT("Bridge-Server lauscht auf 127.0.0.1:%d. Sitzungsdatei: %s"), Port, *SessionFile);
	return true;
}

void FBcsBridgeServer::Stop()
{
	if (!Server.IsValid())
	{
		return;
	}

	const TSharedRef<FJsonObject> Closing = MakeShared<FJsonObject>();
	// "restart" nur, wenn die App das Schliessen gerade selbst angefordert hat. Dann startet sie den Editor nach dem Build wieder.
	const bool bRestart = RestartRequestedAt > 0.0 && FPlatformTime::Seconds() - RestartRequestedAt < RestartWindowSeconds;
	Closing->SetBoolField(TEXT("restart"), bRestart);
	Broadcast(TEXT("editor.closing"), Closing);

	if (FAssetRegistryModule* Module = FModuleManager::GetModulePtr<FAssetRegistryModule>(TEXT("AssetRegistry")))
	{
		if (IAssetRegistry* Registry = Module->TryGet())
		{
			Registry->OnFilesLoaded().Remove(FilesLoadedHandle);
			Registry->OnAssetAdded().Remove(AssetAddedHandle);
			Registry->OnAssetRemoved().Remove(AssetRemovedHandle);
			Registry->OnAssetRenamed().Remove(AssetRenamedHandle);
		}
	}
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	TickHandle.Reset();

	// Ein paar Durchlaeufe, damit editor.closing noch hinausgeht. Der Server schreibt nur in seinem Tick.
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		Server->Tick();
	}
	// Erst den Server beenden, dann die Sockets loeschen. libwebsockets ruft beim Beenden fuer jede offene
	// Verbindung noch einmal den Socket auf. Waere er schon geloescht, liest es freigegebenen Speicher.
	Server.Reset();
	for (const TUniquePtr<FClient>& Client : Clients)
	{
		delete Client->Socket;
		Client->Socket = nullptr;
	}
	Clients.Empty();
	CurrentPlan.Reset();

	// Ohne Sitzungsdatei weiss die App, dass kein Editor laeuft.
	IFileManager::Get().Delete(*SessionFile, false, true, true);
	UE_LOG(LogBaseClassStudio, Log, TEXT("Bridge-Server beendet."));
}

void FBcsBridgeServer::SetAllowDevOrigins(const bool bAllow)
{
	bAllowDevOrigins = bAllow;
	if (GConfig)
	{
		GConfig->SetBool(ConfigSection, ConfigAllowDevOrigins, bAllow, GEditorPerProjectIni);
		GConfig->Flush(false, GEditorPerProjectIni);
	}
}

int32 FBcsBridgeServer::NumClients() const
{
	int32 Count = 0;
	for (const TUniquePtr<FClient>& Client : Clients)
	{
		if (Client->bAuthenticated && !Client->bCloseRequested && !Client->bClosedByPeer)
		{
			++Count;
		}
	}
	return Count;
}

bool FBcsBridgeServer::Tick(float DeltaTime)
{
	if (!Server.IsValid())
	{
		return false;
	}
	Server->Tick();

	// Geschlossene Verbindungen erst hier aufraeumen, nicht mitten in einem Rueckruf des Sockets.
	// Geloescht wird ein Socket nur, wenn libwebsockets die Verbindung selbst beendet hat (bClosedByPeer).
	// Solange sie offen ist, haelt libwebsockets einen Zeiger auf den Socket und ruft ihn im naechsten
	// Server->Tick() auf, z. B. um die letzte Fehlerantwort zu schreiben. Ein vorher geloeschter Socket
	// fuehrte genau dort zum Absturz (EXCEPTION_ACCESS_VIOLATION in WebSocketNetworking), etwa wenn die
	// App sich nach einem Neustart des Editors mit dem alten Token meldete.
	// Bei bCloseRequested schickt der Server keine Nachrichten mehr und wartet, bis die App nach der
	// Fehlerantwort trennt. Sie tut das sofort (packages/protocol/src/client.ts).
	for (int32 Index = Clients.Num() - 1; Index >= 0; --Index)
	{
		FClient& Client = *Clients[Index];
		if (Client.bClosedByPeer)
		{
			delete Client.Socket;
			Client.Socket = nullptr;
			Clients.RemoveAt(Index);
		}
	}

	if (bWorkspaceDirty && FPlatformTime::Seconds() - LastWorkspaceEvent >= WorkspaceEventInterval)
	{
		bWorkspaceDirty = false;
		LastWorkspaceEvent = FPlatformTime::Seconds();
		const TSharedRef<FJsonObject> Params = MakeShared<FJsonObject>();
		Params->SetArrayField(TEXT("changed"), TArray<TSharedPtr<FJsonValue>>());
		Broadcast(TEXT("workspace.changed"), Params);
	}

	if (bCloseEditorRequested)
	{
		// Der normale Weg zum Beenden: fragt nach ungespeicherten Aenderungen. Lehnt der Nutzer ab, bleibt der Editor offen.
		bCloseEditorRequested = false;
		FModuleManager::LoadModuleChecked<IMainFrameModule>(TEXT("MainFrame")).RequestCloseEditor();
	}
	return true;
}

EWebsocketConnectionFilterResult FBcsBridgeServer::FilterConnection(FString Origin, FString ClientIP)
{
	if (IsAppOrigin(Origin) || (bAllowDevOrigins && IsDevOrigin(Origin)))
	{
		if (StudioDebug())
		{
			UE_LOG(LogBaseClassStudio, Log, TEXT("Verbindung angenommen: Origin \"%s\", Adresse %s."), *Origin, *ClientIP);
		}
		return EWebsocketConnectionFilterResult::ConnectionAccepted;
	}
	UE_LOG(LogBaseClassStudio, Warning, TEXT("Verbindung von Origin \"%s\" (Adresse %s) abgelehnt."), *Origin, *ClientIP);
	return EWebsocketConnectionFilterResult::ConnectionRefused;
}

void FBcsBridgeServer::OnClientConnected(INetworkingWebSocket* Socket)
{
	if (!Socket)
	{
		return;
	}
	TUniquePtr<FClient> Client = MakeUnique<FClient>();
	Client->Id = FGuid::NewGuid();
	Client->Socket = Socket;
	Socket->SetReceiveCallBack(FWebSocketPacketReceivedCallBack::CreateRaw(this, &FBcsBridgeServer::OnPacket, Client->Id));
	Socket->SetSocketClosedCallBack(FWebSocketInfoCallBack::CreateRaw(this, &FBcsBridgeServer::OnSocketClosed, Client->Id));
	Clients.Add(MoveTemp(Client));
}

void FBcsBridgeServer::OnSocketClosed(FGuid ClientId)
{
	if (FClient* Client = FindClient(ClientId))
	{
		Client->bClosedByPeer = true;
	}
}

FBcsBridgeServer::FClient* FBcsBridgeServer::FindClient(const FGuid& ClientId)
{
	for (const TUniquePtr<FClient>& Client : Clients)
	{
		if (Client->Id == ClientId)
		{
			return Client.Get();
		}
	}
	return nullptr;
}

void FBcsBridgeServer::OnPacket(void* Data, int32 Size, FGuid ClientId)
{
	FClient* Client = FindClient(ClientId);
	if (!Client || Client->bCloseRequested || Client->bClosedByPeer || !Data || Size <= 0)
	{
		return;
	}

	// Grosse Nachrichten koennen in mehreren Teilen ankommen. Sammeln, bis das JSON vollstaendig ist.
	if (Client->Pending.Num() + Size > MaxMessageBytes)
	{
		Client->Pending.Empty();
		SendError(*Client, MakeShared<FJsonValueNull>(), ErrInvalidRequest, TEXT("Nachricht ist zu gro\u00df."));
		Client->bCloseRequested = true;
		return;
	}
	Client->Pending.Append(static_cast<const uint8*>(Data), Size);

	const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Client->Pending.GetData()), Client->Pending.Num());
	const FString Text(FStringView(Converted.Get(), Converted.Length()));

	TSharedPtr<FJsonObject> Message;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
	if (FJsonSerializer::Deserialize(Reader, Message) && Message.IsValid())
	{
		Client->Pending.Empty();
		HandleMessage(*Client, Message.ToSharedRef());
		return;
	}

	// Endet der Text auf "}", ist die Nachricht vollstaendig und einfach kein gueltiges JSON.
	if (Text.TrimEnd().EndsWith(TEXT("}"), ESearchCase::CaseSensitive))
	{
		Client->Pending.Empty();
		SendError(*Client, MakeShared<FJsonValueNull>(), ErrParse, TEXT("Kein g\u00fcltiges JSON."));
	}
}

void FBcsBridgeServer::HandleMessage(FClient& Client, const TSharedRef<FJsonObject>& Message)
{
	const TSharedPtr<FJsonValue> Id = Message->TryGetField(TEXT("id"));
	FString Method;
	const bool bHasId = Id.IsValid() && (Id->Type == EJson::Number || Id->Type == EJson::String);
	if (!bHasId || !Message->TryGetStringField(TEXT("method"), Method))
	{
		SendError(Client, MakeShared<FJsonValueNull>(), ErrInvalidRequest, TEXT("Anfrage ohne id oder Methode."));
		return;
	}

	const TSharedPtr<FJsonObject>* ParamsField = nullptr;
	const TSharedRef<FJsonObject> Params = Message->TryGetObjectField(TEXT("params"), ParamsField) && ParamsField && ParamsField->IsValid()
		? ParamsField->ToSharedRef()
		: MakeShared<FJsonObject>();

	if (!Client.bAuthenticated && Method != TEXT("session.hello"))
	{
		SendError(Client, Id, ErrNotAuthenticated, TEXT("Erst mit session.hello anmelden."));
		Client.bCloseRequested = true;
		return;
	}

	FRpcError Error;
	const TSharedPtr<FJsonObject> Result = Dispatch(Client, Method, Params, Error);
	if (!Result.IsValid())
	{
		SendError(Client, Id, Error.Code, Error.Message);
		if (Error.bCloseConnection)
		{
			Client.bCloseRequested = true;
		}
		return;
	}

	const TSharedRef<FJsonObject> Response = MakeShared<FJsonObject>();
	Response->SetStringField(TEXT("jsonrpc"), TEXT("2.0"));
	Response->SetField(TEXT("id"), Id);
	Response->SetObjectField(TEXT("result"), Result);
	Send(Client, Response);
}

TSharedPtr<FJsonObject> FBcsBridgeServer::Dispatch(FClient& Client, const FString& Method, const TSharedRef<FJsonObject>& Params, FRpcError& OutError)
{
	if (Method == TEXT("session.hello"))
	{
		return HandleHello(Client, Params, OutError);
	}
	if (Method == TEXT("session.ping"))
	{
		const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
		Result->SetNumberField(TEXT("time"), static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp()) * 1000.0);
		return Result;
	}
	if (Method == TEXT("workspace.getSnapshot"))
	{
		return HandleSnapshot();
	}
	if (Method == TEXT("generate.plan"))
	{
		return HandlePlan(Params, OutError);
	}
	if (Method == TEXT("generate.apply"))
	{
		return HandleApply(Params, OutError);
	}
	if (Method == TEXT("editor.requestRestart"))
	{
		return HandleRequestRestart(OutError);
	}
	if (Method == TEXT("editor.liveCoding"))
	{
		return HandleLiveCoding(OutError);
	}
	if (Method == TEXT("project.load"))
	{
		return HandleProjectLoad();
	}
	if (Method == TEXT("project.save"))
	{
		return HandleProjectSave(Params, OutError);
	}
	if (Method == TEXT("world.loadZones"))
	{
		return HandleLoadZones();
	}
	if (Method == TEXT("world.saveZones"))
	{
		return HandleSaveZones(Params, OutError);
	}
	if (Method == TEXT("world.readMap"))
	{
		return HandleReadMap(Params, OutError);
	}
	OutError.Code = ErrMethodNotFound;
	OutError.Message = FString::Printf(TEXT("Unbekannte Methode: %s"), *Method);
	return nullptr;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleHello(FClient& Client, const TSharedRef<FJsonObject>& Params, FRpcError& OutError)
{
	int32 ClientProtocol = 0;
	Params->TryGetNumberField(TEXT("protocolVersion"), ClientProtocol);
	if (ClientProtocol != ProtocolVersion)
	{
		OutError.Code = ErrIncompatibleProtocol;
		OutError.Message = FString::Printf(TEXT("Protokollversion %d passt nicht zu %d. App und Plugin auf denselben Stand bringen."), ClientProtocol, ProtocolVersion);
		OutError.bCloseConnection = true;
		return nullptr;
	}

	FString ClientToken;
	Params->TryGetStringField(TEXT("token"), ClientToken);
	// FString vergleicht mit == ohne Gross- und Kleinschreibung. Beim Token zaehlt jedes Zeichen.
	if (!ClientToken.Equals(Token, ESearchCase::CaseSensitive))
	{
		OutError.Code = ErrNotAuthenticated;
		OutError.Message = TEXT("Token ist falsch. Es wechselt bei jedem Start des Editors.");
		OutError.bCloseConnection = true;
		return nullptr;
	}

	Client.bAuthenticated = true;
	FString AppVersion;
	Params->TryGetStringField(TEXT("appVersion"), AppVersion);
	UE_LOG(LogBaseClassStudio, Log, TEXT("App %s angemeldet."), *AppVersion);

	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetStringField(TEXT("project"), FApp::GetProjectName());
	Result->SetStringField(TEXT("projectDir"), ProjectDir());
	Result->SetStringField(TEXT("engineVersion"), BcsWorkspace::EngineVersion());
	Result->SetArrayField(TEXT("modules"), BcsJson::ToJsonArray(BcsWorkspace::ProjectModules()));
	Result->SetStringField(TEXT("pluginVersion"), PluginVersion);
	Result->SetNumberField(TEXT("protocolVersion"), ProtocolVersion);
	TArray<FString> Capabilities = { FString(TEXT("workspace.fast")), FString(TEXT("generate")), FString(TEXT("restart")), FString(TEXT("project.store")), FString(TEXT("generate.replace")), FString(TEXT("world.zones")), FString(TEXT("world.map")) };
#if WITH_LIVE_CODING
	Capabilities.Add(TEXT("liveCoding"));
#endif
	Result->SetArrayField(TEXT("capabilities"), BcsJson::ToJsonArray(Capabilities));
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleSnapshot()
{
	int32 BlueprintCount = 0;
	const TSharedRef<FJsonObject> Workspace = BcsWorkspace::BuildSnapshot(BlueprintCount);

	// Der tiefe Scan (Component-Baeume, Variablen, Tags) kommt mit Meilenstein 3.
	const TSharedRef<FJsonObject> DeepScan = MakeShared<FJsonObject>();
	DeepScan->SetNumberField(TEXT("done"), 0);
	DeepScan->SetNumberField(TEXT("total"), BlueprintCount);

	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetObjectField(TEXT("workspace"), Workspace);
	Result->SetObjectField(TEXT("deepScan"), DeepScan);
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandlePlan(const TSharedRef<FJsonObject>& Params, FRpcError& OutError)
{
	const TSharedPtr<FJsonObject>* Target = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* FileValues = nullptr;
	FString Module;
	FString Folder;
	if (!Params->TryGetObjectField(TEXT("target"), Target) || !Target || !Target->IsValid()
		|| !(*Target)->TryGetStringField(TEXT("module"), Module)
		|| !(*Target)->TryGetStringField(TEXT("folder"), Folder)
		|| !Params->TryGetArrayField(TEXT("files"), FileValues) || !FileValues)
	{
		OutError.Code = ErrInvalidParams;
		OutError.Message = TEXT("generate.plan braucht target (module, folder) und files.");
		return nullptr;
	}

	TArray<FBcsGeneratedFile> Files;
	Files.Reserve(FileValues->Num());
	for (const TSharedPtr<FJsonValue>& Value : *FileValues)
	{
		const TSharedPtr<FJsonObject>* FileObject = nullptr;
		FBcsGeneratedFile File;
		FString Owner;
		if (!Value.IsValid() || !Value->TryGetObject(FileObject) || !FileObject || !FileObject->IsValid()
			|| !(*FileObject)->TryGetStringField(TEXT("path"), File.Path)
			|| !(*FileObject)->TryGetStringField(TEXT("content"), File.Content)
			|| !(*FileObject)->TryGetStringField(TEXT("owner"), Owner))
		{
			OutError.Code = ErrInvalidParams;
			OutError.Message = TEXT("Jede Datei braucht path, content und owner.");
			return nullptr;
		}
		File.bUserOwned = Owner.Equals(TEXT("user"), ESearchCase::CaseSensitive);
		Files.Add(MoveTemp(File));
	}

	FString HandEdited;
	Params->TryGetStringField(TEXT("handEdited"), HandEdited);
	const bool bOverwriteHandEdited = HandEdited.Equals(TEXT("overwrite"), ESearchCase::CaseSensitive);

	// Vorhandene Klassen, die ersetzt werden (Faehigkeit generate.replace).
	TArray<FBcsReplacement> Replacements;
	const TArray<TSharedPtr<FJsonValue>>* ReplacementValues = nullptr;
	if (Params->TryGetArrayField(TEXT("replacements"), ReplacementValues) && ReplacementValues)
	{
		for (const TSharedPtr<FJsonValue>& Value : *ReplacementValues)
		{
			const TSharedPtr<FJsonObject>* ReplacementObject = nullptr;
			FBcsReplacement Replacement;
			if (!Value.IsValid() || !Value->TryGetObject(ReplacementObject) || !ReplacementObject || !ReplacementObject->IsValid()
				|| !(*ReplacementObject)->TryGetStringField(TEXT("newClass"), Replacement.NewClass)
				|| !(*ReplacementObject)->TryGetStringField(TEXT("newModule"), Replacement.NewModule)
				|| !(*ReplacementObject)->TryGetStringField(TEXT("oldClass"), Replacement.OldClass)
				|| !(*ReplacementObject)->TryGetStringField(TEXT("oldModule"), Replacement.OldModule))
			{
				OutError.Code = ErrInvalidParams;
				OutError.Message = TEXT("Jede Ersetzung braucht newClass, newModule, oldClass und oldModule.");
				return nullptr;
			}
			(*ReplacementObject)->TryGetStringField(TEXT("oldHeader"), Replacement.OldHeader);
			Replacements.Add(MoveTemp(Replacement));
		}
	}

	FBcsPlan Plan;
	FString PlanError;
	const EBcsPlanError Outcome = BcsFilePlan::MakePlan(Module, Folder, MoveTemp(Files), bOverwriteHandEdited, Replacements, BcsWorkspace::ProjectModules(), Plan, PlanError);
	if (Outcome != EBcsPlanError::None)
	{
		OutError.Code = ErrPathOutsideProject;
		OutError.Message = PlanError;
		return nullptr;
	}

	TArray<TSharedPtr<FJsonValue>> Actions;
	for (const FBcsPlanAction& Action : Plan.Actions)
	{
		const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("path"), Action.Path);
		switch (Action.Kind)
		{
		case EBcsPlanKind::CreateFile:
			Json->SetStringField(TEXT("kind"), TEXT("createFile"));
			break;
		case EBcsPlanKind::OverwriteFile:
			Json->SetStringField(TEXT("kind"), TEXT("overwriteFile"));
			Json->SetBoolField(TEXT("handEdited"), Action.bHandEdited);
			break;
		case EBcsPlanKind::SkipFile:
			Json->SetStringField(TEXT("kind"), TEXT("skipFile"));
			Json->SetStringField(TEXT("reason"), Action.Reason);
			break;
		case EBcsPlanKind::RemoveFile:
			Json->SetStringField(TEXT("kind"), TEXT("removeFile"));
			Json->SetStringField(TEXT("backup"), Action.Backup);
			break;
		case EBcsPlanKind::AddRedirect:
			Json->SetStringField(TEXT("kind"), TEXT("addRedirect"));
			Json->SetStringField(TEXT("from"), Action.From);
			Json->SetStringField(TEXT("to"), Action.To);
			break;
		}
		Actions.Add(MakeShared<FJsonValueObject>(Json));
	}

	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetStringField(TEXT("planId"), Plan.PlanId);
	Result->SetStringField(TEXT("targetDir"), Plan.TargetDir);
	Result->SetArrayField(TEXT("actions"), Actions);
	Result->SetBoolField(TEXT("needsFullBuild"), Plan.bNeedsFullBuild);

	UE_LOG(LogBaseClassStudio, Log, TEXT("Plan %s fuer %s: %d Aktionen."), *Plan.PlanId, *Plan.TargetDir, Plan.Actions.Num());
	CurrentPlan = MoveTemp(Plan);
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleApply(const TSharedRef<FJsonObject>& Params, FRpcError& OutError)
{
	FString PlanId;
	Params->TryGetStringField(TEXT("planId"), PlanId);
	if (!CurrentPlan.IsSet() || !CurrentPlan->PlanId.Equals(PlanId, ESearchCase::CaseSensitive))
	{
		OutError.Code = ErrPlanStale;
		OutError.Message = TEXT("Diesen Plan gibt es nicht mehr. Bitte neu planen.");
		return nullptr;
	}

	// Jeder Plan laesst sich genau einmal ausfuehren.
	const FBcsPlan Plan = MoveTemp(CurrentPlan.GetValue());
	CurrentPlan.Reset();

	TArray<FString> Written;
	TArray<FString> Skipped;
	TArray<FString> Removed;
	FString ApplyError;
	const EBcsPlanError Outcome = BcsFilePlan::Apply(Plan, Written, Skipped, Removed, ApplyError);
	if (Outcome != EBcsPlanError::None)
	{
		OutError.Code = Outcome == EBcsPlanError::Stale ? ErrPlanStale : ErrInternal;
		OutError.Message = ApplyError;
		return nullptr;
	}

	UE_LOG(LogBaseClassStudio, Log, TEXT("Plan %s ausgefuehrt: %d geschrieben, %d uebersprungen, %d ersetzt."), *Plan.PlanId, Written.Num(), Skipped.Num(), Removed.Num());
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetArrayField(TEXT("written"), BcsJson::ToJsonArray(Written));
	Result->SetArrayField(TEXT("skipped"), BcsJson::ToJsonArray(Skipped));
	Result->SetArrayField(TEXT("removed"), BcsJson::ToJsonArray(Removed));
	Result->SetBoolField(TEXT("needsFullBuild"), Plan.bNeedsFullBuild);
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleRequestRestart(FRpcError& OutError)
{
	if (GEditor && GEditor->IsPlaySessionInProgress())
	{
		OutError.Code = ErrEditorBusy;
		OutError.Message = TEXT("Im Editor l\u00e4uft gerade ein Spiel (Play in Editor). Bitte erst beenden.");
		return nullptr;
	}
	// Erst antworten, dann im naechsten Tick schliessen.
	bCloseEditorRequested = true;
	RestartRequestedAt = FPlatformTime::Seconds();
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetBoolField(TEXT("accepted"), true);
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleLiveCoding(FRpcError& OutError)
{
#if WITH_LIVE_CODING
	ILiveCodingModule* LiveCoding = FModuleManager::GetModulePtr<ILiveCodingModule>(LIVE_CODING_MODULE_NAME);
	if (LiveCoding != nullptr && !LiveCoding->IsEnabledForSession() && LiveCoding->CanEnableForSession())
	{
		LiveCoding->EnableForSession(true);
	}
	if (LiveCoding == nullptr || !LiveCoding->IsEnabledForSession())
	{
		OutError.Code = ErrEditorBusy;
		OutError.Message = TEXT("Live Coding ist in diesem Editor aus. Einschalten unter Editor Preferences > Live Coding oder den vollen Build nehmen.");
		return nullptr;
	}
	if (LiveCoding->IsCompiling())
	{
		OutError.Code = ErrEditorBusy;
		OutError.Message = TEXT("Live Coding kompiliert gerade schon.");
		return nullptr;
	}
	// Ohne Warten: Live Coding kompiliert im Hintergrund und zeigt das Ergebnis im Editor an.
	UE_LOG(LogBaseClassStudio, Log, TEXT("Live Coding von der App angestossen."));
	LiveCoding->Compile();
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetBoolField(TEXT("started"), true);
	return Result;
#else
	OutError.Code = ErrEditorBusy;
	OutError.Message = TEXT("Live Coding gibt es in diesem Editor nicht (nur unter Windows). Bitte den vollen Build nehmen.");
	return nullptr;
#endif
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleProjectLoad()
{
	const FString Name = ProjectFileName();
	const FString Absolute = FPaths::Combine(ProjectDir(), Name);

	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetStringField(TEXT("path"), Name);
	FString Content;
	if (IFileManager::Get().FileExists(*Absolute) && FFileHelper::LoadFileToString(Content, *Absolute))
	{
		Result->SetStringField(TEXT("content"), Content);
	}
	else
	{
		// Noch kein Arbeitsstand gespeichert.
		Result->SetField(TEXT("content"), MakeShared<FJsonValueNull>());
	}
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleProjectSave(const TSharedRef<FJsonObject>& Params, FRpcError& OutError)
{
	FString Content;
	if (!Params->TryGetStringField(TEXT("content"), Content))
	{
		OutError.Code = ErrInvalidParams;
		OutError.Message = TEXT("project.save braucht content.");
		return nullptr;
	}

	// Nur schreiben, was wirklich ein Arbeitsstand ist. Der Pfad steht fest, die App kann keinen anderen waehlen.
	TSharedPtr<FJsonObject> Parsed;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Content);
	FString Format;
	if (!FJsonSerializer::Deserialize(Reader, Parsed) || !Parsed.IsValid()
		|| !Parsed->TryGetStringField(TEXT("format"), Format)
		|| !Format.Equals(TEXT("bcsproj"), ESearchCase::CaseSensitive))
	{
		OutError.Code = ErrInvalidParams;
		OutError.Message = TEXT("Das ist kein Arbeitsstand von UE BaseClass Studio.");
		return nullptr;
	}

	const FString Name = ProjectFileName();
	const FString Absolute = FPaths::Combine(ProjectDir(), Name);
	if (!FFileHelper::SaveStringToFile(Content, *Absolute, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError.Code = ErrInternal;
		OutError.Message = FString::Printf(TEXT("Datei l\u00e4sst sich nicht schreiben: %s"), *Name);
		return nullptr;
	}

	UE_LOG(LogBaseClassStudio, Log, TEXT("Arbeitsstand gespeichert: %s"), *Absolute);
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetStringField(TEXT("path"), Name);
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleLoadZones()
{
	const FString Folder = FPaths::Combine(ProjectDir(), TEXT("Content"), TEXT("WorldMap"));
	const FString Absolute = FPaths::Combine(ProjectDir(), ZonesFileName);

	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetStringField(TEXT("path"), ZonesFileName);
	FString Content;
	if (IFileManager::Get().FileExists(*Absolute) && FFileHelper::LoadFileToString(Content, *Absolute))
	{
		Result->SetStringField(TEXT("content"), Content);
	}
	else
	{
		// Noch keine Zonen gespeichert.
		Result->SetField(TEXT("content"), MakeShared<FJsonValueNull>());
	}
	TArray<FString> Maps;
	IFileManager::Get().FindFiles(Maps, *FPaths::Combine(Folder, TEXT("*.bcsmap")), true, false);
	Result->SetBoolField(TEXT("map"), Maps.Num() > 0);
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleSaveZones(const TSharedRef<FJsonObject>& Params, FRpcError& OutError)
{
	FString Content;
	if (!Params->TryGetStringField(TEXT("content"), Content))
	{
		OutError.Code = ErrInvalidParams;
		OutError.Message = TEXT("world.saveZones braucht content.");
		return nullptr;
	}

	// Nur schreiben, was wirklich eine Zonendatei ist. Der Pfad steht fest, die App kann keinen anderen waehlen.
	TSharedPtr<FJsonObject> Parsed;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Content);
	FString Format;
	if (!FJsonSerializer::Deserialize(Reader, Parsed) || !Parsed.IsValid()
		|| !Parsed->TryGetStringField(TEXT("format"), Format)
		|| !Format.Equals(TEXT("bcs-zones"), ESearchCase::CaseSensitive))
	{
		OutError.Code = ErrInvalidParams;
		OutError.Message = TEXT("Das ist keine Zonendatei der Weltkarte.");
		return nullptr;
	}

	const FString Absolute = FPaths::Combine(ProjectDir(), ZonesFileName);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Absolute), true);
	if (!FFileHelper::SaveStringToFile(Content, *Absolute, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError.Code = ErrInternal;
		OutError.Message = FString::Printf(TEXT("Datei l\u00e4sst sich nicht schreiben: %s"), ZonesFileName);
		return nullptr;
	}

	UE_LOG(LogBaseClassStudio, Log, TEXT("Zonen gespeichert: %s. Im laufenden Spiel laedt bcs.<Kurzname>.Zone reload sie neu."), *Absolute);
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetStringField(TEXT("path"), ZonesFileName);
	return Result;
}

TSharedPtr<FJsonObject> FBcsBridgeServer::HandleReadMap(const TSharedRef<FJsonObject>& Params, FRpcError& OutError)
{
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Data;

	// Dieselbe Datei wie das Spiel. Der Ordner steht fest, die App kann keinen anderen waehlen.
	const FString Folder = FPaths::Combine(ProjectDir(), WorldMapDir);
	TArray<FString> Maps;
	IFileManager::Get().FindFiles(Maps, *FPaths::Combine(Folder, TEXT("*.bcsmap")), true, false);
	if (Maps.Num() == 0)
	{
		Result->SetNumberField(TEXT("size"), 0);
		Result->SetNumberField(TEXT("modified"), 0);
		Result->SetArrayField(TEXT("data"), Data);
		return Result;
	}
	const FString Absolute = FPaths::Combine(Folder, Maps.Contains(TEXT("World.bcsmap")) ? FString(TEXT("World.bcsmap")) : Maps[0]);

	// Das Spiel darf die Datei gleichzeitig offen haben.
	const TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Absolute, FILEREAD_AllowWrite | FILEREAD_Silent));
	const TArray<TSharedPtr<FJsonValue>>* Ranges = nullptr;
	if (!File.IsValid())
	{
		OutError.Code = ErrInternal;
		OutError.Message = FString::Printf(TEXT("Karte l\u00e4sst sich nicht lesen: %s"), *Absolute);
		return nullptr;
	}
	if (!Params->TryGetArrayField(TEXT("ranges"), Ranges) || !Ranges)
	{
		OutError.Code = ErrInvalidParams;
		OutError.Message = TEXT("world.readMap braucht ranges.");
		return nullptr;
	}

	const int64 FileSize = File->TotalSize();
	int64 Total = 0;
	for (const TSharedPtr<FJsonValue>& Value : *Ranges)
	{
		const TSharedPtr<FJsonObject>* Range = nullptr;
		double At = -1.0;
		double Length = -1.0;
		const bool bValid = Value.IsValid() && Value->TryGetObject(Range) && Range && Range->IsValid()
			&& (*Range)->TryGetNumberField(TEXT("at"), At) && (*Range)->TryGetNumberField(TEXT("length"), Length)
			&& At >= 0.0 && Length >= 0.0 && At + Length <= static_cast<double>(FileSize)
			&& static_cast<double>(Total) + Length <= static_cast<double>(MaxMapRead);
		if (!bValid)
		{
			OutError.Code = ErrInvalidParams;
			OutError.Message = TEXT("Ausschnitt liegt au\u00dferhalb der Karte oder ist zu gro\u00df.");
			return nullptr;
		}
		Total += static_cast<int64>(Length);
		TArray<uint8> Part;
		Part.SetNumUninitialized(static_cast<int32>(Length));
		File->Seek(static_cast<int64>(At));
		File->Serialize(Part.GetData(), Part.Num());
		if (File->IsError())
		{
			OutError.Code = ErrInternal;
			OutError.Message = FString::Printf(TEXT("Karte l\u00e4sst sich nicht lesen: %s"), *Absolute);
			return nullptr;
		}
		Data.Add(MakeShared<FJsonValueString>(FBase64::Encode(Part)));
	}
	Result->SetNumberField(TEXT("size"), static_cast<double>(FileSize));
	Result->SetNumberField(TEXT("modified"), static_cast<double>(IFileManager::Get().GetTimeStamp(*Absolute).ToUnixTimestamp()));
	Result->SetArrayField(TEXT("data"), Data);
	return Result;
}

void FBcsBridgeServer::Send(FClient& Client, const TSharedRef<FJsonObject>& Message)
{
	if (!Client.Socket || Client.bClosedByPeer)
	{
		return;
	}
	const FString Text = ToJsonText(Message);
	const FTCHARToUTF8 Utf8(*Text, Text.Len());
	Client.Socket->Send(reinterpret_cast<const uint8*>(Utf8.Get()), static_cast<uint32>(Utf8.Length()), false);
}

void FBcsBridgeServer::SendError(FClient& Client, const TSharedPtr<FJsonValue>& Id, const int32 Code, const FString& Message)
{
	const TSharedRef<FJsonObject> Error = MakeShared<FJsonObject>();
	Error->SetNumberField(TEXT("code"), Code);
	Error->SetStringField(TEXT("message"), Message);

	const TSharedRef<FJsonObject> Response = MakeShared<FJsonObject>();
	Response->SetStringField(TEXT("jsonrpc"), TEXT("2.0"));
	Response->SetField(TEXT("id"), Id);
	Response->SetObjectField(TEXT("error"), Error);
	Send(Client, Response);
}

void FBcsBridgeServer::Broadcast(const FString& Method, const TSharedRef<FJsonObject>& Params)
{
	const TSharedRef<FJsonObject> Event = MakeShared<FJsonObject>();
	Event->SetStringField(TEXT("jsonrpc"), TEXT("2.0"));
	Event->SetStringField(TEXT("method"), Method);
	Event->SetObjectField(TEXT("params"), Params);
	for (const TUniquePtr<FClient>& Client : Clients)
	{
		if (Client->bAuthenticated && !Client->bCloseRequested)
		{
			Send(*Client, Event);
		}
	}
}

void FBcsBridgeServer::WriteSessionFile() const
{
	const TSharedRef<FJsonObject> Session = MakeShared<FJsonObject>();
	Session->SetNumberField(TEXT("protocolVersion"), ProtocolVersion);
	Session->SetNumberField(TEXT("port"), Port);
	Session->SetStringField(TEXT("token"), Token);
	Session->SetStringField(TEXT("project"), FApp::GetProjectName());
	Session->SetStringField(TEXT("projectDir"), ProjectDir());
	Session->SetNumberField(TEXT("pid"), static_cast<double>(FPlatformProcess::GetCurrentProcessId()));
	Session->SetStringField(TEXT("pluginVersion"), PluginVersion);

	IFileManager::Get().MakeDirectory(*FPaths::GetPath(SessionFile), true);
	if (!FFileHelper::SaveStringToFile(ToJsonText(Session) + TEXT("\n"), *SessionFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogBaseClassStudio, Error, TEXT("Sitzungsdatei laesst sich nicht schreiben: %s"), *SessionFile);
	}
}

void FBcsBridgeServer::MarkWorkspaceDirty()
{
	bWorkspaceDirty = true;
}

void FBcsBridgeServer::OnAssetChanged(const FAssetData& Asset)
{
	bWorkspaceDirty = true;
}

void FBcsBridgeServer::OnAssetRenamed(const FAssetData& Asset, const FString& OldPath)
{
	bWorkspaceDirty = true;
}
