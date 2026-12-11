/*
 * ModRepositoryLoaderTest.cpp, part of VCMI engine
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

#include "../../lib/modding/ModRepositoryLoader.h"

namespace test
{

TEST(ModRepositoryLoaderTest, mergesIndexWithSeparateModFiles)
{
	const auto directory = boost::filesystem::current_path() / boost::filesystem::unique_path("vcmi-repository-%%%%-%%%%-%%%%");

	TestHttpServer server;
	server.setFile("/index.json", R"({ "availableMods" : {
		"First" : { "name" : "First mod", "modType" : "Mechanics" },
		"second" : ")" + server.url("/second.json") + R"(",
		"../escape" : { "mod" : ")" + server.url("/escape.json") + R"(" }
	}})");
	server.setFile("/second.json", R"({ "name" : "Second mod", "modType" : "Mechanics", "version" : "2.0" })");
	server.setFile("/escape.json", R"({ "name" : "Escape", "modType" : "Mechanics" })");

	ModRepositoryLoader loader({server.url("/index.json"), server.url("/missing.json")}, false, directory);

	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
	while(!loader.isFinished() && std::chrono::steady_clock::now() < deadline)
	{
		loader.poll();
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	ASSERT_TRUE(loader.isFinished());
	const auto & result = loader.getResult();
	EXPECT_EQ(result["first"]["name"].String(), "First mod");
	EXPECT_EQ(result["second"]["name"].String(), "Second mod");
	EXPECT_EQ(result["second"]["version"].String(), "2.0");
	EXPECT_TRUE(result["../escape"].isNull());
	EXPECT_EQ(loader.getErrors().size(), 1); // missing.json
	EXPECT_FALSE(boost::filesystem::exists(directory.parent_path() / "escape.json"));

	boost::filesystem::remove_all(directory);
}

}

#endif
