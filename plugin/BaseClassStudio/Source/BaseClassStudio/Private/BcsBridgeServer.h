#pragma once

#include "BcsFilePlan.h"
#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "WebSocketNetworkingDelegates.h"

class FJsonObject;
class FJsonValue;
class INetworkingWebSocket;
class IWebSocketServer;
struct FAssetData;

/**
 * Bridge-Server des Plugins: JSON-RPC 2.0 ueber WebSocket, nur auf 127.0.0.1 (NFR-07).
 * Protokoll: docs/08-protokoll-app-plugin.md, Schema: packages/protocol/schema/protocol.schema.json.
 * Referenz fuer das Verhalten ist das Mock-Plugin (packages/mock-plugin).
 */
class FBcsBridgeServer
{
public:
	FBcsBridgeServer();
	~FBcsBridgeServer();

	/** Sucht einen freien Port ab 38510, startet den Server und schreibt die session.json. */
	bool Start();
	void Stop();

	bool IsRunning() const { return Server.IsValid(); }
	int32 GetPort() const { return Port; }
	const FString& GetToken() const { return Token; }
	const FString& GetSessionFile() const { return SessionFile; }
	/** Anzahl angemeldeter Apps. */
	int32 NumClients() const;

	/**
	 * Entwicklermodus: laesst zusaetzlich die App im Browser zu (pnpm dev auf Port 1420).
	 * Die fertige Desktop-App braucht das nicht. Das Token ist in beiden Faellen noetig.
	 */
	bool AllowsDevOrigins() const { return bAllowDevOrigins; }
	void SetAllowDevOrigins(bool bAllow);

private:
	struct FClient
	{
		FGuid Id;
		INetworkingWebSocket* Socket = nullptr;
		bool bAuthenticated = false;
		/**
		 * Der Server nimmt nichts mehr an und schickt nichts mehr, die letzte Antwort geht noch hinaus.
		 * Der Socket bleibt bestehen, bis die App trennt (bClosedByPeer), weil libwebsockets ihn bis dahin benutzt.
		 */
		bool bCloseRequested = false;
		bool bClosedByPeer = false;
		/** Bytes einer Nachricht, die in mehreren Teilen ankommt. */
		TArray<uint8> Pending;
	};

	struct FRpcError
	{
		int32 Code = 0;
		FString Message;
		bool bCloseConnection = false;
	};

	bool Tick(float DeltaTime);

	EWebsocketConnectionFilterResult FilterConnection(FString Origin, FString ClientIP);
	void OnClientConnected(INetworkingWebSocket* Socket);
	void OnPacket(void* Data, int32 Size, FGuid ClientId);
	void OnSocketClosed(FGuid ClientId);

	void HandleMessage(FClient& Client, const TSharedRef<FJsonObject>& Message);
	TSharedPtr<FJsonObject> Dispatch(FClient& Client, const FString& Method, const TSharedRef<FJsonObject>& Params, FRpcError& OutError);

	TSharedPtr<FJsonObject> HandleHello(FClient& Client, const TSharedRef<FJsonObject>& Params, FRpcError& OutError);
	TSharedPtr<FJsonObject> HandleSnapshot();
	TSharedPtr<FJsonObject> HandlePlan(const TSharedRef<FJsonObject>& Params, FRpcError& OutError);
	TSharedPtr<FJsonObject> HandleApply(const TSharedRef<FJsonObject>& Params, FRpcError& OutError);
	TSharedPtr<FJsonObject> HandleRequestRestart(FRpcError& OutError);
	TSharedPtr<FJsonObject> HandleLiveCoding(FRpcError& OutError);
	TSharedPtr<FJsonObject> HandleProjectLoad();
	TSharedPtr<FJsonObject> HandleProjectSave(const TSharedRef<FJsonObject>& Params, FRpcError& OutError);
	TSharedPtr<FJsonObject> HandleLoadZones();
	TSharedPtr<FJsonObject> HandleSaveZones(const TSharedRef<FJsonObject>& Params, FRpcError& OutError);
	TSharedPtr<FJsonObject> HandleReadMap(const TSharedRef<FJsonObject>& Params, FRpcError& OutError);

	void Send(FClient& Client, const TSharedRef<FJsonObject>& Message);
	void SendError(FClient& Client, const TSharedPtr<FJsonValue>& Id, int32 Code, const FString& Message);
	void Broadcast(const FString& Method, const TSharedRef<FJsonObject>& Params);

	FClient* FindClient(const FGuid& ClientId);
	void WriteSessionFile() const;
	void MarkWorkspaceDirty();
	void OnAssetChanged(const FAssetData& Asset);
	void OnAssetRenamed(const FAssetData& Asset, const FString& OldPath);

	TUniquePtr<IWebSocketServer> Server;
	TArray<TUniquePtr<FClient>> Clients;
	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle FilesLoadedHandle;
	FDelegateHandle AssetAddedHandle;
	FDelegateHandle AssetRemovedHandle;
	FDelegateHandle AssetRenamedHandle;

	int32 Port = 0;
	FString Token;
	FString SessionFile;

	/** Es gilt immer nur der juengste Plan, und jeder genau einmal. */
	TOptional<FBcsPlan> CurrentPlan;

	bool bAllowDevOrigins = false;
	bool bWorkspaceDirty = false;
	double LastWorkspaceEvent = 0.0;
	bool bCloseEditorRequested = false;
	double RestartRequestedAt = 0.0;
};
