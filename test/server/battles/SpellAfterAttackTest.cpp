/*
 * SpellAfterAttackTest.cpp, part of VCMI engine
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
const CreatureID dragonFly(105); // casts Weakness after every attack
const CreatureID pikeman(0);
}

/// A spell cast after attack, such as Weakness of Dragon Flies, is not cast again on a unit that is already under it
class SpellAfterAttackTest : public BattleTestFixture
{
public:
	void SetUp() override
	{
		BattleTestFixture::SetUp();
		startGame();
		startBattle();
	}
};

TEST_F(SpellAfterAttackTest, SpellIsNotRecastOnAffectedUnit)
{
	// large enough to survive retaliation, which can not be blocked since the flies also dispel helpful effects
	CStack * target = addStack(BattleSide::DEFENDER, pikeman, BattleHex(rightHex), 1000);
	CStack * flies = addStack(BattleSide::ATTACKER, dragonFly, BattleHex(leftHex), 1000);

	ASSERT_TRUE(attack(flies, target->getPosition()));
	ASSERT_EQ(server.castsOf(SpellID::WEAKNESS).size(), 1u);

	ASSERT_TRUE(attack(flies, target->getPosition()));
	EXPECT_EQ(server.castsOf(SpellID::WEAKNESS).size(), 1u) << "target is still weakened";
}

TEST_F(SpellAfterAttackTest, SpellIsCastAgainAfterItWoreOff)
{
	// large enough to survive retaliation, which can not be blocked since the flies also dispel helpful effects
	CStack * target = addStack(BattleSide::DEFENDER, pikeman, BattleHex(rightHex), 1000);
	CStack * flies = addStack(BattleSide::ATTACKER, dragonFly, BattleHex(leftHex), 1000);

	ASSERT_TRUE(attack(flies, target->getPosition()));
	ASSERT_EQ(server.castsOf(SpellID::WEAKNESS).size(), 1u);

	target->removeBonusesRecursive(Selector::source(BonusSource::SPELL_EFFECT, BonusSourceID(SpellID(SpellID::WEAKNESS))));

	ASSERT_TRUE(attack(flies, target->getPosition()));
	EXPECT_EQ(server.castsOf(SpellID::WEAKNESS).size(), 2u);
}
