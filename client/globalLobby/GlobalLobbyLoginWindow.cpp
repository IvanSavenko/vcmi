/*
 * GlobalLobbyLoginWindow.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"
#include "GlobalLobbyLoginWindow.h"

#include "GlobalLobbyClient.h"

#include "../CServerHandler.h"
#include "../GameEngine.h"
#include "../GameInstance.h"
#include "../gui/Shortcut.h"
#include "../widgets/Buttons.h"
#include "../widgets/CTextInput.h"
#include "../widgets/Images.h"
#include "../widgets/GraphicalPrimitiveCanvas.h"
#include "../widgets/MiscWidgets.h"
#include "../widgets/TextControls.h"

#include "../../lib/CConfigHandler.h"
#include "../../lib/texts/CGeneralTextHandler.h"
#include "../../lib/texts/MetaString.h"
#include "../../lib/GameLibrary.h"

GlobalLobbyLoginWindow::GlobalLobbyLoginWindow()
	: CWindowObject(BORDERED)
{
	OBJECT_CONSTRUCTION;

	const auto & lobby = GAME->server().getGlobalLobby();
	bool hasAccount = !lobby.getAccountID().empty();
	bool hasGuestAccount = hasAccount && lobby.getAccountProvider().empty();

	pos.w = 420;
	pos.h = 240;

	MetaString loginAs;
	loginAs.appendTextID("vcmi.lobby.login.as");
	loginAs.replaceRawString(lobby.getAccountDisplayName());

	MetaString linkGuest;
	linkGuest.appendTextID("vcmi.lobby.login.linkGuest");
	linkGuest.replaceRawString(lobby.getAccountDisplayName());

	filledBackground = std::make_shared<FilledTexturePlayerColored>(Rect(0, 0, pos.w, pos.h));
	labelTitle = std::make_shared<CLabel>( pos.w / 2, 20, FONT_BIG, ETextAlignment::CENTER, Colors::YELLOW, LIBRARY->generaltexth->translate("vcmi.lobby.login.title"));
	labelUsernameTitle = std::make_shared<CLabel>( 10, 70, FONT_MEDIUM, ETextAlignment::TOPLEFT, Colors::WHITE, LIBRARY->generaltexth->translate("vcmi.lobby.login.username"));
	labelUsername = std::make_shared<CLabel>( 10, 70, FONT_MEDIUM, ETextAlignment::TOPLEFT, Colors::WHITE, loginAs.toString(&GAME->translator()), 400);
	labelSignIn = std::make_shared<CTextBox>(LIBRARY->generaltexth->translate("vcmi.lobby.login.signInDescription"), Rect(10, 68, 400, 45), 0, FONT_SMALL, ETextAlignment::TOPLEFT, Colors::WHITE);
	backgroundUsername = std::make_shared<TransparentFilledRectangle>(Rect(10, 95, 400, 20), ColorRGBA(0,0,0,128), ColorRGBA(64,64,64,64));
	inputUsername = std::make_shared<CTextInput>(Rect(15, 98, 390, 16), FONT_SMALL, ETextAlignment::CENTERLEFT, true);
	checkboxLinkGuest = std::make_shared<CToggleButton>(Point(10, 118), AnimationPath::builtin("lobby/checkboxSmall"), CButton::tooltip());
	labelLinkGuest = std::make_shared<CLabel>( 34, 120, FONT_SMALL, ETextAlignment::TOPLEFT, Colors::WHITE, linkGuest.toString(&GAME->translator()), 370);
	buttonLogout = std::make_shared<CButton>(Point(10, 100), AnimationPath::builtin("GSPBUT2"), CButton::tooltip(), [this](){ onLogout(false); });
	buttonLogoutEverywhere = std::make_shared<CButton>(Point(146, 100), AnimationPath::builtin("GSPBUT2"), CButton::tooltip(), [this](){ onLogout(true); });
	buttonLogin = std::make_shared<CButton>(Point(10, 200), AnimationPath::builtin("MuBchck"), CButton::tooltip(), [this](){ onLogin(); }, EShortcut::GLOBAL_ACCEPT);
	buttonClose = std::make_shared<CButton>(Point(346, 200), AnimationPath::builtin("MuBcanc"), CButton::tooltip(), [this](){ onClose(); }, EShortcut::GLOBAL_CANCEL);
	labelStatus = std::make_shared<CTextBox>( "", Rect(15, 145, 390, 50), 1, FONT_SMALL, ETextAlignment::TOPLEFT, Colors::WHITE);

	buttonLogout->setTextOverlay(LIBRARY->generaltexth->translate("vcmi.lobby.login.logout"), EFonts::FONT_SMALL, Colors::YELLOW);
	buttonLogoutEverywhere->setTextOverlay(LIBRARY->generaltexth->translate("vcmi.lobby.login.logoutEverywhere"), EFonts::FONT_SMALL, Colors::YELLOW);
	checkboxLinkGuest->setSelectedSilent(hasGuestAccount);

	auto buttonRegister = std::make_shared<CToggleButton>(Point(10, 40),  AnimationPath::builtin("GSPBUT2"), CButton::tooltip(), 0);
	auto buttonSignIn = std::make_shared<CToggleButton>(Point(146, 40), AnimationPath::builtin("GSPBUT2"), CButton::tooltip(), 0);
	auto buttonLoginMode = std::make_shared<CToggleButton>(Point(282, 40), AnimationPath::builtin("GSPBUT2"), CButton::tooltip(), 0);
	buttonRegister->setTextOverlay(LIBRARY->generaltexth->translate("vcmi.lobby.login.create"), EFonts::FONT_SMALL, Colors::YELLOW);
	buttonSignIn->setTextOverlay(LIBRARY->generaltexth->translate("vcmi.lobby.login.signIn"), EFonts::FONT_SMALL, Colors::YELLOW);
	buttonLoginMode->setTextOverlay(LIBRARY->generaltexth->translate("vcmi.lobby.login.login"), EFonts::FONT_SMALL, Colors::YELLOW);

	toggleMode = std::make_shared<CToggleGroup>(nullptr);
	toggleMode->addToggle(static_cast<int>(Mode::CREATE_GUEST), buttonRegister);
	toggleMode->addToggle(static_cast<int>(Mode::SIGN_IN), buttonSignIn);
	toggleMode->addToggle(static_cast<int>(Mode::LOGIN), buttonLoginMode);
	toggleMode->setSelected(static_cast<int>(hasAccount ? Mode::LOGIN : Mode::CREATE_GUEST));
	toggleMode->addCallback([this](int index){ updateWidgets(); });

	filledBackground->setPlayerColor(PlayerColor(1));
	inputUsername->setCallback([this](const std::string & text)
	{
		this->buttonLogin->block(text.empty());
	});

	updateWidgets();
	center();
}

GlobalLobbyLoginWindow::Mode GlobalLobbyLoginWindow::getMode() const
{
	return static_cast<Mode>(toggleMode->getSelected());
}

void GlobalLobbyLoginWindow::updateWidgets()
{
	const auto & lobby = GAME->server().getGlobalLobby();
	bool hasAccount = !lobby.getAccountID().empty();
	bool hasGuestAccount = hasAccount && lobby.getAccountProvider().empty();
	bool busy = stage == Stage::CONNECTING || stage == Stage::LOGGING_OUT;
	bool nameInput = (getMode() == Mode::CREATE_GUEST && stage == Stage::IDLE) || stage == Stage::CHOOSING_NAME;
	bool linkOption = getMode() == Mode::SIGN_IN && hasGuestAccount && stage == Stage::IDLE;

	auto show = [](const std::shared_ptr<CIntObject> & widget, bool visible)
	{
		if(visible)
			widget->enable();
		else
			widget->disable();
	};

	show(inputUsername, nameInput);
	show(backgroundUsername, nameInput);
	show(labelUsernameTitle, nameInput);
	show(labelUsername, getMode() == Mode::LOGIN);
	show(labelSignIn, getMode() == Mode::SIGN_IN && stage != Stage::CHOOSING_NAME);
	show(checkboxLinkGuest, linkOption);
	show(labelLinkGuest, linkOption);
	show(buttonLogout, getMode() == Mode::LOGIN);
	show(buttonLogoutEverywhere, getMode() == Mode::LOGIN && !lobby.getAccountProvider().empty());

	buttonLogout->block(busy);
	buttonLogoutEverywhere->block(busy);
	buttonClose->block(busy);
	buttonLogin->block(busy || (nameInput && inputUsername->getText().empty()));

	for(const auto & [id, toggle] : toggleMode->buttons)
		toggle->setEnabled(stage == Stage::IDLE && (id != static_cast<int>(Mode::LOGIN) || hasAccount));

	redraw();
}

void GlobalLobbyLoginWindow::setStatus(const std::string & textID, const std::string & argument)
{
	MetaString formatter;
	formatter.appendTextID(textID);
	formatter.replaceRawString(argument);
	labelStatus->setText(formatter.toString(&GAME->translator()));
}

void GlobalLobbyLoginWindow::onClose()
{
	close();
	// TODO: abort ongoing connection attempt, if any
}

void GlobalLobbyLoginWindow::onLogin()
{
	auto & lobby = GAME->server().getGlobalLobby();

	if(stage == Stage::WAITING_FOR_BROWSER)
	{
		lobby.openAuthPage();
		return;
	}

	if(stage == Stage::CHOOSING_NAME)
	{
		lobby.sendClientAuthChooseName(inputUsername->getText());
		return;
	}

	stage = Stage::CONNECTING;
	setStatus("vcmi.lobby.login.connecting");
	updateWidgets();

	if(!lobby.isConnected())
		lobby.connect();
	else
		onConnectionSuccess();
}

void GlobalLobbyLoginWindow::onLogout(bool everywhere)
{
	auto & lobby = GAME->server().getGlobalLobby();

	stage = Stage::LOGGING_OUT;
	logoutEverywhere = everywhere;
	setStatus("vcmi.lobby.login.connecting");
	updateWidgets();

	if(!lobby.isConnected())
		lobby.connect();
	else
		onConnectionSuccess();
}

void GlobalLobbyLoginWindow::onConnectionSuccess()
{
	auto & lobby = GAME->server().getGlobalLobby();

	if(stage == Stage::LOGGING_OUT)
	{
		lobby.sendClientLogout(logoutEverywhere);
		close();
		lobby.activateInterface();
		return;
	}

	if(getMode() == Mode::CREATE_GUEST)
		lobby.sendClientRegister(inputUsername->getText());
	else if(getMode() == Mode::SIGN_IN)
		lobby.sendClientAuthStart("forum", checkboxLinkGuest->isSelected() && lobby.getAccountProvider().empty() && !lobby.getAccountID().empty());
	else
		lobby.sendClientLogin();
}

void GlobalLobbyLoginWindow::onAuthStarted()
{
	stage = Stage::WAITING_FOR_BROWSER;
	setStatus("vcmi.lobby.login.waitingForBrowser");
	updateWidgets();
}

void GlobalLobbyLoginWindow::onAuthNameRequired(const std::string & suggestedName, const std::string & reason)
{
	stage = Stage::CHOOSING_NAME;
	inputUsername->setText(suggestedName);
	setStatus("vcmi.lobby.login.chooseName", reason);
	updateWidgets();
}

void GlobalLobbyLoginWindow::onLoginSuccess()
{
	close();
	GAME->server().getGlobalLobby().activateInterface();
}

void GlobalLobbyLoginWindow::onConnectionFailed(const std::string & reason)
{
	stage = Stage::IDLE;
	setStatus("vcmi.lobby.login.error", reason);
	updateWidgets();
}
