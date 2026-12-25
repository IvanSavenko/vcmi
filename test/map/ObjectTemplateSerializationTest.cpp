/*
 * ObjectTemplateSerializationTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "../../lib/GameLibrary.h"
#include "../../lib/TerrainHandler.h"
#include "../../lib/json/JsonNode.h"
#include "../../lib/mapObjects/ObjectTemplate.h"
#include "../../lib/modding/IdentifierResolver.h"
#include "../../lib/serializer/CMemorySerializer.h"

namespace
{
ObjectTemplate makeTemplate()
{
	const std::string text = R"({
		"animation" : "test.def",
		"editorAnimation" : "testEditor.def",
		"allowedTerrains" : [ "grass", "dirt" ],
		"mask" : [ "VVB", "BBA" ]
	})";

	JsonNode node(text.data(), text.size(), "ObjectTemplateSerializationTest");
	node.setModScope("core");
	ObjectTemplate result;
	InstantIdentifierResolver resolver(*LIBRARY->identifiers());
	result.readJson(node, resolver, true);
	result.stringID = "test";
	result.id = Obj::RESOURCE;
	result.subid = 0;
	return result;
}

std::vector<std::byte> serializeTemplate(ObjectTemplate & objectTemplate)
{
	CMemorySerializer serializer;
	serializer.oser & objectTemplate;
	return serializer.extractBuffer();
}
}

TEST(ObjectTemplateSerializationTest, layoutMatchesFormerContainers)
{
	ObjectTemplate objectTemplate = makeTemplate();

	// tiles as std::vector<std::vector<ui8>> of rows, terrains as std::set, editor animation as plain AnimationPath
	std::vector<std::vector<ui8>> rows(objectTemplate.getHeight(), std::vector<ui8>(objectTemplate.getWidth()));
	for(ui32 y = 0; y < objectTemplate.getHeight(); ++y)
		for(ui32 x = 0; x < objectTemplate.getWidth(); ++x)
			rows[y][x] = (objectTemplate.isVisibleAt(x, y) ? 1 : 0) | (objectTemplate.isVisitableAt(x, y) ? 2 : 0) | (objectTemplate.isBlockedAt(x, y) ? 4 : 0);

	std::set<TerrainId> terrains;
	for(TerrainId terrain = TerrainId(0); terrain.getNum() < static_cast<int>(LIBRARY->terrainTypeHandler->size()); ++terrain)
		if(objectTemplate.canBePlacedAt(terrain))
			terrains.insert(terrain);
	ASSERT_EQ(2, terrains.size());

	CMemorySerializer expected;
	bool anyLandTerrain = objectTemplate.canBePlacedAtAnyTerrain();
	expected.oser & rows;
	expected.oser & terrains;
	expected.oser & anyLandTerrain;
	expected.oser & objectTemplate.animationFile;
	expected.oser & objectTemplate.stringID;
	expected.oser & objectTemplate.id;
	objectTemplate.subid.serializeIdentifier(expected.oser, objectTemplate.id);
	expected.oser & objectTemplate.printPriority;
	expected.oser & objectTemplate.getEditorAnimationFile();

	EXPECT_EQ(expected.extractBuffer(), serializeTemplate(objectTemplate));
}

TEST(ObjectTemplateSerializationTest, loadedTemplateMatchesOriginal)
{
	ObjectTemplate original = makeTemplate();

	CMemorySerializer loader(serializeTemplate(original));
	ObjectTemplate loaded;
	loader.iser & loaded;
	EXPECT_TRUE(loader.isFullyRead());

	ASSERT_EQ(original.getWidth(), loaded.getWidth());
	ASSERT_EQ(original.getHeight(), loaded.getHeight());
	for(ui32 y = 0; y < original.getHeight(); ++y)
	{
		for(ui32 x = 0; x < original.getWidth(); ++x)
		{
			EXPECT_EQ(original.isVisibleAt(x, y), loaded.isVisibleAt(x, y));
			EXPECT_EQ(original.isVisitableAt(x, y), loaded.isVisitableAt(x, y));
			EXPECT_EQ(original.isBlockedAt(x, y), loaded.isBlockedAt(x, y));
			EXPECT_EQ(original.getDrawLayerAt(x, y), loaded.getDrawLayerAt(x, y));
		}
	}
	EXPECT_EQ(original.getBlockedOffsets(), loaded.getBlockedOffsets());
	EXPECT_TRUE(std::is_sorted(loaded.getBlockedOffsets().begin(), loaded.getBlockedOffsets().end()));
	EXPECT_EQ(original.getVisitableOffset(), loaded.getVisitableOffset());
	EXPECT_EQ(original.getEditorAnimationFile().getName(), loaded.getEditorAnimationFile().getName());
	EXPECT_FALSE(loaded.getEditorAnimationFile().empty());
	EXPECT_EQ(original.getTotalAllowedTerrains(), loaded.getTotalAllowedTerrains());
}
