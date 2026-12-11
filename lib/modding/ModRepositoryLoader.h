/*
 * ModRepositoryLoader.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#ifdef ENABLE_LIBCURL

#include "../json/JsonNode.h"

class DownloadQueue;

/// Downloads indices of mod repositories and merges them into one list of available mods.
/// Index entries that point to separate files of a mod are downloaded in a second round. Driven by periodic calls to poll()
class DLL_LINKAGE ModRepositoryLoader final : boost::noncopyable
{
public:
	/// withDescriptions: also download descriptions of mods that are provided as separate files
	ModRepositoryLoader(const std::vector<std::string> & repositoryURLs, bool withDescriptions, const boost::filesystem::path & downloadsDirectory = getDownloadsDirectory());
	~ModRepositoryLoader();

	/// Returns URLs of repositories enabled in launcher settings
	static std::vector<std::string> getEnabledRepositories();
	/// Returns repository data saved by saveCache, or empty node
	static JsonNode loadCache();
	static void saveCache(const JsonNode & repositoryData);
	/// Directory of user cache into which launcher and game download files
	static boost::filesystem::path getDownloadsDirectory();

	void poll();
	bool isFinished() const;

	/// Progress of the current round of downloads
	uint64_t getReceivedBytes() const;
	uint64_t getTotalBytes() const;

	/// Merged data of all repositories, empty if nothing was loaded
	const JsonNode & getResult() const;
	const std::vector<std::string> & getErrors() const;
	/// returns true if any download failed because certificate of the server could not be verified
	bool hasCertificateErrors() const;

private:
	void processRound();
	void processFile(const boost::filesystem::path & file, DownloadQueue & nextRound);

	boost::filesystem::path downloadsDirectory;
	std::unique_ptr<DownloadQueue> queue;
	JsonNode result;
	std::vector<std::string> errors;
	bool withDescriptions;
	bool certificateErrors = false;
};

#endif
