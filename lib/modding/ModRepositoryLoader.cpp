/*
 * ModRepositoryLoader.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "ModRepositoryLoader.h"

#ifdef ENABLE_LIBCURL

#include "ModDescription.h"
#include "ModInstaller.h"

#include "../CConfigHandler.h"
#include "../VCMIDirs.h"
#include "../json/JsonUtils.h"
#include "../network/DownloadQueue.h"
#include "../texts/TextOperations.h"

namespace fs = boost::filesystem;

static std::optional<std::string> readFile(const fs::path & path)
{
	std::ifstream stream(path.c_str(), std::ios::binary);
	if(!stream.good())
		return std::nullopt;
	return std::string(std::istreambuf_iterator<char>(stream), {});
}

static fs::path getCachePath()
{
	return ModRepositoryLoader::getDownloadsDirectory() / "repositoryCache.json";
}

ModRepositoryLoader::ModRepositoryLoader(const std::vector<std::string> & repositoryURLs, bool withDescriptions, const fs::path & downloadsDirectory)
	: downloadsDirectory(downloadsDirectory)
	, queue(std::make_unique<DownloadQueue>(downloadsDirectory))
	, withDescriptions(withDescriptions)
{
	boost::system::error_code error;
	fs::create_directories(downloadsDirectory, error);

	for(size_t i = 0; i < repositoryURLs.size(); ++i)
		queue->enqueue(repositoryURLs[i], "repository-" + std::to_string(i) + ".json");

	if(queue->isFinished())
		queue.reset();
}

std::vector<std::string> ModRepositoryLoader::getEnabledRepositories()
{
	std::vector<std::string> result;
	if(settings["launcher"]["defaultRepositoryEnabled"].Bool())
		result.push_back(settings["launcher"]["defaultRepositoryURL"].String());
	if(settings["launcher"]["extraRepositoryEnabled"].Bool())
		result.push_back(settings["launcher"]["extraRepositoryURL"].String());
	vstd::erase_if(result, [](const std::string & url){ return url.empty(); });
	return result;
}

void ModRepositoryLoader::saveCache(const JsonNode & repositoryData)
{
	boost::system::error_code error;
	fs::create_directories(getDownloadsDirectory(), error);
	std::ofstream cache(getCachePath().c_str(), std::ios::out | std::ios::binary);
	cache << repositoryData.toCompactString();
}

ModRepositoryLoader::~ModRepositoryLoader() = default;

JsonNode ModRepositoryLoader::loadCache()
{
	const auto data = readFile(getCachePath());
	if(!data)
		return {};
	return JsonNode(data->data(), data->size(), "repositoryCache.json");
}

fs::path ModRepositoryLoader::getDownloadsDirectory()
{
	return VCMIDirs::get().userCachePath() / "downloads";
}

void ModRepositoryLoader::poll()
{
	if(!queue)
		return;

	queue->poll();
	if(queue->isFinished())
		processRound();
}

void ModRepositoryLoader::processRound()
{
	auto nextRound = std::make_unique<DownloadQueue>(downloadsDirectory);

	errors.insert(errors.end(), queue->getErrors().begin(), queue->getErrors().end());
	certificateErrors |= queue->hasCertificateErrors();

	for(const auto & file : queue->getSavedFiles())
	{
		processFile(file, *nextRound);
		boost::system::error_code error;
		fs::remove(file, error);
	}

	if(!nextRound->isFinished())
	{
		queue = std::move(nextRound);
		return;
	}

	queue.reset();
}

void ModRepositoryLoader::processFile(const fs::path & file, DownloadQueue & nextRound)
{
	const auto data = readFile(file);
	if(!data)
	{
		errors.push_back("Failed to read " + TextOperations::filesystemPathToUtf8(file));
		return;
	}

	const std::string fileName = TextOperations::filesystemPathToUtf8(file.filename());
	const std::string modID = boost::algorithm::to_lower_copy(TextOperations::filesystemPathToUtf8(file.stem()));

	if(file.extension() == ".md")
	{
		ModDescription::mergeModDescriptions(result[modID], *data);
		return;
	}

	JsonNode repoData(data->data(), data->size(), fileName);

	if(!repoData["name"].isNull())
	{
		// json of a single mod, listed in repository index
		JsonUtils::merge(result[modID], repoData);
		return;
	}

	// MODS COMPATIBILITY: in 1.6, repository list contains mod list directly, in 1.7 it is located in 'availableMods' node
	const auto & availableRepositoryMods = repoData["availableMods"].isNull() ? repoData : repoData["availableMods"];

	for(const auto & [modName, modJson] : availableRepositoryMods.Struct())
	{
		const auto modNameLower = boost::algorithm::to_lower_copy(modName);

		// name of downloaded file is derived from mod name
		if(!ModInstaller::isValidModID(modNameLower))
		{
			logGlobal->warn("Mod repository contains invalid mod name '%s'", modName);
			continue;
		}

		// plain string is URL to mod.json, which is expected to provide all other fields
		JsonNode modEntry;
		if(modJson.isString())
			modEntry["mod"] = modJson;
		else
			modEntry = modJson;

		const auto & modJsonUrl = std::as_const(modEntry)["mod"];
		const auto & modDescriptionUrl = std::as_const(modEntry)["descriptionURL"];
		if(!modJsonUrl.isNull())
			nextRound.enqueue(modJsonUrl.String(), modNameLower + ".json");
		if(withDescriptions && !modDescriptionUrl.isNull())
			nextRound.enqueue(modDescriptionUrl.String(), modNameLower + ".md");

		result[modNameLower] = modEntry;
	}
}

bool ModRepositoryLoader::isFinished() const
{
	return queue == nullptr;
}

uint64_t ModRepositoryLoader::getReceivedBytes() const
{
	return queue ? queue->getReceivedBytes() : 0;
}

uint64_t ModRepositoryLoader::getTotalBytes() const
{
	return queue ? queue->getTotalBytes() : 0;
}

const JsonNode & ModRepositoryLoader::getResult() const
{
	return result;
}

const std::vector<std::string> & ModRepositoryLoader::getErrors() const
{
	return errors;
}

bool ModRepositoryLoader::hasCertificateErrors() const
{
	return certificateErrors;
}

#endif
