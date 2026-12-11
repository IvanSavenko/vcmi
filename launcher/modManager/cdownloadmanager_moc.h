/*
 * cdownloadmanager_moc.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../../lib/network/DownloadQueue.h"

#include <QTimer>
#include <QUrl>

/// Qt interface to DownloadQueue, downloads into launcher downloads directory
class CDownloadManager : public QObject, public IDownloadQueueListener
{
	Q_OBJECT

	DownloadQueue queue;
	QTimer pollTimer;

	void onQueueProgress(const std::string & fileName, uint64_t received, uint64_t total) override;
	void onQueueFileFinished(const std::string & fileName) override;
	void onQueueFinished() override;

public:
	CDownloadManager();

	void downloadFile(const QUrl & url, const QString & file, qint64 bytesTotal = 0);
	void checkUrl(const QUrl & url);

	/// returns true if any download failed because certificate of the server could not be verified
	bool hasCertificateErrors() const;

signals:
	// for status bar updates. Merges all queued downloads into one
	void downloadProgress(QString currentFile, qint64 currentAmount, qint64 maxAmount);
	void downloadFileFinished(QString fileName);

	// called when all files were downloaded and manager goes to idle state
	// Lists contains files that were successfully downloaded / failed to download
	void finished(QStringList savedFiles, QStringList failedFiles, QStringList errors);
};
