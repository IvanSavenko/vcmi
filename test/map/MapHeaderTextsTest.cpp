/*
 * MapHeaderTextsTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "../../lib/mapping/CMapHeader.h"
#include "../../lib/serializer/CMemorySerializer.h"
#include "../../lib/texts/Languages.h"

namespace
{
std::vector<std::byte> serializeHeader(CMapHeader & header)
{
	CMemorySerializer serializer;
	serializer.oser & header;
	return serializer.extractBuffer();
}

std::string otherLanguage()
{
	const std::string english = Languages::getLanguageOptions(Languages::ELanguages::ENGLISH).identifier;
	return Languages::getPreferredLanguage() == english ? std::string("polish") : english;
}
}

TEST(MapHeaderTextsTest, loadingKeepsTextsOfServer)
{
	CMapHeader header;
	// texts registered by map loader in language of the server, while client prefers another one
	mapRegisterLocalizedString("core", header, TextIdentifier("map.test.name"), "server text", otherLanguage());
	header.translations[Languages::getPreferredLanguage()]["map.test.name"].String() = "client text";

	const auto saved = serializeHeader(header);

	CMemorySerializer loader(saved);
	CMapHeader loaded;
	loader.iser & loaded;

	EXPECT_EQ(saved, serializeHeader(loaded));
	EXPECT_EQ("server text", loaded.texts->translateString(TextIdentifier("map.test.name")));
	EXPECT_EQ("client text", loaded.createLocalizedTexts()->translateString(TextIdentifier("map.test.name")));
}

TEST(MapHeaderTextsTest, customNameDropsTranslations)
{
	CMapHeader header;
	header.translations[Languages::getPreferredLanguage()]["map.town.town_1.name"].String() = "name from older save";

	mapRegisterCustomName(header, TextIdentifier("map.town.town_1.name"), "new name");

	EXPECT_EQ("new name", header.texts->translateString(TextIdentifier("map.town.town_1.name")));
	EXPECT_FALSE(header.createLocalizedTexts()->identifierExists(TextIdentifier("map.town.town_1.name")));
}
