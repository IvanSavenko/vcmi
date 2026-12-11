/*
 * DownloadQueue.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "DownloadQueue.h"

#ifdef ENABLE_LIBCURL

#include "../CConfigHandler.h"
#include "../texts/TextOperations.h"

static constexpr int MAX_PARALLEL_DOWNLOADS = 20;

static bool copyLocalFile(const std::string & source, const boost::filesystem::path & target)
{
	boost::system::error_code error;
	boost::filesystem::copy_file(TextOperations::Utf8TofilesystemPath(source), target, boost::filesystem::copy_options::overwrite_existing, error);
	return !error;
}

DownloadQueue::DownloadQueue(const boost::filesystem::path & targetDirectory, IDownloadQueueListener * listener, LocalCopyFunction localCopy)
	: targetDirectory(targetDirectory)
	, listener(listener)
	, localCopy(localCopy ? std::move(localCopy) : copyLocalFile)
	, downloader(*this, settings["launcher"]["httpProxy"].String(), settings["launcher"]["ignoreSslErrors"].Bool())
{
}

DownloadQueue::~DownloadQueue() = default;

void DownloadQueue::enqueue(const std::string & url, const std::string & fileName, uint64_t expectedSize)
{
	Entry entry;
	entry.url = url;
	entry.fileName = fileName;
	entry.filePath = targetDirectory / TextOperations::Utf8TofilesystemPath(fileName);
	entry.total = expectedSize;
	entries.push_back(entry);
	startNextDownloads();
}

void DownloadQueue::enqueueLocalFile(const std::string & sourcePath, const std::string & fileName)
{
	Entry entry;
	entry.localSource = sourcePath;
	entry.fileName = fileName;
	entry.filePath = targetDirectory / TextOperations::Utf8TofilesystemPath(fileName);
	entries.push_back(entry);
	startNextDownloads();
}

void DownloadQueue::enqueueCheck(const std::string & url)
{
	Entry entry;
	entry.url = url;
	entry.fileName = url;
	entries.push_back(entry);
	startNextDownloads();
}

void DownloadQueue::poll()
{
	// performed here and not on enqueue, so callers receive results of local files asynchronously, same as for downloads
	for(size_t i = 0; i < entries.size(); ++i)
	{
		if(entries[i].status != EStatus::IN_PROGRESS || entries[i].localSource.empty())
			continue;

		if(localCopy(entries[i].localSource, entries[i].filePath))
			finishEntry(entries[i], {});
		else
			finishEntry(entries[i], "Failed to copy file " + entries[i].localSource);
	}

	downloader.poll();
}

void DownloadQueue::cancel()
{
	downloader.cancel();
	entries.clear();
}

bool DownloadQueue::isFinished() const
{
	return std::none_of(entries.begin(), entries.end(), [](const Entry & entry)
	{
		return entry.status == EStatus::QUEUED || entry.status == EStatus::IN_PROGRESS;
	});
}

uint64_t DownloadQueue::getReceivedBytes() const
{
	uint64_t result = 0;
	for(const auto & entry : entries)
		result += entry.received;
	return result;
}

uint64_t DownloadQueue::getTotalBytes() const
{
	uint64_t result = 0;
	for(const auto & entry : entries)
		result += entry.total > 0 ? entry.total : entry.received;
	return std::max(result, getReceivedBytes());
}

std::vector<boost::filesystem::path> DownloadQueue::getSavedFiles() const
{
	std::vector<boost::filesystem::path> result;
	for(const auto & entry : entries)
		if(entry.status == EStatus::FINISHED && !entry.filePath.empty())
			result.push_back(entry.filePath);
	return result;
}

std::vector<boost::filesystem::path> DownloadQueue::getFailedFiles() const
{
	std::vector<boost::filesystem::path> result;
	for(const auto & entry : entries)
		if(entry.status == EStatus::FAILED)
			result.push_back(entry.filePath.empty() ? boost::filesystem::path(entry.url) : entry.filePath);
	return result;
}

const std::vector<std::string> & DownloadQueue::getErrors() const
{
	return errors;
}

bool DownloadQueue::hasCertificateErrors() const
{
	return certificateErrorEncountered;
}

DownloadQueue::Entry & DownloadQueue::getEntry(HttpDownloadID download)
{
	for(auto & entry : entries)
		if(entry.status == EStatus::IN_PROGRESS && entry.localSource.empty() && entry.downloadID == download)
			return entry;
	throw std::runtime_error("Failed to find download entry " + std::to_string(download));
}

void DownloadQueue::onDownloadProgress(HttpDownloadID download, uint64_t received, uint64_t total)
{
	Entry & entry = getEntry(download);
	entry.received = received;
	entry.total = std::max(entry.total, total);

	if(listener)
		listener->onQueueProgress(entry.fileName, getReceivedBytes(), getTotalBytes());
}

void DownloadQueue::onDownloadFinished(HttpDownloadID download, const std::string & errorMessage, bool certificateError)
{
	if(certificateError)
		certificateErrorEncountered = true;
	finishEntry(getEntry(download), errorMessage);
}

void DownloadQueue::finishEntry(Entry & entry, const std::string & errorMessage)
{
	if(errorMessage.empty())
		entry.status = EStatus::FINISHED;
	else
	{
		errors.push_back(errorMessage);
		entry.status = EStatus::FAILED;
	}

	// listener may enqueue more files, which invalidates entry
	const std::string fileName = entry.fileName;
	startNextDownloads();

	if(listener)
		listener->onQueueFileFinished(fileName);

	if(listener && isFinished())
		listener->onQueueFinished();
}

void DownloadQueue::startNextDownloads()
{
	int inProgress = std::count_if(entries.begin(), entries.end(), [](const Entry & entry){ return entry.status == EStatus::IN_PROGRESS; });

	for(auto & entry : entries)
	{
		if(inProgress >= MAX_PARALLEL_DOWNLOADS)
			break;
		if(entry.status != EStatus::QUEUED)
			continue;

		entry.status = EStatus::IN_PROGRESS;
		++inProgress;

		if(!entry.localSource.empty())
			continue;
		if(entry.filePath.empty())
			entry.downloadID = downloader.check(entry.url);
		else
			entry.downloadID = downloader.start(entry.url, entry.filePath);
	}
}

#endif
