/*
 * GlobalLobbyLoginWindow.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../windows/CWindowObject.h"

class CLabel;
class CTextBox;
class CTextInput;
class CToggleButton;
class CToggleGroup;
class FilledTexturePlayerColored;
class TransparentFilledRectangle;
class CButton;

class GlobalLobbyLoginWindow : public CWindowObject
{
	enum class Mode
	{
		CREATE_GUEST = 0,
		SIGN_IN = 1, ///< sign in via account on forum
		LOGIN = 2, ///< log in with account stored on this device
	};

	enum class Stage
	{
		IDLE,
		CONNECTING,
		WAITING_FOR_BROWSER, ///< sign-in page is open in browser
		CHOOSING_NAME, ///< identity confirmed by forum, but its name can not be used in lobby
		LOGGING_OUT,
	};

	Stage stage = Stage::IDLE;
	bool logoutEverywhere = false;

	std::shared_ptr<FilledTexturePlayerColored> filledBackground;
	std::shared_ptr<CLabel> labelTitle;
	std::shared_ptr<CLabel> labelUsernameTitle;
	std::shared_ptr<CLabel> labelUsername;
	std::shared_ptr<CTextBox> labelSignIn;
	std::shared_ptr<CTextBox> labelStatus;
	std::shared_ptr<TransparentFilledRectangle> backgroundUsername;
	std::shared_ptr<CTextInput> inputUsername;
	std::shared_ptr<CToggleButton> checkboxLinkGuest;
	std::shared_ptr<CLabel> labelLinkGuest;

	std::shared_ptr<CButton> buttonLogin;
	std::shared_ptr<CButton> buttonClose;
	std::shared_ptr<CButton> buttonLogout;
	std::shared_ptr<CButton> buttonLogoutEverywhere;
	std::shared_ptr<CToggleGroup> toggleMode;

	Mode getMode() const;
	void updateWidgets();
	void onClose();
	void onLogin();
	void onLogout(bool everywhere);
	void setStatus(const std::string & textID, const std::string & argument = "");

public:
	GlobalLobbyLoginWindow();

	void onConnectionSuccess();
	void onLoginSuccess();
	void onConnectionFailed(const std::string & reason);
	void onAuthStarted();
	void onAuthNameRequired(const std::string & suggestedName, const std::string & reason);
};
