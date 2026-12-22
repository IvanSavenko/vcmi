/*
 * LobbyAuthProviders.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

struct HttpRequest;
class JsonNode;

/// Result of sign-in via external provider
struct LobbyAuthIdentity
{
	std::string state; ///< identifies pending sign-in that this identity belongs to
	std::string externalID; ///< stable ID of user in provider, never changes on rename
	std::string username; ///< suggested lobby name
	std::string error; ///< set if sign-in failed, other fields may be empty
};

/// External service that confirms identity of lobby users, such as forum
class ILobbyAuthProvider
{
public:
	using Callback = std::function<void(const LobbyAuthIdentity &)>;

	virtual ~ILobbyAuthProvider() = default;

	/// URL of provider sign-in page that browser should be redirected to
	virtual std::string startUrl(const std::string & state) = 0;

	/// Handles redirect of browser back from provider. Calls done either before returning or later
	virtual void onCallback(const HttpRequest & request, const Callback & done) = 0;
};

/// Sign-in via Discourse forum acting as DiscourseConnect provider
class LobbyAuthDiscourse final : public ILobbyAuthProvider
{
	std::string forumUrl;
	std::string secret;
	std::string callbackUrl;

public:
	/// config: "url" of the forum and DiscourseConnect provider "secret"; callbackUrl: where forum returns browser to
	LobbyAuthDiscourse(const JsonNode & config, const std::string & callbackUrl);

	std::string startUrl(const std::string & state) override;
	void onCallback(const HttpRequest & request, const Callback & done) override;
};
