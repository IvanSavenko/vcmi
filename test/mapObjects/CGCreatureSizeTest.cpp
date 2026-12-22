/*
 * CGCreatureSizeTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "../game/GameStateTest.h"

#include "../../lib/CStack.h"
#include "../../lib/GameLibrary.h"
#include "../../lib/IGameSettings.h"
#include "../../lib/mapObjectConstructors/AObjectTypeHandler.h"
#include "../../lib/mapObjectConstructors/CObjectClassesHandler.h"
#include "../../lib/mapObjects/CGCreature.h"

class CGCreatureSizeTest : public GameStateTest
{
protected:
	/// Count of random-sized Pikemen stack with provided target AI value
	int rollCount(int32_t targetAIValue)
	{
		auto & handler = LIBRARY->objtypeh->getHandlerFor(Obj::MONSTER, CreatureID(0));
		auto monster = std::dynamic_pointer_cast<CGCreature>(handler.create(gameState.get(), nullptr));
		monster->putStack(SlotID(0), std::make_unique<CStackInstance>(gameState.get()));
		monster->targetAIValue = targetAIValue;

		GameRandomizer randomizer(*gameState);
		monster->initObj(randomizer);
		return monster->getStack(SlotID(0)).getCount();
	}
};

TEST_F(CGCreatureSizeTest, sizeMatchesTargetAIValue)
{
	startTestGame();

	const int pikemanValue = CreatureID(0).toCreature()->getAIValue();
	const int growthCap = gameState->getSettings().getInteger(EGameSettings::CREATURES_WEEKLY_GROWTH_CAP);

	EXPECT_EQ(rollCount(pikemanValue * 25), 25);
	EXPECT_EQ(rollCount(pikemanValue * 25 + pikemanValue / 2), 25);
	EXPECT_EQ(rollCount(1), 1);
	EXPECT_EQ(rollCount(999999), std::min(999999 / pikemanValue, growthCap));
}
