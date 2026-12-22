/*
 * LobbyServerAuth.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "LobbyServer.h"

#include "EmbeddedWebAssets.h"
#include "LobbyCrypto.h"
#include "LobbyDatabase.h"

#include "../lib/json/JsonNode.h"
#include "../lib/network/NetworkInterface.h"

#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

static constexpr auto authTimeout = std::chrono::minutes(10);
static constexpr size_t maxPendingAuths = 1000;

/// vcmi:// scheme is registered only by mobile clients, which request this link when opening sign-in page
static const std::string returnToAppHtml = R"(<p><a class="return" href="vcmi://lobby-auth">Return to VCMI</a></p><script>setTimeout(function() { window.location = "vcmi://lobby-auth"; }, 500);</script>)";

static std::string escapeHtml(const std::string & text)
{
	std::string result;
	for(char c : text)
	{
		switch(c)
		{
			case '&': result += "&amp;"; break;
			case '<': result += "&lt;"; break;
			case '>': result += "&gt;"; break;
			case '"': result += "&quot;"; break;
			case '\'': result += "&#39;"; break;
			default: result += c;
		}
	}
	return result;
}

void LobbyServer::loadAuthConfig(const JsonNode & config)
{
	publicUrl = config["publicUrl"].String();

	for(const auto & [providerID, providerConfig] : config["providers"].Struct())
	{
		std::string callbackUrl = publicUrl + "/auth/callback/" + providerID;

		if(providerID == "forum")
			authProviders[providerID] = std::make_unique<LobbyAuthDiscourse>(providerConfig, callbackUrl);
		else
			throw std::runtime_error("Unknown sign-in provider: " + providerID);

		logGlobal->info("Sign-in via %s enabled", providerID);
	}
}

void LobbyServer::sendAuthStarted(const NetworkConnectionPtr & target, const std::string & state)
{
	JsonNode reply;
	reply["type"].String() = "authStarted";
	reply["state"].String() = state;
	sendMessage(target, reply);
}

void LobbyServer::sendAuthNameRequired(const NetworkConnectionPtr & target, const std::string & suggestedName, const std::string & reason)
{
	JsonNode reply;
	reply["type"].String() = "authNameRequired";
	reply["suggestedName"].String() = suggestedName;
	reply["reason"].String() = reason;
	sendMessage(target, reply);
}

void LobbyServer::dropExpiredAuths()
{
	auto now = std::chrono::steady_clock::now();
	vstd::erase_if(pendingAuths, [now](const auto & entry)
	{
		return entry.second.expiration < now || entry.second.connection.expired();
	});
}

std::string LobbyServer::checkNewAccountName(const std::string & displayName) const
{
	if(!isAccountNameValid(displayName))
		return "Illegal account name";

	if(database->isAccountNameExists(displayName))
		return "Account name already in use";

	return {};
}

void LobbyServer::issueAccessCookie(const NetworkConnectionPtr & connection, const std::string & accountID)
{
	std::string accountCookie = boost::uuids::to_string(boost::uuids::random_generator()());
	database->insertAccessCookie(accountID, accountCookie);
	sendAccountCreated(connection, accountID, accountCookie);
}

void LobbyServer::createAccountForIdentity(const NetworkConnectionPtr & connection, const PendingAuth & pending, const std::string & displayName)
{
	const auto & identity = *pending.identity;

	// same identity may have finished sign-in on another device while this one was choosing name
	std::string accountID = database->getIdentityAccount(pending.provider, identity.externalID);

	if(accountID.empty())
	{
		accountID = boost::uuids::to_string(boost::uuids::random_generator()());
		database->insertAccount(accountID, displayName);
		database->insertIdentity(pending.provider, identity.externalID, accountID);
		logGlobal->info("Created account %s for %s identity %s", accountID, pending.provider, identity.externalID);
	}

	issueAccessCookie(connection, accountID);
}

void LobbyServer::receiveClientAuthStart(const NetworkConnectionPtr & connection, const JsonNode & json)
{
	std::string provider = json["provider"].String();
	std::string linkAccountID = json["linkAccountID"].String();

	// cookie of linked account must never travel in cleartext
	if(!encryptedConnections.count(connection))
		return sendOperationFailed(connection, "Sign-in with account requires encrypted connection");

	if(!authProviders.count(provider))
		return sendOperationFailed(connection, "Sign-in with this account type is not available");

	if(!linkAccountID.empty())
	{
		if(database->getAccountCookieStatus(linkAccountID, json["linkAccountCookie"].String()) == LobbyCookieStatus::INVALID)
			return sendOperationFailed(connection, "Authentication failure");

		if(!database->getAccountProvider(linkAccountID).empty())
			return sendOperationFailed(connection, "Account is already linked");
	}

	dropExpiredAuths();
	vstd::erase_if(pendingAuths, [&connection](const auto & entry) { return entry.second.connection.lock() == connection; });

	if(pendingAuths.size() >= maxPendingAuths)
		return sendOperationFailed(connection, "Too many sign-in attempts in progress, please try again later");

	std::string state = LobbyCrypto::randomHex(16);

	PendingAuth pending;
	pending.connection = connection;
	pending.provider = provider;
	pending.linkAccountID = linkAccountID;
	pending.expiration = std::chrono::steady_clock::now() + authTimeout;
	pendingAuths[state] = pending;

	logGlobal->info("Sign-in via %s started from %s", provider, connection->getRemoteAddress());
	sendAuthStarted(connection, state);
}

void LobbyServer::receiveClientAuthChooseName(const NetworkConnectionPtr & connection, const JsonNode & json)
{
	std::string displayName = json["displayName"].String();

	auto it = std::find_if(pendingAuths.begin(), pendingAuths.end(), [&connection](const auto & entry)
	{
		return entry.second.connection.lock() == connection && entry.second.identity.has_value();
	});

	if(it == pendingAuths.end())
		return sendOperationFailed(connection, "Sign-in has expired, please try again");

	std::string reason = checkNewAccountName(displayName);
	if(!reason.empty())
		return sendAuthNameRequired(connection, displayName, reason);

	PendingAuth pending = it->second;
	pendingAuths.erase(it);
	createAccountForIdentity(connection, pending, displayName);
}

std::string LobbyServer::completeAuth(const std::string & provider, const LobbyAuthIdentity & identity)
{
	static const std::string expiredMessage = "This sign-in request has expired or was already used. Please start sign-in again from VCMI.";

	// reply that failed verification can not be trusted to identify sign-in
	if(identity.state.empty())
		return escapeHtml(identity.error);

	auto it = pendingAuths.find(identity.state);
	if(it == pendingAuths.end() || it->second.provider != provider || !it->second.granted || it->second.expiration < std::chrono::steady_clock::now())
		return expiredMessage;

	auto connection = it->second.connection.lock();
	if(!connection)
	{
		pendingAuths.erase(it);
		return expiredMessage;
	}

	const std::string returnLink = it->second.returnToApp ? returnToAppHtml : "";

	if(!identity.error.empty())
	{
		pendingAuths.erase(it);
		sendOperationFailed(connection, identity.error);
		return escapeHtml(identity.error) + returnLink;
	}

	std::string linkAccountID = it->second.linkAccountID;
	std::string accountID = database->getIdentityAccount(provider, identity.externalID);

	if(!accountID.empty())
	{
		pendingAuths.erase(it);
		std::string displayName = database->getAccountDisplayName(accountID);

		if(!linkAccountID.empty() && linkAccountID != accountID)
		{
			std::string error = "This account is already linked to lobby account " + displayName;
			sendOperationFailed(connection, error);
			return escapeHtml(error) + returnLink;
		}

		issueAccessCookie(connection, accountID);
		return "Signed in as " + escapeHtml(displayName) + ". You can now return to VCMI." + returnLink;
	}

	if(!linkAccountID.empty())
	{
		pendingAuths.erase(it);
		database->insertIdentity(provider, identity.externalID, linkAccountID);
		// cookies of guest account may have been sent in cleartext by older clients
		database->deleteAccountCookies(linkAccountID);
		logGlobal->info("Linked account %s to %s identity %s", linkAccountID, provider, identity.externalID);

		issueAccessCookie(connection, linkAccountID);
		return "Lobby account " + escapeHtml(database->getAccountDisplayName(linkAccountID)) + " is now linked. You can now return to VCMI." + returnLink;
	}

	it->second.identity = identity;
	it->second.expiration = std::chrono::steady_clock::now() + authTimeout;

	std::string reason = checkNewAccountName(identity.username);
	if(!reason.empty())
	{
		sendAuthNameRequired(connection, identity.username, reason);
		return "Please return to VCMI and choose your name in the lobby." + returnLink;
	}

	PendingAuth pending = it->second;
	pendingAuths.erase(it);
	createAccountForIdentity(connection, pending, identity.username);
	return "Signed in as " + escapeHtml(identity.username) + ". You can now return to VCMI." + returnLink;
}

HttpResponse LobbyServer::authPage(const std::string & title, const std::string & message) const
{
	std::string page = EmbeddedFiles::AUTHRESULT_CONTENT;
	boost::replace_all(page, "{{TITLE}}", escapeHtml(title));
	boost::replace_all(page, "{{MESSAGE}}", message);

	HttpResponse response{200, page, "text/html; charset=utf-8"};
	response.headers["Cache-Control"] = "no-store";
	response.headers["X-Frame-Options"] = "DENY";
	response.headers["Content-Security-Policy"] = "frame-ancestors 'none'";
	return response;
}

HttpResponse LobbyServer::onAuthHttpRequest(const HttpRequest & request)
{
	static const std::string expiredMessage = "This sign-in request has expired or was already used. Please start sign-in again from VCMI.";

	if(request.path == "/auth/start" && request.method == "GET")
	{
		auto stateIt = request.query.find("state");
		if(stateIt == request.query.end() || !pendingAuths.count(stateIt->second))
			return authPage("Sign-in failed", expiredMessage);

		auto returnIt = request.query.find("return");
		if(returnIt != request.query.end() && returnIt->second == "1")
			pendingAuths.at(stateIt->second).returnToApp = true;

		// state is used as-is in the page - only states created by lobby reach this point
		HttpResponse response = authPage("", "");
		response.body = EmbeddedFiles::AUTHSTART_CONTENT;
		boost::replace_all(response.body, "{{STATE}}", stateIt->second);
		return response;
	}

	if((request.path == "/auth/grant" || request.path == "/auth/cancel") && request.method == "POST")
	{
		// page of another site could submit this form on behalf of user, skipping the warning
		auto origin = request.headers.find("origin");
		if(origin == request.headers.end() || origin->second != publicUrl)
			return authPage("Sign-in failed", "Request did not come from sign-in page.");

		auto stateIt = request.form.find("state");
		auto it = stateIt == request.form.end() ? pendingAuths.end() : pendingAuths.find(stateIt->second);
		if(it == pendingAuths.end() || it->second.expiration < std::chrono::steady_clock::now())
			return authPage("Sign-in failed", expiredMessage);

		if(request.path == "/auth/cancel")
		{
			auto connection = it->second.connection.lock();
			pendingAuths.erase(it);
			if(connection)
				sendOperationFailed(connection, "Sign-in was cancelled");
			return authPage("Sign-in cancelled", "Access to your account was not granted. You can close this page.");
		}

		it->second.granted = true;
		HttpResponse response = authPage("", "");
		response.status = 303;
		response.body.clear();
		response.headers["Location"] = authProviders.at(it->second.provider)->startUrl(it->first);
		return response;
	}

	static const std::string callbackPrefix = "/auth/callback/";
	if(boost::starts_with(request.path, callbackPrefix) && request.method == "GET")
	{
		std::string provider = request.path.substr(callbackPrefix.size());
		if(!authProviders.count(provider))
			return authPage("Sign-in failed", "Unknown account type.");

		// providers that need to contact their server complete sign-in after page has been sent
		auto result = std::make_shared<std::optional<std::string>>();
		authProviders.at(provider)->onCallback(request, [this, result, provider](const LobbyAuthIdentity & identity)
		{
			*result = completeAuth(provider, identity);
		});

		return authPage("VCMI Lobby", result->value_or("Finishing sign-in. You can now return to VCMI."));
	}

	return {404, R"({ "error": "Not Found", "message": "The requested endpoint does not exist" })"};
}
