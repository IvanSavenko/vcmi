/*
 * BattleAISettings.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

/// Settings of BattleAI, mostly trading quality of its decisions for their speed. Loaded from
/// config/ai/battleai/battleai-settings.json for a type of AI and game difficulty, defaults match the "base" entries
struct BattleAISettings
{
	bool useSpells = true;
	/// Rounds of combat simulated to evaluate an attack
	int simulationTurns = 2;
	/// Chance in percent to consider casting on a turn of our unit after the first one in a round
	int spellCastChance = 100;
	/// Casts with the best direct effect that are evaluated with the following action of the active unit, 0 for all
	size_t topCasts = 0;
	/// Best attacks that are evaluated also as attacks after waiting, -1 for all
	int waitedAttacks = -1;
	/// Whether a unit that can attack also considers moving towards enemies it can not reach this turn
	bool moveTowardsUnreachableWithAttack = true;
	/// Turns for which a unit avoids positions that block the way of our stronger units, 0 disables the check
	int blockingCheckTurns = 2;
	/// Whether damage between all units is estimated again after a simulated cast, and not only of units it changed
	bool recomputeAllDamageAfterCast = false;
	/// Strength of our army against the enemy one above which settings of the lowest difficulty are used, 0 disables it
	double lopsidedStrengthRatio = 0;

	/// Settings of given AI type ("enemy", "neutral" or "autocombat") for given game difficulty
	static BattleAISettings load(const std::string & aiType, int difficulty);
};
