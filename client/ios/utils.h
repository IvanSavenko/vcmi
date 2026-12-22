/*
 * utils.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

namespace iOS_utils
{
double screenScale();

void showLoadingIndicator();
void hideLoadingIndicator();

void hapticFeedback();

/// Opens URL in browser sheet over the game, which closes once page navigates to vcmi:// URL
void openWebAuthenticationSession(const std::string & url);
}
