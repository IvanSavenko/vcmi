/*
 * ModInstallTask.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#ifdef ENABLE_LIBCURL

#include "ModInstaller.h"
#include "ModRepositoryLoader.h"

#include <future>

class DownloadQueue;
class ModsStorage;

using TModList = std::vector<TModID>;

/// Downloads mods from repository and installs them, one after another once all downloads are finished.
/// Does not change mod presets. Driven by periodic calls to poll()
class DLL_LINKAGE ModInstallTask final : boost::noncopyable
{
public:
	enum class EPhase
	{
		DOWNLOADING,
		INSTALLING,
		FINISHED
	};

	struct Progress
	{
		EPhase phase = EPhase::DOWNLOADING;
		ModInstaller::EStage stage = ModInstaller::EStage::EXTRACTION; ///< installation phase only
		TModID currentMod; ///< mod being installed, or downloaded mod if there is only one
		uint64_t done = 0; ///< downloaded bytes or extracted files
		uint64_t total = 0;
	};

	/// modsToInstall: root mods known to repository data of provided storage
	ModInstallTask(const ModsStorage & mods, const TModList & modsToInstall, const boost::filesystem::path & downloadsDirectory = ModRepositoryLoader::getDownloadsDirectory(), const ModInstaller & installer = ModInstaller());
	~ModInstallTask();

	void poll();
	/// Aborts downloads. Installation that has already started is finished
	void cancel();

	bool isFinished() const;
	Progress getProgress() const;

	const TModList & getModsToInstall() const;
	const TModList & getInstalledMods() const;
	const TModList & getFailedDownloads() const;
	const std::map<TModID, ModInstaller::Result> & getFailedInstalls() const;
	const std::vector<std::string> & getDownloadErrors() const;
	/// returns true if any download failed because certificate of the server could not be verified
	bool hasCertificateErrors() const;

private:
	void startInstallation();
	void finishInstallation();

	ModInstaller installer;
	TModList modsToInstall;
	std::unique_ptr<DownloadQueue> queue;
	std::future<void> installation;

	mutable std::mutex progressMutex;
	Progress progress;

	std::vector<std::pair<TModID, boost::filesystem::path>> downloadedArchives;
	TModList installedMods;
	TModList failedDownloads;
	std::map<TModID, ModInstaller::Result> failedInstalls;
	std::vector<std::string> downloadErrors;
	bool certificateErrors = false;
};

#endif
