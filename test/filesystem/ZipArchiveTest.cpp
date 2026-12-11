/*
 * ZipArchiveTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"

#include "../../lib/filesystem/CZipLoader.h"
#include "../../lib/filesystem/CZipSaver.h"

namespace test
{

TEST(ZipArchiveTest, refusesEntriesOutsideOfTargetDirectory)
{
	const auto directory = boost::filesystem::current_path() / boost::filesystem::unique_path("vcmi-zip-%%%%-%%%%-%%%%");
	const auto target = directory / "target";
	const auto archivePath = directory / "test.zip";
	boost::filesystem::create_directories(target);

	{
		CZipSaver saver(std::make_shared<CDefaultIOApi>(), archivePath);
		for(const std::string name : {"good/file.txt", "../escaped.txt", "good/../../escaped2.txt"})
			saver.addFile(name)->write(reinterpret_cast<const ui8 *>("x"), 1);
	}

	ZipArchive archive(archivePath);
	EXPECT_TRUE(archive.extract(target, "good/file.txt"));
	EXPECT_FALSE(archive.extract(target, "../escaped.txt"));
	EXPECT_FALSE(archive.extract(target, "good/../../escaped2.txt"));

	EXPECT_TRUE(boost::filesystem::exists(target / "good" / "file.txt"));
	EXPECT_FALSE(boost::filesystem::exists(directory / "escaped.txt"));
	EXPECT_FALSE(boost::filesystem::exists(directory / "escaped2.txt"));

	boost::filesystem::remove_all(directory);
}

}
