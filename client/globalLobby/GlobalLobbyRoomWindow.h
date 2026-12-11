/*
 * GlobalLobbyRoomWindow.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../windows/CWindowObject.h"
#include "GlobalLobbyDefines.h"
#include "../../lib/modding/ModVerificationInfo.h"

class CLabel;
class CTextBox;
class FilledTexturePlayerColored;
class CButton;
class CToggleGroup;
class TransparentFilledRectangle;
class CListBox;

struct GlobalLobbyAccount;
struct GlobalLobbyRoom;

struct ModVerificationInfo;

struct GlobalLobbyRoomModInfo
{
	std::string modName;
	std::string version;
	ModVerificationStatus status;
	bool installable = false; ///< not installed, but will be downloaded from mod repositories
};

class GlobalLobbyRoomAccountCard : public CIntObject
{
	std::shared_ptr<TransparentFilledRectangle> backgroundOverlay;
	std::shared_ptr<CLabel> labelName;
	std::shared_ptr<CLabel> labelStatus;

public:
	GlobalLobbyRoomAccountCard(const GlobalLobbyAccount & accountDescription);
};

class GlobalLobbyRoomModCard : public CIntObject
{
	std::shared_ptr<TransparentFilledRectangle> backgroundOverlay;
	std::shared_ptr<CLabel> labelName;
	std::shared_ptr<CLabel> labelStatus;
	std::shared_ptr<CLabel> labelVersion;

public:
	GlobalLobbyRoomModCard(const GlobalLobbyRoomModInfo & modInfo);
};

class GlobalLobbyRoomWindow : public CWindowObject
{
	GlobalLobbyRoom roomDescription;
	bool modReloadAllowed;
	std::vector<GlobalLobbyRoomModInfo> modVerificationList;
	std::function<void()> onJoinCallback;
	std::function<void()> onCancelCallback;

	std::shared_ptr<FilledTexturePlayerColored> filledBackground;
	std::shared_ptr<CLabel> labelTitle;
	std::shared_ptr<CLabel> labelSubtitle;
	std::shared_ptr<CLabel> labelVersionTitle;
	std::shared_ptr<CLabel> labelVersionValue;
	std::shared_ptr<CTextBox> labelJoinStatus;

	std::shared_ptr<CLabel> accountListTitle;
	std::shared_ptr<CLabel> modListTitle;

	std::shared_ptr<TransparentFilledRectangle> accountListBackground;
	std::shared_ptr<TransparentFilledRectangle> modListBackground;

	std::shared_ptr<CListBox> accountList;
	std::shared_ptr<CListBox> modList;

	std::shared_ptr<CButton> buttonJoin;
	std::shared_ptr<CButton> buttonClose;

	void onJoin();
	void onClose();
	/// Updates list of mods and join status from local and repository mods
	void updateModStatus();

public:
	/// modReloadAllowed: join of a room with other mods reloads game library, otherwise such join is blocked
	GlobalLobbyRoomWindow(const GlobalLobbyRoom & roomDescription, std::function<void()> onJoin, std::function<void()> onCancel = nullptr, bool modReloadAllowed = false);
	explicit GlobalLobbyRoomWindow(const std::string & roomUUID);

	void onRepositoriesRefreshed();
};
