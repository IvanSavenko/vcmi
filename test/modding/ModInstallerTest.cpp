/*
 * ModInstallerTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"

#include "../../lib/filesystem/CZipSaver.h"
#include "../../lib/modding/ModInstaller.h"

namespace test
{

namespace fs = boost::filesystem;

class ModInstallerTest : public ::testing::Test
{
protected:
	fs::path directory;
	fs::path modsDirectory;

	void SetUp() override
	{
		directory = fs::current_path() / fs::unique_path("vcmi-installer-%%%%-%%%%-%%%%");
		modsDirectory = directory / "Mods";
		fs::create_directories(modsDirectory);
	}

	void TearDown() override
	{
		fs::remove_all(directory);
	}

	fs::path createArchive(const std::string & name, const std::vector<std::pair<std::string, std::string>> & files)
	{
		const fs::path path = directory / name;
		CZipSaver saver(std::make_shared<CDefaultIOApi>(), path);
		for(const auto & [fileName, content] : files)
			saver.addFile(fileName)->write(reinterpret_cast<const ui8 *>(content.data()), content.size());
		return path;
	}

	static std::string readFile(const fs::path & path)
	{
		std::ifstream stream(path);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
};

TEST_F(ModInstallerTest, installsModFromRootOrNestedDirectory)
{
	ModInstaller installer(modsDirectory);

	const auto rootArchive = createArchive("first.zip", {{"First/mod.json", "{}"}, {"First/.github/x.yml", ""}});
	EXPECT_EQ(installer.installMod("first", rootArchive, {}).error, ModInstaller::EError::NONE);
	EXPECT_TRUE(fs::exists(modsDirectory / "first" / "mod.json"));
	EXPECT_FALSE(fs::exists(modsDirectory / "first" / ".github"));

	const auto nestedArchive = createArchive("second.zip", {{"second-main/Second/mod.json", "{}"}});
	EXPECT_EQ(installer.installMod("second", nestedArchive, {}).error, ModInstaller::EError::NONE);
	EXPECT_TRUE(fs::exists(modsDirectory / "second" / "mod.json"));

	// no staging or backup leftovers
	EXPECT_EQ(std::distance(fs::directory_iterator(modsDirectory), fs::directory_iterator()), 2);
}

TEST_F(ModInstallerTest, replacesInstalledVersion)
{
	ModInstaller installer(modsDirectory);
	fs::create_directories(modsDirectory / "Mod");
	std::ofstream(modsDirectory / "Mod" / "old.txt") << "old";

	const auto archive = createArchive("mod.zip", {{"mod/mod.json", "new"}});
	EXPECT_EQ(installer.installMod("mod", archive, {}).error, ModInstaller::EError::NONE);
	EXPECT_EQ(readFile(modsDirectory / "mod" / "mod.json"), "new");
	EXPECT_FALSE(fs::exists(modsDirectory / "Mod" / "old.txt"));
}

TEST_F(ModInstallerTest, keepsInstalledVersionOnFailure)
{
	ModInstaller installer(modsDirectory);
	fs::create_directories(modsDirectory / "mod");
	std::ofstream(modsDirectory / "mod" / "mod.json") << "old";

	const auto archive = createArchive("mod.zip", {{"mod/readme.txt", ""}});
	EXPECT_EQ(installer.installMod("mod", archive, {}).error, ModInstaller::EError::ARCHIVE_INVALID);
	EXPECT_EQ(installer.installMod("mod", directory / "missing.zip", {}).error, ModInstaller::EError::ARCHIVE_MISSING);
	EXPECT_EQ(readFile(modsDirectory / "mod" / "mod.json"), "old");
}

TEST_F(ModInstallerTest, rejectsModIDsThatLeaveModsDirectory)
{
	ModInstaller installer(modsDirectory);
	const auto archive = createArchive("mod.zip", {{"mod/mod.json", "{}"}});

	for(const std::string modID : {"", "..", "../mod", "a/b", "a\\b", ".hidden", "hota.submod"})
		EXPECT_EQ(installer.installMod(modID, archive, {}).error, ModInstaller::EError::INVALID_MOD_ID) << modID;

	EXPECT_TRUE(ModInstaller::isValidModID("hota"));
	EXPECT_TRUE(ModInstaller::isValidModID("wake-of-gods"));
}

TEST_F(ModInstallerTest, removesOnlyDirectChildrenOfModsDirectory)
{
	ModInstaller installer(modsDirectory);
	fs::create_directories(modsDirectory / "mod" / "nested");
	fs::create_directories(directory / "outside");

	EXPECT_FALSE(installer.removeModDirectory(modsDirectory / "mod" / "nested"));
	EXPECT_FALSE(installer.removeModDirectory(directory / "outside"));
	EXPECT_FALSE(installer.removeModDirectory(modsDirectory / ".." / "outside"));
	EXPECT_TRUE(installer.removeModDirectory(modsDirectory / "mod"));

	EXPECT_TRUE(fs::exists(directory / "outside"));
	EXPECT_FALSE(fs::exists(modsDirectory / "mod"));
}

}
