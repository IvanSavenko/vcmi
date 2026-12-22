#!/bin/bash
# In-place upgrade. Provide path to the .deb produced by CI.
#
# Lobby upgrades schema of its database on start (versioned via PRAGMA user_version),
# so upgrade only needs a backup, installation of the package and a restart.
# Database must not be patched with sqldiff: some upgrades rename columns or
# transform data, which sqldiff can only express by recreating tables, losing every row.
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 <vcmi-lobby.deb>" >&2
    exit 1
fi

DEB="$(readlink -f "$1")"
DB=/home/lobby/.local/share/vcmi/vcmiLobby.db

sqlite3 "$DB" ".backup '/root/lobby-backup-pre-upgrade.db'"
echo "Database schema version before upgrade: $(sqlite3 "$DB" 'PRAGMA user_version')"

killall vcmilobby 2>/dev/null || true
# Wait for clean exit; SIGKILL is a last resort because it can leave SQLite WAL.
for _ in {1..10}; do
    pgrep -x vcmilobby >/dev/null || break
    sleep 1
done
pgrep -x vcmilobby >/dev/null && killall -9 vcmilobby || true

apt-get install -y "$DEB"

cd /home/lobby
nohup sudo -u lobby /usr/games/vcmilobby >/var/log/vcmilobby.log 2>&1 &
disown

sleep 5
echo "Database schema version after upgrade: $(sqlite3 "$DB" 'PRAGMA user_version')"
