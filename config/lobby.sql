CREATE TABLE chatMessages (
			id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
			senderName TEXT,
			channelType TEXT,
			channelName TEXT,
			messageText TEXT,
			creationTime TIMESTAMP DEFAULT CURRENT_TIMESTAMP NOT NULL
		);
CREATE TABLE gameRoomPlayers (
			id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
			roomID TEXT,
			accountID TEXT
		);
CREATE TABLE gameRooms (
			id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
			roomID TEXT,
			version TEXT,
			hostAccountID TEXT,
			description TEXT NOT NULL DEFAULT '',
			status INTEGER NOT NULL DEFAULT 0,
			playerLimit INTEGER NOT NULL,
			creationTime TIMESTAMP DEFAULT CURRENT_TIMESTAMP NOT NULL
		);
CREATE TABLE gameRoomMods (
			id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
			roomID TEXT,
			modID TEXT,
			modName TEXT NOT NULL DEFAULT '',
			modVersion TEXT NOT NULL DEFAULT ''
		);
CREATE TABLE accounts (
			id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
			accountID TEXT,
			displayName TEXT,
			online INTEGER NOT NULL,
			lastLoginTime TIMESTAMP DEFAULT CURRENT_TIMESTAMP NOT NULL,
			creationTime TIMESTAMP DEFAULT CURRENT_TIMESTAMP NOT NULL
		);
CREATE TABLE accountCookies (
			id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
			accountID TEXT,
			cookieHash TEXT,
			creationTime TIMESTAMP DEFAULT CURRENT_TIMESTAMP NOT NULL,
			lastUsedTime TIMESTAMP NOT NULL DEFAULT 0
		);
CREATE TABLE accountIdentities (
			provider TEXT NOT NULL,
			externalID TEXT NOT NULL,
			accountID TEXT NOT NULL,
			creationTime TIMESTAMP DEFAULT CURRENT_TIMESTAMP NOT NULL,
			PRIMARY KEY (provider, externalID)
		);
CREATE TABLE gameRoomInvites (
			id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
			roomID TEXT,
			accountID TEXT
		);

CREATE INDEX idx_accounts_online           ON accounts(online);
CREATE INDEX idx_accounts_accountID        ON accounts(accountID);
CREATE INDEX idx_accounts_displayName      ON accounts(displayName COLLATE NOCASE);
CREATE INDEX idx_accounts_lastLoginTime    ON accounts(lastLoginTime);
CREATE INDEX idx_accounts_creationTime     ON accounts(creationTime);

CREATE INDEX idx_gameRooms_roomID          ON gameRooms(roomID);
CREATE INDEX idx_gameRooms_status          ON gameRooms(status);

CREATE INDEX idx_gameRoomMods_roomID       ON gameRoomMods(roomID);

CREATE INDEX idx_chatMessages_creationTime    ON chatMessages(creationTime);
CREATE INDEX idx_chatMessages_channelTypeName ON chatMessages(channelType, channelName);

CREATE INDEX idx_gameRoomPlayers_accountID ON gameRoomPlayers(accountID);
CREATE INDEX idx_gameRoomPlayers_roomID    ON gameRoomPlayers(roomID);

CREATE INDEX idx_accountCookies_accountID  ON accountCookies(accountID);
CREATE INDEX idx_accountCookies_lastUsedTime ON accountCookies(lastUsedTime);

CREATE INDEX idx_accountIdentities_accountID ON accountIdentities(accountID);

CREATE INDEX idx_gameRoomInvites_accountID ON gameRoomInvites(accountID);
CREATE INDEX idx_gameRoomInvites_roomID    ON gameRoomInvites(roomID);

-- schema changes after this version are applied by lobby itself on start, see LobbyDatabase::upgradeSchema
PRAGMA user_version = 2;
