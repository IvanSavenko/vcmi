/*
 * ClientLibraries.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../lib/json/JsonNode.h"

class GameLibrary;
class ModManager;
class ModSnapshot;
class ModsStorage;
class ModRepositoryLoader;

/// Owns mod manager of the client and replaces game library of the client with a library of another mod list
class ClientLibraries : boost::noncopyable
{
	std::unique_ptr<ModManager> modManager;

	/// kept apart from mod manager: for installed mods with available update, repository data replaces local mod.json
	JsonNode repositoryData;
	std::unique_ptr<ModsStorage> repositoryMods;
#ifdef ENABLE_LIBCURL
	std::unique_ptr<ModRepositoryLoader> repositoryLoader;
#endif
	bool automaticRefreshStarted = false;
	bool repositoryRefreshSucceeded = false;

	std::atomic<bool> returnRequested = false;

	std::unique_ptr<GameLibrary> loadedLibrary;
	std::string loadingError;

	void loadLibrary(const ModSnapshot & mods);
	void finishReload(const std::function<void(bool success)> & onFinished);

public:
	explicit ClientLibraries(std::unique_ptr<ModManager> modManager);
	~ClientLibraries();

	ModManager & mods();

	/// Installed mods merged with known repository data, to find mods that can be installed. Main thread
	const ModsStorage & getRepositoryMods();
	void setRepositoryData(const JsonNode & data);

	/// Finds mods installed or removed since the start and replaces mod manager. Main thread, pregame only
	void reloadModManager();

	/// Starts download of mod repositories enabled in launcher settings, unless it is in progress. Main thread
	void refreshRepositories();
	/// Starts refreshRepositories once per run, if automatic refresh is enabled in launcher settings
	void refreshRepositoriesAutomatically();
	bool isRefreshingRepositories() const;
	/// Returns true if repositories were downloaded successfully in this run
	bool hasRefreshedRepositories() const;
	/// Advances repository download. Returns true once, when it has finished. Main thread
	bool pollRepositoryRefresh();

	/// Replaces current library with a library of provided mod list, then calls onFinished on main thread. Pregame only
	void reloadLibrary(const ModSnapshot & mods, const std::function<void(bool success)> & onFinished);

	/// Reloads library of the active preset as reloadLibrary does, unless current library already has its mods. Main thread, pregame only
	void returnToHomeLibrary(const std::function<void(bool success)> & onFinished);

	/// Requests return to library of the active preset once the main menu is the top window again
	void requestReturnToHomeLibrary();
	bool isReturnRequested() const;
};
