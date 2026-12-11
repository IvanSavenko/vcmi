/*
 * ModInstaller.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

using TModID = std::string;

/// Installs mods from zip archives into Mods directory of user data and removes them from there
class DLL_LINKAGE ModInstaller
{
public:
	enum class EError
	{
		NONE,
		INVALID_MOD_ID,
		NOT_IN_USER_DIRECTORY, ///< mod is located elsewhere, e.g. in system-wide data directory
		GIT_REPOSITORY, ///< mod directory is under version control
		ARCHIVE_MISSING,
		ARCHIVE_INVALID,
		REMOVE_FAILED,
		CREATE_FAILED,
		EXTRACTION_FAILED,
		DIRECTORY_LOCKED ///< directory could not be renamed, e.g. because another application uses it
	};

	enum class EStage
	{
		EXTRACTION,
		CONTENT_EXTRACTION ///< nested content archives of the mod, see launcher/fullModExtraction
	};

	struct Result
	{
		EError error = EError::NONE;
		boost::filesystem::path path; ///< path related to the error, if any
	};

	/// Receives number of processed and total entries of current stage. Called from the installing thread
	using ProgressCallback = std::function<void(EStage stage, size_t done, size_t total)>;

	/// Returns true if root mod ID can be used as name of a directory in Mods directory
	static bool isValidModID(const TModID & modID);

	/// Mods directory of user data
	static boost::filesystem::path getModsDirectory();

	explicit ModInstaller(const boost::filesystem::path & modsDirectory = getModsDirectory());

	/// Returns directory of a root mod located in Mods directory, matched case-insensitively, or empty path if none
	boost::filesystem::path findModDirectory(const TModID & modID) const;

	/// Returns reason why installed root mod can not be updated or uninstalled, or NONE
	EError getUnmanageableReason(const TModID & modID) const;

	/// Removes directory only if it is a direct child of Mods directory
	bool removeModDirectory(const boost::filesystem::path & path) const;

	/// Installs root mod from archive, replacing installed version, if any. On failure installed version remains unchanged. Blocking, any thread
	Result installMod(const TModID & modID, const boost::filesystem::path & archive, const ProgressCallback & progress) const;

private:
	boost::filesystem::path modsDirectory;
};
