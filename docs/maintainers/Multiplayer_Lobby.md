# Multiplayer lobby

- RAM requirements: 512 MB (may increase over time if lobby gets more active players)
- CPU requirements: 1 core (preferrably dedicated to ensure low latency)
- SSD requirements: up to 4 Gb (depending on log and database size over time)

Exposed to public as:

- `lobby.vcmi.eu:3031` - user login
- `beholder.vcmi.eu:3031` - old domain name for logins (deprecated, kept for VCMI 1.7.3 and older clients)
- `api.vcmi.eu` - public REST API (behind Cloudflare; nginx proxies HTTPS to lobby's plain-HTTP listener on `127.0.0.1:3032`)

- Start: `cd /home/lobby && nohup sudo -u lobby /usr/games/vcmilobby &` (also done by `setup.sh` and `upgrade.sh`)
- Stop: `killall vcmilobby` (and only fall back to `killall -9` if the process refuses to exit — `-9` can leave an SQLite WAL behind)
- Examine database (can be done live): `sqlite3 /home/lobby/.local/share/vcmi/vcmiLobby.db`
- Examine log file: `tail -n 100 /home/lobby/cache/vcmi/VCMI_Lobby_log.txt`

## Setup

All operational scripts live in [`scripts/lobby/`](scripts/lobby/). Copy the directory to `/root/lobby/` on the target server.

1. Place certificates in `/root/certs/` on the server (`dot.vcmi.eu.pem`, `dot.vcmi.eu.key`, `cloudflare-client.crt`).
2. Place the lobby `.deb` package (produced by the "Build VCMI Lobby" CI job) at any reachable path, e.g. `/root/vcmi-lobby.deb`.
3. `scp -r scripts/lobby root@new-server:/root/`
4. On the server:
   ```sh
   cd /root/lobby
   ./prepare.sh
   ./setup.sh /root/vcmi-lobby.deb
   ```

`setup.sh` creates a fresh SQLite database from the schema bundled in the .deb if one is not already present at `/home/lobby/.local/share/vcmi/vcmiLobby.db`. To restore from a previous backup instead, copy the backup into place first (or use `./import.sh` after the database exists).

## Upgrade

```sh
./upgrade.sh /root/vcmi-lobby-new.deb
```

The script takes a backup at `/root/lobby-backup-pre-upgrade.db`, stops the running lobby (graceful first, then SIGKILL if needed), installs the .deb and restarts it. The lobby upgrades the schema of its database on start; the script prints schema version (`PRAGMA user_version`) before and after the upgrade. Do not patch the database with `sqldiff`: some upgrades rename columns or transform data, which `sqldiff` can only express by recreating tables, losing every row.

## Migration

1. On the old server: `./export.sh` — produces `/root/lobby-backup.db.gz`.
2. Provision the new server and run the Setup steps above using the same `.deb` package.
3. Transfer the backup directly between servers using your workstation's SSH agent for auth:
   ```sh
   ssh -A root@old-server "scp /root/lobby-backup.db.gz root@new-server:/root/"
   ```
   Or, if agent forwarding is not available, route through the workstation: `scp -3 root@old:/root/lobby-backup.db.gz root@new:/root/`.
4. On the new server:
   ```sh
   killall vcmilobby
   ./import.sh /root/lobby-backup.db.gz
   cd /home/lobby && nohup sudo -u lobby /usr/games/vcmilobby &
   ```

## Troubleshooting

- Lobby crashes on start due to `boost::filesystem::status: Permission denied [system:13]: "config"`. Solution: `cd /home/lobby` (or any other directory writable by `lobby` user)
- Lobby shut downs after logout from server: ensure that `vcmilobby` was started via `nohup`
