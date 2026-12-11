/*
 * ModInstaller.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "ModInstaller.h"

#include "../CConfigHandler.h"
#include "../ScopeGuard.h"
#include "../VCMIDirs.h"
#include "../filesystem/CZipLoader.h"
#include "../texts/TextOperations.h"

namespace fs = boost::filesystem;

static std::string pathToUtf8(const fs::path & path)
{
	return TextOperations::filesystemPathToUtf8(path);
}

/// Returns directory inside archive that contains mod.json, at most one level deep, or empty string
static std::string detectModArchive(const std::vector<std::string> & files)
{
	for(size_t folderLevel : {0, 1})
	{
		for(const auto & file : files)
		{
			std::vector<std::string> parts;
			boost::split(parts, file, boost::is_any_of("/"));
			if(parts.size() != folderLevel + 2 || parts.back() != "mod.json")
				continue;

			parts.pop_back();
			return boost::join(parts, "/");
		}
	}

	logGlobal->error("Failed to detect mod path in archive!");
	logGlobal->debug("List of file in archive:");
	for(const auto & file : files)
		logGlobal->debug("%s", file);
	return {};
}

static bool extractArchive(const fs::path & archivePath, const fs::path & target, const std::function<void(size_t, size_t)> & progress)
{
	try
	{
		ZipArchive archive(archivePath);
		const auto files = archive.listFiles();
		for(size_t i = 0; i < files.size(); ++i)
		{
			if(progress)
				progress(i, files.size());
			if(!archive.extract(target, files[i]))
			{
				logGlobal->error("Failed to extract '%s' from '%s'", files[i], pathToUtf8(archivePath));
				return false;
			}
		}
		if(progress)
			progress(files.size(), files.size());
		return true;
	}
	catch(const std::runtime_error & e)
	{
		logGlobal->error("Failed to extract archive '%s'. Reason: %s", pathToUtf8(archivePath), e.what());
		return false;
	}
}

/// Extracts content.zip archives of a mod into "content" directories next to them, see launcher/fullModExtraction
static bool extractContentArchives(const fs::path & modPath, const ModInstaller::ProgressCallback & progress)
{
	std::vector<fs::path> archives;
	boost::system::error_code iterationError;
	for(const auto & entry : fs::recursive_directory_iterator(modPath, iterationError))
		if(fs::is_regular_file(entry.path()) && boost::iequals(entry.path().filename().string(), "content.zip"))
			archives.push_back(entry.path());

	if(iterationError)
		return false;

	for(size_t i = 0; i < archives.size(); ++i)
	{
		if(progress)
			progress(ModInstaller::EStage::CONTENT_EXTRACTION, i, archives.size());

		const fs::path contentDir = archives[i].parent_path() / "content";
		boost::system::error_code error;
		fs::create_directories(contentDir, error);
		if(error)
		{
			logGlobal->error("Failed to create content directory for '%s'", pathToUtf8(archives[i]));
			return false;
		}

		if(!extractArchive(archives[i], contentDir, {}))
			return false;

		if(!fs::remove(archives[i], error))
		{
			logGlobal->error("Failed to remove extracted archive '%s'", pathToUtf8(archives[i]));
			return false;
		}
	}

	if(progress)
		progress(ModInstaller::EStage::CONTENT_EXTRACTION, archives.size(), archives.size());
	return true;
}

bool ModInstaller::isValidModID(const TModID & modID)
{
	// directory names derived from mod ID must stay inside Mods directory
	if(modID.empty() || modID.front() == '.' || modID.size() > 255)
		return false;

	return std::none_of(modID.begin(), modID.end(), [](char c)
	{
		return c == '/' || c == '\\' || c == ':' || c == '.' || static_cast<unsigned char>(c) < 0x20;
	});
}

fs::path ModInstaller::getModsDirectory()
{
	return VCMIDirs::get().userDataPath() / "Mods";
}

ModInstaller::ModInstaller(const fs::path & modsDirectory)
	: modsDirectory(modsDirectory)
{
}

fs::path ModInstaller::findModDirectory(const TModID & modID) const
{
	boost::system::error_code error;
	for(const auto & entry : fs::directory_iterator(modsDirectory, error))
		if(fs::is_directory(entry.path()) && boost::iequals(pathToUtf8(entry.path().filename()), modID))
			return entry.path();
	return {};
}

ModInstaller::EError ModInstaller::getUnmanageableReason(const TModID & modID) const
{
	const fs::path modDirectory = findModDirectory(modID);

	if(modDirectory.empty())
		return EError::NOT_IN_USER_DIRECTORY;

	// .git may also be a file, in case of git worktrees and submodules
	if(fs::exists(modDirectory / ".git"))
		return EError::GIT_REPOSITORY;

	return EError::NONE;
}

bool ModInstaller::removeModDirectory(const fs::path & path) const
{
	// only direct children of the configured Mods directory (issues 2673 and 2680)
	boost::system::error_code error;
	const fs::path modsPath = fs::canonical(modsDirectory, error);
	if(error || modsPath == modsPath.root_path() || fs::is_symlink(fs::symlink_status(path)))
		return false;

	const fs::path targetPath = fs::canonical(path, error);
	if(error || targetPath.parent_path() != modsPath)
		return false;

	fs::remove_all(targetPath, error);
	return !error;
}

ModInstaller::Result ModInstaller::installMod(const TModID & modID, const fs::path & archivePath, const ProgressCallback & progress) const
{
	if(!isValidModID(modID))
		return {EError::INVALID_MOD_ID, {}};

	const fs::path existingDirectory = findModDirectory(modID);
	if(!existingDirectory.empty() && fs::exists(existingDirectory / ".git"))
		return {EError::GIT_REPOSITORY, existingDirectory};

	if(!fs::exists(archivePath))
		return {EError::ARCHIVE_MISSING, archivePath};

	std::string modDirName;
	try
	{
		ZipArchive archive(archivePath);
		modDirName = detectModArchive(archive.listFiles());
	}
	catch(const std::runtime_error & e)
	{
		logGlobal->error("Failed to open zip archive. Reason: %s", e.what());
	}
	if(modDirName.empty())
		return {EError::ARCHIVE_INVALID, archivePath};

	const fs::path & modsPath = modsDirectory;
	const fs::path stagingPath = modsPath / ("." + modID + ".staging");
	const fs::path backupPath = modsPath / ("." + modID + ".backup");

	// leftovers of an installation that was interrupted, e.g. by a crash
	for(const auto & path : {stagingPath, backupPath})
		if(fs::exists(path) && !removeModDirectory(path))
			return {EError::REMOVE_FAILED, path};

	boost::system::error_code error;
	fs::create_directories(stagingPath, error);
	if(error)
		return {EError::CREATE_FAILED, stagingPath};

	auto removeStaging = vstd::makeScopeGuard([this, &stagingPath]()
	{
		if(!removeModDirectory(stagingPath))
			logGlobal->error("Failed to remove directory '%s'", pathToUtf8(stagingPath));
	});

	const auto extractionProgress = [&progress](size_t done, size_t total)
	{
		if(progress)
			progress(EStage::EXTRACTION, done, total);
	};

	const fs::path extractedDir = stagingPath / modDirName;
	if(!extractArchive(archivePath, stagingPath, extractionProgress) || (settings["launcher"]["fullModExtraction"].Bool() && !extractContentArchives(extractedDir, progress)))
		return {EError::EXTRACTION_FAILED, archivePath};

	fs::remove_all(extractedDir / ".github", error);

	// existing mod is renamed instead of deleted, so a locked directory fails without leaving a partially removed mod
	const fs::path targetDirectory = modsPath / modID;

	if(!existingDirectory.empty())
	{
		fs::rename(existingDirectory, backupPath, error);
		if(error)
			return {EError::DIRECTORY_LOCKED, existingDirectory};
	}

	fs::rename(extractedDir, targetDirectory, error);
	if(error)
	{
		if(!existingDirectory.empty())
		{
			fs::rename(backupPath, existingDirectory, error);
			if(error)
				logGlobal->error("Failed to restore previous version of mod '%s' from '%s'", modID, pathToUtf8(backupPath));
		}
		return {EError::DIRECTORY_LOCKED, targetDirectory};
	}

	if(!existingDirectory.empty() && !removeModDirectory(backupPath))
		logGlobal->error("Failed to remove previous version of mod '%s' from '%s'", modID, pathToUtf8(backupPath));

	return {};
}
