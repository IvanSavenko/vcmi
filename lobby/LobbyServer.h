/*
 * LobbyServer.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../lib/json/JsonValidator.h"
#include "../lib/network/NetworkInterface.h"
#include "LobbyDefines.h"
#include "LobbyAuthProviders.h"

class JsonNode;
struct HttpRequest;
struct HttpResponse;

class LobbyDatabase;

class LobbyServer final : public INetworkServerListener, INetworkTimerListener
{
	/// Forwards events of connections that came through TLS reverse proxy, marking them as encrypted
	class EncryptedConnectionsListener final : public INetworkServerListener
	{
		LobbyServer & owner;
	public:
		explicit EncryptedConnectionsListener(LobbyServer & owner);
		void onNewConnection(const NetworkConnectionPtr & connection) override;
		void onDisconnected(const NetworkConnectionPtr & connection, const std::string & errorMessage) override;
		void onPacketReceived(const NetworkConnectionPtr & connection, const std::vector<std::byte> & message) override;
	};

	struct AwaitingProxyState
	{
		std::string accountID;
		std::string roomID;
		NetworkConnectionWeakPtr accountConnection;
		NetworkConnectionWeakPtr roomConnection;
	};

	/// list of connected proxies. All messages received from (key) will be redirected to (value) connection
	std::map<NetworkConnectionPtr, NetworkConnectionPtr> activeProxies;

	/// list of half-established proxies from server that are still waiting for client to connect
	std::vector<AwaitingProxyState> awaitingProxies;

	/// list of logged in accounts (vcmiclient's)
	std::map<NetworkConnectionPtr, std::string> activeAccounts;

	/// list of currently logged in game rooms (vcmiserver's)
	std::map<NetworkConnectionPtr, std::string> activeGameRooms;

	std::unique_ptr<LobbyDatabase> database;
	std::unique_ptr<INetworkHandler> networkHandler;
	std::unique_ptr<INetworkServer> networkServer;
	EncryptedConnectionsListener encryptedConnectionsListener;
	std::unique_ptr<INetworkServer> encryptedNetworkServer;

	/// connections from encryptedNetworkServer
	std::set<NetworkConnectionPtr> encryptedConnections;

	/// sign-in via external provider that was started by client and is not finished yet
	struct PendingAuth
	{
		NetworkConnectionWeakPtr connection;
		std::string provider;
		std::string linkAccountID; ///< guest account that will be linked to identity, if any
		std::chrono::steady_clock::time_point expiration;
		bool granted = false; ///< user confirmed in browser that this sign-in was requested by them
		bool returnToApp = false; ///< mobile client that can be reopened via vcmi:// link from browser
		std::optional<LobbyAuthIdentity> identity; ///< confirmed identity that still needs display name for new account
	};

	/// Key: random state that identifies sign-in in browser and in provider
	std::map<std::string, PendingAuth> pendingAuths;
	std::map<std::string, std::unique_ptr<ILobbyAuthProvider>> authProviders;
	/// URL under which HTTP server of the lobby is reachable from the internet
	std::string publicUrl;

	void dropExpiredAuths();
	std::string checkNewAccountName(const std::string & displayName) const;
	std::string completeAuth(const std::string & provider, const LobbyAuthIdentity & identity);
	void createAccountForIdentity(const NetworkConnectionPtr & connection, const PendingAuth & pending, const std::string & displayName);
	void issueAccessCookie(const NetworkConnectionPtr & connection, const std::string & accountID);
	HttpResponse authPage(const std::string & title, const std::string & message) const;

	/// Validates received and sent messages against lobby protocol schemas
	JsonValidator validator;

	/// removes any "weird" symbols from chat message that might break UI
	std::string sanitizeChatMessage(const std::string & inputString) const;

	bool isAccountNameValid(const std::string & accountName) const;

	/// Revokes cookie of linked account received over plaintext connection, since it may have been intercepted
	bool rejectExposedCookie(const NetworkConnectionPtr & connection, const std::string & accountID, const std::string & accountCookie);

	NetworkConnectionPtr findAccount(const std::string & accountID) const;
	NetworkConnectionPtr findGameRoom(const std::string & gameRoomID) const;

	void onTimer() override;

	void onNewConnection(const NetworkConnectionPtr & connection) override;
	void onDisconnected(const NetworkConnectionPtr & connection, const std::string & errorMessage) override;
	void onPacketReceived(const NetworkConnectionPtr & connection, const std::vector<std::byte> & message) override;

	void sendMessage(const NetworkConnectionPtr & target, const JsonNode & json);

	void broadcastActiveAccounts();
	void broadcastActiveGameRooms();
	void broadcastGameRoomDescription(const std::string & gameRoomID);

	JsonNode prepareActiveGameRooms();

	/// Attempts to load json from incoming byte stream and validate it
	/// Returns parsed json on success or empty json node on failure
	JsonNode parseAndValidateMessage(const std::vector<std::byte> & message);

	void sendChatMessage(const NetworkConnectionPtr & target, const std::string & channelType, const std::string & channelName, const std::string & accountID, const std::string & displayName, const std::string & messageText);
	void sendAccountCreated(const NetworkConnectionPtr & target, const std::string & accountID, const std::string & accountCookie);
	void sendAuthStarted(const NetworkConnectionPtr & target, const std::string & state);
	void sendAuthNameRequired(const NetworkConnectionPtr & target, const std::string & suggestedName, const std::string & reason);
	void sendOperationFailed(const NetworkConnectionPtr & target, const std::string & reason);
	void sendServerLoginSuccess(const NetworkConnectionPtr & target, const std::string & accountCookie);
	void sendClientLoginSuccess(const NetworkConnectionPtr & target, const std::string & accountCookie, const std::string & displayName);
	void sendFullChatHistory(const NetworkConnectionPtr & target, const std::string & channelType, const std::string & channelName, const std::string & channelNameForClient);
	void sendRecentChatHistory(const NetworkConnectionPtr & target, const std::string & channelType, const std::string & channelName);
	void sendChatHistory(const NetworkConnectionPtr & target, const std::string & channelType, const std::string & channelName, const std::vector<LobbyChatMessage> & history);
	void sendAccountJoinsRoom(const NetworkConnectionPtr & target, const std::string & accountID);
	void sendJoinRoomSuccess(const NetworkConnectionPtr & target, const std::string & gameRoomID, bool proxyMode);
	void sendInviteReceived(const NetworkConnectionPtr & target, const std::string & accountID, const std::string & gameRoomID);
	void sendMatchesHistory(const NetworkConnectionPtr & target);

	void receiveClientRegister(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveClientAuthStart(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveClientAuthChooseName(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveClientLogin(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveClientLogout(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveServerLogin(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveClientProxyLogin(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveServerProxyLogin(const NetworkConnectionPtr & connection, const JsonNode & json);

	void receiveSendChatMessage(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveRequestChatHistory(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveActivateGameRoom(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveJoinGameRoom(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveLeaveGameRoom(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveChangeRoomDescription(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveGameStarted(const NetworkConnectionPtr & connection, const JsonNode & json);
	void receiveSendInvite(const NetworkConnectionPtr & connection, const JsonNode & json);

public:
	explicit LobbyServer(const boost::filesystem::path & databasePath);
	~LobbyServer();

	/// port: plaintext connections from clients, encryptedPort: localhost-only connections from TLS reverse proxy
	void start(uint16_t port, uint16_t encryptedPort);
	void run();

	/// config: "publicUrl" of HTTP server and "providers" - map of provider ID to its configuration
	void loadAuthConfig(const JsonNode & config);
	/// Handles /auth/ pages, visited by browser during sign-in
	HttpResponse onAuthHttpRequest(const HttpRequest & request);

	LobbyDatabase * getDatabase() const;
	INetworkHandler & getNetworkHandler();
};
