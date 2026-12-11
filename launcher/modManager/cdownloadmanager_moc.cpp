/*
 * cdownloadmanager_moc.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "cdownloadmanager_moc.h"

#include "../helper.h"
#include "../../vcmiqt/convpathqstring.h"
#include "../../vcmiqt/launcherdirs.h"

static QStringList pathsToQt(const std::vector<boost::filesystem::path> & paths)
{
	QStringList result;
	for(const auto & path : paths)
		result.push_back(pathToQString(path));
	return result;
}

CDownloadManager::CDownloadManager()
	: queue(qstringToPath(CLauncherDirs::downloadsPath()), this, [](const std::string & source, const boost::filesystem::path & target)
	{
		// on Android, local path may be a content:// URI that only performNativeCopy can read
		return Helper::performNativeCopy(QString::fromStdString(source), pathToQString(target));
	})
{
	pollTimer.setInterval(5);
	connect(&pollTimer, &QTimer::timeout, this, [this](){ queue.poll(); });
}

void CDownloadManager::downloadFile(const QUrl & url, const QString & file, qint64 bytesTotal)
{
	if(url.isLocalFile())
		queue.enqueueLocalFile(url.toLocalFile().toStdString(), file.toStdString());
	else
		queue.enqueue(url.toEncoded().toStdString(), file.toStdString(), bytesTotal);
	pollTimer.start();
}

void CDownloadManager::checkUrl(const QUrl & url)
{
	queue.enqueueCheck(url.toEncoded().toStdString());
	pollTimer.start();
}

bool CDownloadManager::hasCertificateErrors() const
{
	return queue.hasCertificateErrors();
}

void CDownloadManager::onQueueProgress(const std::string & fileName, uint64_t received, uint64_t total)
{
	Q_EMIT downloadProgress(QString::fromStdString(fileName), received, total);
}

void CDownloadManager::onQueueFileFinished(const std::string & fileName)
{
	Q_EMIT downloadFileFinished(QString::fromStdString(fileName));
}

void CDownloadManager::onQueueFinished()
{
	pollTimer.stop();

	QStringList errors;
	for(const auto & error : queue.getErrors())
		errors.push_back(QString::fromStdString(error));

	Q_EMIT finished(pathsToQt(queue.getSavedFiles()), pathsToQt(queue.getFailedFiles()), errors);
}
