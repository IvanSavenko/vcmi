/*
 * ModInstallTask.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "ModInstallTask.h"

#ifdef ENABLE_LIBCURL

#include "ModDescription.h"
#include "ModManager.h"

#include "../network/DownloadQueue.h"
#include "../texts/TextOperations.h"

namespace fs = boost::filesystem;

ModInstallTask::ModInstallTask(const ModManager & mods, const TModList & modsToInstall, const fs::path & downloadsDirectory, const ModInstaller & installer)
	: installer(installer)
	, modsToInstall(modsToInstall)
	, queue(std::make_unique<DownloadQueue>(downloadsDirectory))
{
	boost::system::error_code error;
	fs::create_directories(downloadsDirectory, error);

	if(modsToInstall.size() == 1)
		progress.currentMod = modsToInstall.front();

	for(const auto & modID : modsToInstall)
	{
		const auto & mod = mods.getModDescription(modID);
		const std::string & url = mod.getRepositoryValue("download").String();

		// archive name is derived from mod ID
		if(url.empty() || !ModInstaller::isValidModID(modID))
		{
			failedDownloads.push_back(modID);
			downloadErrors.push_back("No download available for mod " + modID);
			continue;
		}

		const auto sizeBytes = static_cast<uint64_t>(mod.getRepositoryValue("downloadSize").Float() * 1024 * 1024);
		queue->enqueue(url, modID + ".zip", sizeBytes);
	}
}

ModInstallTask::~ModInstallTask() = default;

void ModInstallTask::poll()
{
	if(queue)
	{
		queue->poll();

		std::scoped_lock lock(progressMutex);
		progress.done = queue->getReceivedBytes();
		progress.total = queue->getTotalBytes();
	}

	if(queue && queue->isFinished())
		startInstallation();

	if(installation.valid() && installation.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
		finishInstallation();
}

void ModInstallTask::startInstallation()
{
	certificateErrors = queue->hasCertificateErrors();
	downloadErrors.insert(downloadErrors.end(), queue->getErrors().begin(), queue->getErrors().end());

	for(const auto & file : queue->getFailedFiles())
		failedDownloads.push_back(TextOperations::filesystemPathToUtf8(file.stem()));
	for(const auto & file : queue->getSavedFiles())
		downloadedArchives.emplace_back(TextOperations::filesystemPathToUtf8(file.stem()), file);
	queue.reset();

	{
		std::scoped_lock lock(progressMutex);
		progress.phase = EPhase::INSTALLING;
		progress.done = 0;
		progress.total = 0;
	}

	installation = std::async(std::launch::async, [this]()
	{
		for(const auto & [modID, archive] : downloadedArchives)
		{
			{
				std::scoped_lock lock(progressMutex);
				progress.currentMod = modID;
			}

			const auto result = installer.installMod(modID, archive, [this](ModInstaller::EStage stage, size_t done, size_t total)
			{
				std::scoped_lock lock(progressMutex);
				progress.stage = stage;
				progress.done = done;
				progress.total = total;
			});

			if(result.error == ModInstaller::EError::NONE)
				installedMods.push_back(modID);
			else
				failedInstalls[modID] = result;

			boost::system::error_code error;
			fs::remove(archive, error);
		}
	});
}

void ModInstallTask::finishInstallation()
{
	installation.get();
	std::scoped_lock lock(progressMutex);
	progress.phase = EPhase::FINISHED;
}

void ModInstallTask::cancel()
{
	if(!queue)
		return;

	queue->cancel();
	queue.reset();
	failedDownloads = modsToInstall;

	std::scoped_lock lock(progressMutex);
	progress.phase = EPhase::FINISHED;
}

bool ModInstallTask::isFinished() const
{
	std::scoped_lock lock(progressMutex);
	return progress.phase == EPhase::FINISHED;
}

ModInstallTask::Progress ModInstallTask::getProgress() const
{
	std::scoped_lock lock(progressMutex);
	return progress;
}

const TModList & ModInstallTask::getModsToInstall() const
{
	return modsToInstall;
}

const TModList & ModInstallTask::getInstalledMods() const
{
	return installedMods;
}

const TModList & ModInstallTask::getFailedDownloads() const
{
	return failedDownloads;
}

const std::map<TModID, ModInstaller::Result> & ModInstallTask::getFailedInstalls() const
{
	return failedInstalls;
}

const std::vector<std::string> & ModInstallTask::getDownloadErrors() const
{
	return downloadErrors;
}

bool ModInstallTask::hasCertificateErrors() const
{
	return certificateErrors;
}

#endif
