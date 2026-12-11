/*
 * DownloadQueue.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#ifdef ENABLE_LIBCURL

#include "HttpDownloader.h"

/// Receives events of DownloadQueue. Called from DownloadQueue::poll
class DLL_LINKAGE IDownloadQueueListener
{
public:
	virtual ~IDownloadQueueListener() = default;

	/// Receives name of the file that changed and progress of all files of the queue together
	virtual void onQueueProgress(const std::string & fileName, uint64_t received, uint64_t total) {}
	virtual void onQueueFileFinished(const std::string & fileName) {}
	virtual void onQueueFinished() {}
};

/// Downloads files into one directory with a limit of parallel downloads. Driven by periodic calls to poll()
class DLL_LINKAGE DownloadQueue final : public IHttpDownloaderListener, boost::noncopyable
{
public:
	/// Copies local file into target path, returns false on failure
	using LocalCopyFunction = std::function<bool(const std::string & source, const boost::filesystem::path & target)>;

	/// listener: optional, must outlive queue. Proxy and certificate settings are read from launcher settings
	explicit DownloadQueue(const boost::filesystem::path & targetDirectory, IDownloadQueueListener * listener = nullptr, LocalCopyFunction localCopy = {});
	~DownloadQueue();

	/// expectedSize: size of the file if known in advance, used for progress until server reports it
	void enqueue(const std::string & url, const std::string & fileName, uint64_t expectedSize = 0);
	/// Copies a local file instead of downloading it, with results reported in the same way as downloads
	void enqueueLocalFile(const std::string & sourcePath, const std::string & fileName);
	/// Checks that url is reachable without saving it. Failure is reported in failed files as url
	void enqueueCheck(const std::string & url);

	void poll();
	/// Aborts all downloads. Listener is not called
	void cancel();

	/// Returns true if nothing is queued or in progress
	bool isFinished() const;
	uint64_t getReceivedBytes() const;
	uint64_t getTotalBytes() const;

	std::vector<boost::filesystem::path> getSavedFiles() const;
	std::vector<boost::filesystem::path> getFailedFiles() const;
	const std::vector<std::string> & getErrors() const;
	/// returns true if any download failed because certificate of the server could not be verified
	bool hasCertificateErrors() const;

private:
	enum class EStatus { QUEUED, IN_PROGRESS, FINISHED, FAILED };

	struct Entry
	{
		std::string url;
		std::string localSource; ///< set for local file copies instead of url
		std::string fileName;
		boost::filesystem::path filePath; ///< empty for url checks
		EStatus status = EStatus::QUEUED;
		HttpDownloadID downloadID = 0;
		uint64_t received = 0;
		uint64_t total = 0;
	};

	void onDownloadProgress(HttpDownloadID download, uint64_t received, uint64_t total) override;
	void onDownloadFinished(HttpDownloadID download, const std::string & errorMessage, bool certificateError) override;

	Entry & getEntry(HttpDownloadID download);
	void finishEntry(Entry & entry, const std::string & errorMessage);
	void startNextDownloads();

	boost::filesystem::path targetDirectory;
	IDownloadQueueListener * listener;
	LocalCopyFunction localCopy;
	HttpDownloader downloader;
	std::vector<Entry> entries;
	std::vector<std::string> errors;
	bool certificateErrorEncountered = false;
};

#endif
