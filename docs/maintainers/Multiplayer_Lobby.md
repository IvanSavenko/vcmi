# Multiplayer lobby

- RAM requirements: 512 MB (may increase over time if lobby gets more active players)
- CPU requirements: 1 core (preferrably dedicated to ensure low latency)
- SSD requirements: up to 4 Gb (depending on log and database size over time)

Exposed to public as:

- `lobby.vcmi.eu:3031` - user login, plaintext (to be removed in next major release)
- `lobby.vcmi.eu:3033` - user login over TLS (nginx `stream` terminates TLS and forwards connections to lobby's localhost-only port `127.0.0.1:3034` with PROXY protocol header)
- `beholder.vcmi.eu:3031` - old domain name for logins (deprecated, kept for VCMI 1.7.3 and older clients)
- `api.vcmi.eu` - public REST API and sign-in pages under `/auth/` (behind Cloudflare; nginx proxies HTTPS to lobby's plain-HTTP listener on `127.0.0.1:3032`)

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

## TLS for client connections

Cloudflare can not proxy port 3033, so `lobby.vcmi.eu` stays DNS-only and uses its own Let's Encrypt certificate, obtained via DNS-01 challenge so port 80 can stay closed.

1. Cloudflare dashboard → My Profile → API Tokens → Create Token → template "Edit zone DNS", zone resources: only `vcmi.eu`. Optionally restrict it to the IP address of the server.
2. `apt install certbot python3-certbot-dns-cloudflare libnginx-mod-stream`
3. Create `/root/.secrets/cloudflare.ini` containing `dns_cloudflare_api_token = <token>`, then `chmod 600 /root/.secrets/cloudflare.ini`
4. `certbot certonly --dns-cloudflare --dns-cloudflare-credentials /root/.secrets/cloudflare.ini --dns-cloudflare-propagation-seconds 30 -d lobby.vcmi.eu`
5. Certbot installs systemd timer for renewal. Add executable `/etc/letsencrypt/renewal-hooks/deploy/reload-nginx.sh` containing `systemctl reload nginx`, then check with `certbot renew --dry-run`
6. Add to top level of `nginx.conf` (not inside `http {}`):

   ```nginx
   stream {
       server {
           listen 3033 ssl;
           ssl_certificate     /etc/letsencrypt/live/lobby.vcmi.eu/fullchain.pem;
           ssl_certificate_key /etc/letsencrypt/live/lobby.vcmi.eu/privkey.pem;
           ssl_protocols       TLSv1.2 TLSv1.3;
           proxy_pass          127.0.0.1:3034;
           proxy_protocol      on;
       }
   }
   ```

   Default `proxy_timeout` of 10 minutes is sufficient, since connections send heartbeat every 10 seconds.
7. Open port 3033/tcp in firewall. Port 3034 is bound by lobby to localhost only.
8. Check: `openssl s_client -connect lobby.vcmi.eu:3033 -servername lobby.vcmi.eu` must report `Verify return code: 0`

To let lobby see real addresses of HTTP clients, add to `api.vcmi.eu` server block: `set_real_ip_from <each Cloudflare IP range>; real_ip_header CF-Connecting-IP; proxy_set_header X-Real-IP $remote_addr;`

## Sign-in with forum account

Lobby uses forum as DiscourseConnect provider. This mode only allows other sites to ask forum about identity of its users and does not affect how users log into forum itself.

On forum (Admin → Settings, filter "discourse connect provider"):

1. Generate secret: `openssl rand -hex 32`
2. Add `api.vcmi.eu|<secret>` to `discourse connect provider secrets`. Domain must match host of the address that forum returns browser to
3. Enable `enable discourse connect provider`

On lobby server, create `/home/lobby/.config/vcmi/lobbyAuth.json`, readable only by `lobby` user. Without this file sign-in with forum account is disabled:

```json
{
	"publicUrl" : "https://api.vcmi.eu",
	"providers" : {
		"forum" : { "url" : "https://forum.vcmi.eu", "secret" : "<secret>" }
	}
}
```

Changing secret requires changing it on forum and in lobby at the same time; sign-ins in progress fail and have to be retried.

Behavior of sign-in can be checked against local lobby without forum, see `lobby/test/lobbyAuthCheck.py`.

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
