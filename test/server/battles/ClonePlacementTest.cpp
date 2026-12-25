/*
 * ClonePlacementTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "BattleTestFixture.h"

namespace
{
const CreatureID pikeman(0);
const CreatureID cavalier(10); // two-hex
}

/// Clone appears where H3 puts it: searching outwards from the original, towards the side it faces first
class ClonePlacementTest : public BattleTestFixture
{
public:
	void SetUp() override
	{
		BattleTestFixture::SetUp();
		startGame();
		startBattle();
	}
};

TEST_F(ClonePlacementTest, OneHexUnitIsClonedOnDiagonalInFrontOfIt)
{
	const BattleHex position(7, 5);
	CStack * attacker = addStack(BattleSide::ATTACKER, pikeman, position, 10);
	CStack * defender = addStack(BattleSide::DEFENDER, pikeman, BattleHex(12, 5), 10);

	EXPECT_EQ(battle()->getCloneHex(attacker), position.cloneInDirection(BattleHex::TOP_RIGHT));
	EXPECT_EQ(battle()->getCloneHex(defender), BattleHex(12, 5).cloneInDirection(BattleHex::TOP_LEFT));
}

TEST_F(ClonePlacementTest, HorizontalNeighboursAreSkippedOnFirstRing)
{
	const BattleHex position(7, 5);
	CStack * original = addStack(BattleSide::ATTACKER, pikeman, position, 10);
	for(auto direction : {BattleHex::TOP_RIGHT, BattleHex::BOTTOM_RIGHT, BattleHex::BOTTOM_LEFT, BattleHex::TOP_LEFT})
		addStack(BattleSide::DEFENDER, pikeman, position.cloneInDirection(direction), 1);

	// on the second ring the search jumps over the unit blocking the first diagonal
	const BattleHex expected = position.cloneInDirection(BattleHex::TOP_RIGHT).cloneInDirection(BattleHex::TOP_RIGHT);
	EXPECT_EQ(battle()->getCloneHex(original), expected);
}

TEST_F(ClonePlacementTest, TwoHexUnitIsSearchedFromItsTail)
{
	const BattleHex position(8, 5);
	CStack * original = addStack(BattleSide::ATTACKER, cavalier, position, 10);
	const BattleHex tail = original->occupiedHex();

	const BattleHex expected = tail.cloneInDirection(BattleHex::TOP_RIGHT).cloneInDirection(BattleHex::RIGHT);
	const BattleHex result = battle()->getCloneHex(original);
	EXPECT_EQ(result, expected);
	EXPECT_EQ(battle::Unit::occupiedHex(result, true, BattleSide::ATTACKER), tail.cloneInDirection(BattleHex::TOP_RIGHT));
}

TEST_F(ClonePlacementTest, NoRoomWithinTenHexesFailsTheClone)
{
	const BattleHex position(7, 5);
	CStack * original = addStack(BattleSide::ATTACKER, pikeman, position, 10);
	for(int x = 1; x < GameConstants::BFIELD_WIDTH - 1; ++x)
		for(int y = 0; y < GameConstants::BFIELD_HEIGHT; ++y)
			if(BattleHex(x, y) != position && !battle()->battleGetUnitByPos(BattleHex(x, y), false))
				addStack(BattleSide::DEFENDER, pikeman, BattleHex(x, y), 1);

	EXPECT_FALSE(battle()->getCloneHex(original).isValid());
}
