/*
 * CGArtifactPickupTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "../quest/QuestTest.h"
#include "../mock/TinyH3MBuilder.h"

#include "../../lib/CPlayerState.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/mapObjects/MiscObjects.h"

namespace
{
const int3 heroPos(5, 5, 0);
const int3 artifactPos(6, 5, 0);
}

class CGArtifactPickupTest : public QuestTest
{
protected:
	CGArtifact * startWithArtifact()
	{
		TinyH3M::TinyH3MBuilder builder(EMapFormat::SOD);
		builder.size(36, false)
			.playerActive(PlayerColor(0))
			.hero(heroPos, HeroTypeID(0), PlayerColor(0))
			.artifact(artifactPos, ArtifactID(7));
		startWithMap(std::move(builder));
		return findFirst<CGArtifact>();
	}

	int gold() const
	{
		return gameState()->getPlayerState(PlayerColor(0))->resources[GameResID::GOLD];
	}
};

TEST_F(CGArtifactPickupTest, HeroWithoutRequiredSkillIsRefused)
{
	auto * artifact = startWithArtifact();
	ASSERT_NE(artifact, nullptr);
	auto * hero = findHeroAt(heroPos);
	ASSERT_EQ(hero->getSecSkillLevel(SecondarySkill::WISDOM), 0);
	artifact->pickupSkill = SecondarySkill::WISDOM;

	visit(hero, artifact);

	EXPECT_TRUE(gameEvents().blockingDialogs.empty());
	ASSERT_FALSE(gameEvents().infoWindows.empty());
	ASSERT_FALSE(gameEvents().infoWindows.back().components.empty());
	EXPECT_EQ(gameEvents().infoWindows.back().components.front().type, ComponentType::SEC_SKILL);
}

TEST_F(CGArtifactPickupTest, PlayerWithoutResourcesIsRefused)
{
	auto * artifact = startWithArtifact();
	ASSERT_NE(artifact, nullptr);
	artifact->pickupCost[GameResID::GOLD] = gold() + 1;

	visit(findHeroAt(heroPos), artifact);

	EXPECT_TRUE(gameEvents().blockingDialogs.empty());
	ASSERT_FALSE(gameEvents().infoWindows.empty());
	EXPECT_EQ(gameEvents().infoWindows.back().components.front().type, ComponentType::RESOURCE);
}

TEST_F(CGArtifactPickupTest, PaymentIsTakenOnlyAfterAcceptance)
{
	auto * artifact = startWithArtifact();
	ASSERT_NE(artifact, nullptr);
	auto * hero = findHeroAt(heroPos);
	gameEvents().giveResource(PlayerColor(0), GameResID::GOLD, 2000);
	artifact->pickupCost[GameResID::GOLD] = 2000;
	const int initialGold = gold();

	visit(hero, artifact);
	ASSERT_EQ(gameEvents().blockingDialogs.size(), 1u);
	EXPECT_EQ(gold(), initialGold);

	answerDialog(hero, 1);
	EXPECT_EQ(gold(), initialGold - 2000);
	ASSERT_FALSE(gameEvents().infoWindows.empty());
	EXPECT_EQ(gameEvents().infoWindows.back().components.front().type, ComponentType::ARTIFACT);
}
