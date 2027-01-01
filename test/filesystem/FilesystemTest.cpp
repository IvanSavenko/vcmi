/*
 * FilesystemTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"

#include "../../lib/filesystem/CFilesystemLoader.h"
#include "../../lib/filesystem/ResourcePath.h"

namespace test
{

class FilesystemTest : public ::testing::Test
{
	boost::filesystem::path directory;

protected:
	const boost::filesystem::path & getDirectory() const
	{
		return directory;
	}

	void SetUp() override
	{
		directory = boost::filesystem::current_path()
			/ boost::filesystem::unique_path("vcmi-filesystem-%%%%-%%%%-%%%%-%%%%");
		ASSERT_TRUE(boost::filesystem::create_directory(directory));
	}

	void TearDown() override
	{
		boost::filesystem::remove_all(directory);
	}
};

TEST_F(FilesystemTest, RemovesResourceAndUpdatesIndex)
{
	CFilesystemLoader loader("Test/", getDirectory());
	const ResourcePath resource("Test/example.txt");

	ASSERT_TRUE(loader.createResource("Test/example.txt"));
	ASSERT_TRUE(loader.existsResource(resource));
	ASSERT_TRUE(boost::filesystem::exists(getDirectory() / "example.txt"));

	EXPECT_TRUE(loader.removeResource(resource));
	EXPECT_FALSE(loader.existsResource(resource));
	EXPECT_FALSE(boost::filesystem::exists(getDirectory() / "example.txt"));
}

TEST_F(FilesystemTest, DoesNotCreateResourceOutsideOfDirectory)
{
	const auto loaderDirectory = getDirectory() / "loader";
	ASSERT_TRUE(boost::filesystem::create_directory(loaderDirectory));
	CFilesystemLoader loader("Test/", loaderDirectory);

	EXPECT_FALSE(loader.createResource("Test/../example.txt"));
	EXPECT_FALSE(loader.createResource("Test/folder/../../example.txt"));
	EXPECT_FALSE(loader.createResource("Test/" + (getDirectory() / "example.txt").string()));
	EXPECT_FALSE(boost::filesystem::exists(getDirectory() / "example.txt"));

	EXPECT_TRUE(loader.createResource("Test/folder/example.txt"));
	EXPECT_TRUE(boost::filesystem::exists(loaderDirectory / "folder" / "example.txt"));
}

TEST_F(FilesystemTest, FindsFileWithRepeatedExtensionByItsName)
{
	CFilesystemLoader loader("Test/", getDirectory());
	ASSERT_TRUE(loader.createResource("Test/example.h3m.h3m"));

	const ResourcePath storedName(ResourcePath("Test/example.h3m.h3m").getOriginalName(), EResType::MAP);
	EXPECT_TRUE(loader.existsResource(storedName));
}

/// Startup scan of mods needs only their definitions, directories and descriptions
TEST_F(FilesystemTest, InitialScanOfModsSkipsConfigsOfMods)
{
	const auto configDirectory = getDirectory() / "example" / "Content" / "config";
	ASSERT_TRUE(boost::filesystem::create_directories(configDirectory));
	for(const auto & file : {getDirectory() / "example" / "Mod.json", getDirectory() / "example" / "description.txt", configDirectory / "heroes.json"})
		std::ofstream(file.c_str()) << "{}";

	CFilesystemLoader mods("MODS/", getDirectory(), 64, EFileListMode::INITIAL_MODS);
	EXPECT_TRUE(mods.existsResource(JsonPath::builtin("MODS/example/mod")));
	EXPECT_TRUE(mods.existsResource(TextPath::builtin("MODS/example/description")));
	EXPECT_TRUE(mods.existsResource(ResourcePath("MODS/example/content/config", EResType::DIRECTORY)));
	EXPECT_FALSE(mods.existsResource(JsonPath::builtin("MODS/example/content/config/heroes")));

	// rescan, e.g. after installation of a mod, uses the same rules
	EXPECT_FALSE(mods.updateFilteredFiles([](const std::string &){ return true; }));

	CFilesystemLoader all("MODS/", getDirectory(), 64);
	EXPECT_TRUE(all.existsResource(JsonPath::builtin("MODS/example/content/config/heroes")));
}

TEST(ResourcePathTest, KeepsExtensionOfDifferentType)
{
	EXPECT_EQ(ResourcePath("Fonts/CALLI10R.FNT.txt").getName(), "FONTS/CALLI10R.FNT");
}

}
