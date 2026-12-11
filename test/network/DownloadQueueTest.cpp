/*
 * DownloadQueueTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"

#ifdef ENABLE_LIBCURL

#include "../../lib/network/DownloadQueue.h"

namespace test
{

class DownloadQueueTestListener : public IDownloadQueueListener
{
public:
	std::vector<std::string> finishedFiles;
	int finishedCalls = 0;

	void onQueueFileFinished(const std::string & fileName) override { finishedFiles.push_back(fileName); }
	void onQueueFinished() override { ++finishedCalls; }
};

TEST(DownloadQueueTest, reportsLocalFilesAfterPoll)
{
	const auto directory = boost::filesystem::current_path() / boost::filesystem::unique_path("vcmi-queue-%%%%-%%%%-%%%%");
	boost::filesystem::create_directories(directory / "target");
	std::ofstream(directory / "source.txt") << "data";

	DownloadQueueTestListener listener;
	DownloadQueue queue(directory / "target", &listener);
	queue.enqueueLocalFile((directory / "source.txt").string(), "copied.txt");
	queue.enqueueLocalFile((directory / "missing.txt").string(), "missing.txt");

	// results are reported only from poll, as for network downloads
	EXPECT_FALSE(queue.isFinished());
	EXPECT_TRUE(listener.finishedFiles.empty());

	queue.poll();

	EXPECT_TRUE(queue.isFinished());
	EXPECT_EQ(listener.finishedFiles, std::vector<std::string>({"copied.txt", "missing.txt"}));
	EXPECT_EQ(listener.finishedCalls, 1);
	EXPECT_EQ(queue.getSavedFiles(), std::vector<boost::filesystem::path>({directory / "target" / "copied.txt"}));
	EXPECT_EQ(queue.getFailedFiles(), std::vector<boost::filesystem::path>({directory / "target" / "missing.txt"}));
	EXPECT_EQ(queue.getErrors().size(), 1);
	EXPECT_TRUE(boost::filesystem::exists(directory / "target" / "copied.txt"));

	boost::filesystem::remove_all(directory);
}

}

#endif
