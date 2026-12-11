/*
 * modstatecontroller.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "modstatecontroller.h"

#include "modstatemodel.h"

#include "../../lib/filesystem/Filesystem.h"
#include "../../lib/modding/CModHandler.h"
#include "../../lib/modding/ModInstaller.h"
#include "../../lib/modding/IdentifierStorage.h"
#include "../../lib/json/JsonNode.h"
#include "../../lib/texts/Languages.h"

#include "../../vcmiqt/convpathqstring.h"
#include "../../vcmiqt/jsonutils.h"

#include <QRegularExpression>

#include <future>

QString ModStateController::getInstallErrorText(const ModInstaller::Result & result)
{
	const QString path = pathToQString(result.path);

	switch(result.error)
	{
		case ModInstaller::EError::INVALID_MOD_ID:
			return ModStateController::tr("Mod name can not be used as directory name");
		case ModInstaller::EError::NOT_IN_USER_DIRECTORY:
			return ModStateController::tr("Mod is not located in user data directory and can not be managed by launcher");
		case ModInstaller::EError::GIT_REPOSITORY:
			return ModStateController::tr("Mod directory is a git repository and can not be managed by launcher");
		case ModInstaller::EError::ARCHIVE_MISSING:
			return ModStateController::tr("Mod archive is missing");
		case ModInstaller::EError::ARCHIVE_INVALID:
			return ModStateController::tr("Mod archive is invalid or corrupted");
		case ModInstaller::EError::REMOVE_FAILED:
			return ModStateController::tr("Failed to remove directory %1").arg(path);
		case ModInstaller::EError::CREATE_FAILED:
			return ModStateController::tr("Failed to create directory %1").arg(path);
		case ModInstaller::EError::EXTRACTION_FAILED:
			return ModStateController::tr("Failed to extract mod data");
		case ModInstaller::EError::DIRECTORY_LOCKED:
			return ModStateController::tr("Failed to replace directory %1. Close all applications that may be using it, such as file explorer, and try again.").arg(path);
		default:
			return {};
	}
}

QString ModStateController::modIdFromArchivePath(const QString & archivePath, bool removeGithubSuffix)
{
	// '.' separates a mod from its submods, so the game ignores mod directories that contain it
	QString name = QFileInfo(archivePath).fileName().section('.', 0, 0).toLower();
	if(removeGithubSuffix)
	{
		name.remove(QRegularExpression("-[0-9a-f]{40}$"));
		name.remove(QRegularExpression("-vcmi-.+$"));
		name.remove(QRegularExpression("-main$"));
	}
	return name;
}


ModStateController::ModStateController(std::shared_ptr<ModStateModel> modList)
	: modList(modList)
{
}

ModStateController::~ModStateController() = default;

void ModStateController::setRepositoryData(const JsonNode & repomap)
{
	modList->setRepositoryData(repomap);
}

bool ModStateController::addError(QString modname, QString message)
{
	recentErrors.push_back(QString("%1: %2").arg(modname).arg(message));
	return false;
}

QStringList ModStateController::getErrors()
{
	QStringList ret = recentErrors;
	recentErrors.clear();
	return ret;
}

bool ModStateController::uninstallMod(QString modname)
{
	return canUninstallMod(modname) && doUninstallMod(modname);
}

bool ModStateController::enableMods(QStringList modlist)
{
	for (const auto & modname : modlist)
		if (!canEnableMod(modname))
			return false;

	modList->doEnableMods(modlist);
	return true;
}

bool ModStateController::disableMod(QString modname)
{
	if (!canDisableMod(modname))
		return false;
	modList->doDisableMod(modname);
	return true;
}

bool ModStateController::canUninstallMod(QString modname)
{
	auto mod = modList->getMod(modname);

	if(mod.isSubmod())
		return addError(modname, tr("Can not uninstall submod"));

	if(!mod.isInstalled())
		return addError(modname, tr("Mod is not installed"));

	if(!isModManageable(modname))
		return addError(modname, getUnmanageableReason(modname));

	return true;
}

QString ModStateController::getUnmanageableReason(const QString & modname)
{
	return getInstallErrorText({ModInstaller().getUnmanageableReason(modname.section('.', 0, 0).toStdString()), {}});
}

bool ModStateController::isModManageable(QString modname)
{
	return getUnmanageableReason(modname).isEmpty();
}

bool ModStateController::canEnableMod(QString modname)
{
	if (!modList->isModExists(modname))
		return false;

	auto mod = modList->getMod(modname);

	if(modList->isModEnabled(modname))
		return addError(modname, tr("Mod is already enabled"));

	if(!mod.isInstalled())
		return addError(modname, tr("Mod must be installed first"));

	//check for compatibility
	if(!mod.isCompatible())
		return addError(modname, tr("Mod is not compatible, please update VCMI and check the latest mod revisions"));

	if (mod.isTranslation() && Languages::getPreferredLanguage() != mod.getBaseLanguage().toStdString())
		return addError(modname, tr("Can not enable translation mod for a different language!"));

	for(const auto & modEntry : mod.getDependencies())
	{
		if(!modList->isModExists(modEntry)) // required mod is not available
			return addError(modname, tr("Required mod %1 is missing").arg(modEntry));
	}

	return true;
}

bool ModStateController::canDisableMod(QString modname)
{
	auto mod = modList->getMod(modname);

	if(!modList->isModEnabled(modname))
		return addError(modname, tr("Mod is already disabled"));

	if(!mod.isInstalled())
		return addError(modname, tr("Mod must be installed first"));

	return true;
}

bool ModStateController::installMod(QString modname, QString archivePath)
{
	if(modList->isModInstalled(modname) && !isModManageable(modname))
		return addError(modname, getUnmanageableReason(modname));

	std::atomic<ModInstaller::EStage> stage = ModInstaller::EStage::EXTRACTION;
	std::atomic<size_t> done = 0;
	std::atomic<size_t> total = 0;

	auto futureInstall = std::async(std::launch::async, [&]()
	{
		return ModInstaller().installMod(modname.toStdString(), qstringToPath(archivePath), [&](ModInstaller::EStage newStage, size_t newDone, size_t newTotal)
		{
			stage = newStage;
			done = newDone;
			total = newTotal;
		});
	});

	const auto reportProgress = [&]()
	{
		if(stage == ModInstaller::EStage::EXTRACTION)
			extractionProgress(done, total);
		else
			contentExtractionProgress(modname, done, total);
	};

	while(futureInstall.wait_for(std::chrono::milliseconds(10)) != std::future_status::ready)
	{
		reportProgress();
		qApp->processEvents();
	}
	// last update may happen after the last poll
	reportProgress();

	const auto result = futureInstall.get();
	if(result.error != ModInstaller::EError::NONE)
		return addError(modname, getInstallErrorText(result));
	return true;
}

bool ModStateController::doUninstallMod(QString modname)
{
	ResourcePath resID(std::string("Mods/") + modname.toStdString(), EResType::DIRECTORY);
	// Get location of the mod, in case-insensitive way
	QString modDir = pathToQString(*CResourceHandler::get()->getResourceName(resID));

	if(!QDir(modDir).exists())
		return addError(modname, tr("Mod data was not found"));

	QDir modFullDir(modDir);
	if(!ModInstaller().removeModDirectory(qstringToPath(modDir)))
		return addError(modname, tr("Mod is located in a protected directory, please remove it manually:\n") + modFullDir.absolutePath());

	return true;
}
