/*
 * LobbyAuthProviders.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "LobbyAuthProviders.h"

#include "LobbyCrypto.h"

#include "../lib/json/JsonNode.h"
#include "../lib/network/NetworkInterface.h"

LobbyAuthDiscourse::LobbyAuthDiscourse(const JsonNode & config, const std::string & callbackUrl)
	: forumUrl(config["url"].String())
	, secret(config["secret"].String())
	, callbackUrl(callbackUrl)
{
	if(forumUrl.empty() || secret.empty())
		throw std::runtime_error("Discourse sign-in requires 'url' and 'secret'");
}

std::string LobbyAuthDiscourse::startUrl(const std::string & state)
{
	std::string payload = "nonce=" + HttpUtils::urlEncode(state) + "&return_sso_url=" + HttpUtils::urlEncode(callbackUrl);
	std::string encodedPayload = LobbyCrypto::base64Encode(payload);
	std::string signature = LobbyCrypto::hmacSha256Hex(secret, encodedPayload);

	return forumUrl + "/session/sso_provider?sso=" + HttpUtils::urlEncode(encodedPayload) + "&sig=" + signature;
}

void LobbyAuthDiscourse::onCallback(const HttpRequest & request, const Callback & done)
{
	auto encodedPayload = request.query.find("sso");
	auto signature = request.query.find("sig");

	if(encodedPayload == request.query.end() || signature == request.query.end())
		return done({"", "", "", "Invalid reply from forum"});

	if(!LobbyCrypto::constantTimeEquals(LobbyCrypto::hmacSha256Hex(secret, encodedPayload->second), signature->second))
		return done({"", "", "", "Invalid signature of reply from forum"});

	auto payload = LobbyCrypto::base64Decode(encodedPayload->second);
	if(!payload)
		return done({"", "", "", "Invalid reply from forum"});

	// payload also has email, name and avatar - they are not needed and are not stored on purpose
	auto fields = HttpUtils::parseQuery(*payload);
	LobbyAuthIdentity identity;
	identity.state = fields["nonce"];
	identity.externalID = fields["external_id"];
	identity.username = fields["username"];

	if(identity.state.empty() || identity.externalID.empty())
		identity.error = "Invalid reply from forum";

	done(identity);
}
