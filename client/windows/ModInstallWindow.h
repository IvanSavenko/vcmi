/*
 * ModInstallWindow.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "CWindowObject.h"

class CButton;
class CLabel;
class FilledTexturePlayerColored;
class ModInstallTask;
class TransparentFilledRectangle;

using TModID = std::string;
using TModList = std::vector<TModID>;

/// Downloads mods that are not installed from mod repositories and installs them, refreshing repositories first if needed.
/// Mod presets are not changed, installed mods stay disabled
class ModInstallWindow final : public CWindowObject
{
	TModList missingMods;
	std::function<void(bool success)> onFinished;
#ifdef ENABLE_LIBCURL
	std::unique_ptr<ModInstallTask> task;
#endif
	bool refreshStarted = false;
	bool cancelled = false;

	std::shared_ptr<FilledTexturePlayerColored> background;
	std::shared_ptr<CLabel> labelTitle;
	std::shared_ptr<CLabel> labelStatus;
	std::shared_ptr<TransparentFilledRectangle> progressBackground;
	std::shared_ptr<TransparentFilledRectangle> progressFill;
	std::shared_ptr<CButton> buttonCancel;

	void startInstallation();
	void finishInstallation();
	void finish(bool success, const std::string & error);
	void setProgress(const std::string & status, uint64_t done, uint64_t total);
	void onCancel();

public:
	/// missingMods: mods that are not installed. onFinished receives true if all of them are available now
	ModInstallWindow(const TModList & missingMods, std::function<void(bool success)> onFinished);
	~ModInstallWindow();

	/// Returns names of mods for messages, using repository data for mods that are not installed
	static std::string getModNames(const TModList & mods);

	void tick(uint32_t msPassed) override;
};
