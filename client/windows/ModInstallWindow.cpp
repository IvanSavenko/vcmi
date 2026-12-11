/*
 * ModInstallWindow.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "ModInstallWindow.h"

#include "InfoWindows.h"

#include "../ClientLibraries.h"
#include "../GameEngine.h"
#include "../GameInstance.h"
#include "../gui/Shortcut.h"
#include "../gui/WindowHandler.h"
#include "../widgets/Buttons.h"
#include "../widgets/GraphicalPrimitiveCanvas.h"
#include "../widgets/Images.h"
#include "../widgets/TextControls.h"

#include "../../lib/modding/ModDescription.h"
#include "../../lib/modding/ModInstallTask.h"
#include "../../lib/modding/ModManager.h"
#include "../../lib/texts/MetaString.h"

static constexpr int PROGRESS_WIDTH = 260;

ModInstallWindow::ModInstallWindow(const TModList & missingMods, std::function<void(bool success)> onFinished)
	: CWindowObject(BORDERED)
	, missingMods(missingMods)
	, onFinished(std::move(onFinished))
{
	OBJECT_CONSTRUCTION;
	pos.w = 300;
	pos.h = 150;

	background = std::make_shared<FilledTexturePlayerColored>(Rect(0, 0, pos.w, pos.h));
	background->setPlayerColor(PlayerColor(1));
	labelTitle = std::make_shared<CLabel>(pos.w / 2, 20, FONT_BIG, ETextAlignment::CENTER, Colors::YELLOW, MetaString::createFromTextID("vcmi.client.modInstall.title").toString(&GAME->translator()));
	labelStatus = std::make_shared<CLabel>(pos.w / 2, 55, FONT_SMALL, ETextAlignment::CENTER, Colors::WHITE, "", PROGRESS_WIDTH);
	progressBackground = std::make_shared<TransparentFilledRectangle>(Rect(20, 72, PROGRESS_WIDTH, 16), ColorRGBA(0, 0, 0, 128), ColorRGBA(64, 80, 128, 255), 1);
	buttonCancel = std::make_shared<CButton>(Point((pos.w - 64) / 2, 100), AnimationPath::builtin("MuBcanc"), CButton::tooltip(), [this](){ onCancel(); }, EShortcut::GLOBAL_CANCEL);

	addUsedEvents(TIME);
	center();
}

ModInstallWindow::~ModInstallWindow() = default;

std::string ModInstallWindow::getModNames(const TModList & mods)
{
	const auto & storage = GAME->libraries().getRepositoryMods();
	const auto allMods = storage.getAllMods();

	std::vector<std::string> names;
	for(const auto & modID : mods)
		names.push_back(vstd::contains(allMods, modID) ? storage.getMod(modID).getName() : modID);
	return boost::join(names, "\n");
}

void ModInstallWindow::setProgress(const std::string & status, uint64_t done, uint64_t total)
{
	OBJECT_CONSTRUCTION;
	labelStatus->setText(status);

	const int width = total == 0 ? 0 : static_cast<int>(PROGRESS_WIDTH * std::min(done, total) / total);
	progressFill.reset();
	if(width > 2)
		progressFill = std::make_shared<TransparentFilledRectangle>(Rect(21, 73, width - 2, 14), ColorRGBA(200, 160, 60, 255));
	redraw();
}

void ModInstallWindow::onCancel()
{
#ifdef ENABLE_LIBCURL
	if(task)
	{
		// installation that has started is finished, its result is reported as usual
		cancelled = true;
		task->cancel();
		return;
	}
#endif
	// repository download continues in background and is used later
	finish(false, {});
}

void ModInstallWindow::tick(uint32_t msPassed)
{
	// only top window can be closed
	if(!ENGINE->windows().isTopWindow(this))
		return;

#ifdef ENABLE_LIBCURL
	if(task)
	{
		task->poll();
		const auto progress = task->getProgress();

		if(progress.phase == ModInstallTask::EPhase::DOWNLOADING)
		{
			MetaString status = MetaString::createFromTextID("vcmi.client.modInstall.downloading");
			status.replaceNumber(progress.done / (1024 * 1024));
			status.replaceNumber(progress.total / (1024 * 1024));
			setProgress(status.toString(&GAME->translator()), progress.done, progress.total);
		}
		else if(progress.phase == ModInstallTask::EPhase::INSTALLING)
		{
			buttonCancel->block(true);
			MetaString status = MetaString::createFromTextID("vcmi.client.modInstall.installing");
			status.replaceRawString(getModNames({progress.currentMod}));
			setProgress(status.toString(&GAME->translator()), progress.done, progress.total);
		}
		else
			finishInstallation();
		return;
	}

	auto & libraries = GAME->libraries();
	if(libraries.isRefreshingRepositories())
	{
		setProgress(MetaString::createFromTextID("vcmi.client.modInstall.repository").toString(&GAME->translator()), 0, 0);
		return;
	}

	// a failed automatic refresh is retried once by request of the player
	if(!libraries.hasRefreshedRepositories() && !refreshStarted)
	{
		refreshStarted = true;
		libraries.refreshRepositories();
		return;
	}

	startInstallation();
#else
	finish(false, {});
#endif
}

void ModInstallWindow::startInstallation()
{
#ifdef ENABLE_LIBCURL
	const auto & storage = GAME->libraries().getRepositoryMods();
	const auto modsToDownload = storage.findModsToDownload(missingMods);

	if(!modsToDownload)
	{
		MetaString error = MetaString::createFromTextID("vcmi.client.modInstall.unavailable");
		error.replaceRawString(getModNames(missingMods));
		finish(false, error.toString(&GAME->translator()));
		return;
	}

	if(modsToDownload->empty())
	{
		finish(true, {});
		return;
	}

	task = std::make_unique<ModInstallTask>(storage, *modsToDownload);
#endif
}

void ModInstallWindow::finishInstallation()
{
#ifdef ENABLE_LIBCURL
	GAME->libraries().reloadModManager();

	for(const auto & [modID, result] : task->getFailedInstalls())
		logGlobal->error("Failed to install mod %s: error %d, path '%s'", modID, static_cast<int>(result.error), result.path.string());
	for(const auto & error : task->getDownloadErrors())
		logGlobal->error("Failed to download mod: %s", error);

	TModList failedMods = task->getFailedDownloads();
	for(const auto & failure : task->getFailedInstalls())
		failedMods.push_back(failure.first);

	if(failedMods.empty())
	{
		finish(true, {});
		return;
	}

	if(cancelled)
	{
		finish(false, {});
		return;
	}

	MetaString error;
	if(task->hasCertificateErrors())
		error.appendTextID("vcmi.client.modInstall.certificate");
	else
	{
		error.appendTextID("vcmi.client.modInstall.failed");
		error.replaceRawString(getModNames(failedMods));
	}
	finish(false, error.toString(&GAME->translator()));
#endif
}

void ModInstallWindow::finish(bool success, const std::string & error)
{
	// window may be destroyed once closed
	const auto callback = onFinished;
	close();

	callback(success);
	if(!error.empty())
		CInfoWindow::showInfoDialog(error, {});
}
