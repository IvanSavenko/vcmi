/*
 * ModInstallTaskTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"

#ifdef ENABLE_LIBCURL

#include "../network/TestHttpServer.h"

#include "../../lib/filesystem/CZipSaver.h"
#include "../../lib/modding/ModInstallTask.h"
#include "../../lib/modding/ModManager.h"

namespace test
{

namespace fs = boost::filesystem;

static std::string createArchive(const fs::path & path, const std::string & modDirectory)
{
	{
		CZipSaver saver(std::make_shared<CDefaultIOApi>(), path);
		saver.addFile(modDirectory + "/mod.json")->write(reinterpret_cast<const ui8 *>("{}"), 2);
	}
	std::ifstream stream(path.c_str(), std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(stream), {});
}

TEST(ModInstallTaskTest, downloadsAndInstallsMods)
{
	const auto directory = fs::current_path() / fs::unique_path("vcmi-install-task-%%%%-%%%%-%%%%");
	fs::create_directories(directory / "Mods");

	TestHttpServer server;
	server.setFile("/good.zip", createArchive(directory / "good.zip", "good"));
	server.setFile("/broken.zip", "not a zip");

	const auto repositoryMod = [](const std::string & url)
	{
		JsonNode mod;
		mod["name"].String() = "repository mod";
		mod["modType"].String() = "Mechanics";
		mod["download"].String() = url;
		return mod;
	};

	JsonNode repository;
	repository["test-task-good"] = repositoryMod(server.url("/good.zip"));
	repository["test-task-broken"] = repositoryMod(server.url("/broken.zip"));
	repository["test-task-missing"] = repositoryMod(server.url("/missing.zip"));
	ModManager mods(repository, true);

	ModInstallTask task(mods.getModsStorage(), {"test-task-good", "test-task-broken", "test-task-missing"}, directory / "downloads", ModInstaller(directory / "Mods"));

	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
	while(!task.isFinished() && std::chrono::steady_clock::now() < deadline)
	{
		task.poll();
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	ASSERT_TRUE(task.isFinished());
	EXPECT_EQ(task.getInstalledMods(), TModList({"test-task-good"}));
	EXPECT_EQ(task.getFailedDownloads(), TModList({"test-task-missing"}));
	ASSERT_EQ(task.getFailedInstalls().size(), 1);
	EXPECT_EQ(task.getFailedInstalls().at("test-task-broken").error, ModInstaller::EError::ARCHIVE_INVALID);
	EXPECT_TRUE(fs::exists(directory / "Mods" / "test-task-good" / "mod.json"));
	// downloaded archives are removed after installation
	EXPECT_TRUE(fs::is_empty(directory / "downloads"));

	fs::remove_all(directory);
}

}

#endif
