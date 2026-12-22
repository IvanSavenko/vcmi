#!/usr/bin/env python3
"""
Self-check of lobby sign-in via DiscourseConnect, acting as both client and forum.

Requires running vcmilobby with fresh database and lobbyAuth.json in its config directory:
{ "publicUrl" : "http://127.0.0.1:3032", "providers" : { "forum" : { "url" : "http://forum.invalid", "secret" : "test-secret-123" } } }

Connections to port 3034 are made as if they came through TLS reverse proxy.
Usage: python3 lobbyAuthCheck.py
"""
import base64, hashlib, hmac, http.client, json, socket, struct, urllib.parse

SECRET = b'test-secret-123'
HTTP = ('127.0.0.1', 3032)
ORIGIN = 'http://127.0.0.1:3032'


class Lobby:
	"""Lobby protocol client: 4-byte little-endian length + JSON"""
	def __init__(self, encrypted=True):
		self.s = socket.create_connection(('127.0.0.1', 3034 if encrypted else 3031), timeout=5)
		if encrypted:
			self.s.sendall(b'PROXY TCP4 203.0.113.7 127.0.0.1 5555 3033\r\n')

	def send(self, **msg):
		data = json.dumps(msg).encode()
		self.s.sendall(struct.pack('<I', len(data)) + data)

	def recv_exact(self, n):
		buf = b''
		while len(buf) < n:
			chunk = self.s.recv(n - len(buf))
			if not chunk:
				raise ConnectionError('lobby closed connection')
			buf += chunk
		return buf

	def wait(self, *types):
		"""Returns first message of one of given types, or operationFailed"""
		while True:
			(n,) = struct.unpack('<I', self.recv_exact(4))
			if n:
				msg = json.loads(self.recv_exact(n))
				if msg['type'] in types or msg['type'] == 'operationFailed':
					return msg

	def register(self, name):
		self.send(type='clientRegister', displayName=name, language='english', version='1.8.0')
		return self.wait('accountCreated')

	def login(self, account):
		self.send(type='clientLogin', accountID=account['accountID'], accountCookie=account['accountCookie'], language='english', version='1.8.0', languageRooms=['english'])
		return self.wait('clientLoginSuccess')

	def logout(self, account, everywhere):
		self.send(type='clientLogout', accountID=account['accountID'], accountCookie=account['accountCookie'], everywhere=everywhere)
		try:
			self.wait()
		except ConnectionError:
			pass  # lobby closes connection once logout is done

	def auth_start(self, **link):
		self.send(type='clientAuthStart', provider='forum', language='english', version='1.8.0', **link)
		return self.wait('authStarted')


def http_request(method, path, form=None, origin=ORIGIN):
	conn = http.client.HTTPConnection(*HTTP, timeout=5)
	headers = {}
	body = None
	if form is not None:
		body = urllib.parse.urlencode(form)
		headers['Content-Type'] = 'application/x-www-form-urlencoded'
	if origin:
		headers['Origin'] = origin
	conn.request(method, path, body, headers)
	response = conn.getresponse()
	return response.status, response.getheader('Location'), response.read().decode()


def forum_reply(location, external_id, username, secret=SECRET):
	"""Checks request that lobby sent to forum and builds signed reply, like DiscourseConnect provider does"""
	url = urllib.parse.urlparse(location)
	assert url.netloc == 'forum.invalid' and url.path == '/session/sso_provider', location
	query = urllib.parse.parse_qs(url.query)
	sso, sig = query['sso'][0], query['sig'][0]
	assert hmac.new(SECRET, sso.encode(), hashlib.sha256).hexdigest() == sig, 'lobby signature is invalid'
	request = urllib.parse.parse_qs(base64.b64decode(sso).decode())
	reply = urllib.parse.urlencode({'nonce': request['nonce'][0], 'external_id': external_id, 'username': username, 'email': 'user@example.com'})
	# Ruby's Base64.encode64 inserts newlines, which must not break the lobby
	payload = base64.encodebytes(reply.encode()).decode()
	signature = hmac.new(secret, payload.encode(), hashlib.sha256).hexdigest()
	callback = urllib.parse.urlparse(request['return_sso_url'][0])
	return callback.path + '?' + urllib.parse.urlencode({'sso': payload, 'sig': signature})


def sign_in(lobby, external_id, username, mobile=False, **link):
	"""Runs browser part of sign-in. Returns text of final page"""
	state = lobby.auth_start(**link)['state']
	status, _, page = http_request('GET', '/auth/start?state=' + state + ('&return=1' if mobile else ''))
	assert status == 200 and 'Grant access to my account' in page and state in page
	status, location, _ = http_request('POST', '/auth/grant', {'state': state})
	assert status == 303, status
	status, _, page = http_request('GET', forum_reply(location, external_id, username))
	assert status == 200
	return page


def check():
	# new account named after forum user
	a = Lobby()
	page = sign_in(a, '101', 'Forumuser')
	assert 'Signed in as Forumuser' in page and 'vcmi://' not in page, page
	created = a.wait('accountCreated')
	assert created['type'] == 'accountCreated' and created['provider'] == 'forum' and created['displayName'] == 'Forumuser', created
	success = a.login(created)
	assert success['type'] == 'clientLoginSuccess' and success['provider'] == 'forum', success

	# same identity on another device gets the same account
	b = Lobby()
	assert 'vcmi://lobby-auth' in sign_in(b, '101', 'Forumuser', mobile=True)
	again = b.wait('accountCreated')
	assert again['accountID'] == created['accountID'] and again['accountCookie'] != created['accountCookie']

	# forum name that breaks lobby rules or is taken requires choice of name
	c = Lobby()
	page = sign_in(c, '102', 'Bob')
	assert 'choose your name' in page, page
	required = c.wait('authNameRequired')
	assert required['suggestedName'] == 'Bob', required
	c.send(type='clientAuthChooseName', displayName='Forumuser')
	assert c.wait('authNameRequired')['reason'] == 'Account name already in use'
	c.send(type='clientAuthChooseName', displayName='Robert')
	robert = c.wait('accountCreated')
	assert robert['displayName'] == 'Robert' and robert['provider'] == 'forum', robert

	# guest account keeps its name and gets linked, old cookies are revoked
	d = Lobby()
	guest = d.register('Guestplayer')
	assert guest['type'] == 'accountCreated', guest
	d2 = Lobby()
	page = sign_in(d2, '103', 'Whatever', linkAccountID=guest['accountID'], linkAccountCookie=guest['accountCookie'])
	assert 'Guestplayer' in page and 'linked' in page, page
	linked = d2.wait('accountCreated')
	assert linked['accountID'] == guest['accountID'] and linked['provider'] == 'forum', linked
	assert Lobby().login(guest)['type'] == 'operationFailed', 'old guest cookie must be revoked'
	assert Lobby().login(linked)['type'] == 'clientLoginSuccess'

	# guest can not be linked to identity that already has an account
	e = Lobby()
	guest2 = e.register('Secondguest')
	e2 = Lobby()
	page = sign_in(e2, '101', 'Forumuser', linkAccountID=guest2['accountID'], linkAccountCookie=guest2['accountCookie'])
	assert 'already linked' in page, page
	assert e2.wait('accountCreated')['type'] == 'operationFailed'

	# linked account can not be linked again, link requires valid cookie
	assert Lobby().auth_start(linkAccountID=linked['accountID'], linkAccountCookie=linked['accountCookie'])['type'] == 'operationFailed'
	assert Lobby().auth_start(linkAccountID=guest2['accountID'], linkAccountCookie='wrong')['type'] == 'operationFailed'

	# sign-in is not possible over plaintext connection
	assert Lobby(encrypted=False).auth_start()['type'] == 'operationFailed'

	# grant must come from sign-in page itself, not from page of another site
	f = Lobby()
	state = f.auth_start()['state']
	assert http_request('POST', '/auth/grant', {'state': state}, origin='https://evil.example')[0] == 200
	assert http_request('POST', '/auth/grant', {'state': state}, origin=None)[0] == 200
	status, location, _ = http_request('POST', '/auth/grant', {'state': state})
	assert status == 303

	# forged reply from forum is rejected without affecting sign-in, and reply can not be used twice
	forged = forum_reply(location, '104', 'Forger', secret=b'wrong-secret')
	assert 'Invalid signature' in http_request('GET', forged)[2]
	reply = forum_reply(location, '105', 'Replayer')
	assert 'Signed in as Replayer' in http_request('GET', reply)[2]
	assert f.wait('accountCreated')['displayName'] == 'Replayer'
	assert 'expired' in http_request('GET', reply)[2]

	# callback without grant on warning page is rejected
	h = Lobby()
	state = h.auth_start()['state']
	sso = base64.b64encode(urllib.parse.urlencode({'nonce': state, 'return_sso_url': ORIGIN + '/auth/callback/forum'}).encode()).decode()
	url = 'http://forum.invalid/session/sso_provider?' + urllib.parse.urlencode({'sso': sso, 'sig': hmac.new(SECRET, sso.encode(), hashlib.sha256).hexdigest()})
	assert 'expired' in http_request('GET', forum_reply(url, '106', 'Skipper'))[2]

	# cancel on warning page is reported to client
	i = Lobby()
	state = i.auth_start()['state']
	assert 'cancelled' in http_request('POST', '/auth/cancel', {'state': state})[2]
	assert i.wait('accountCreated')['reason'] == 'Sign-in was cancelled'

	# unknown state
	assert 'expired' in http_request('GET', '/auth/start?state=0123')[2]

	# cookie of linked account sent over plaintext connection is revoked
	assert Lobby(encrypted=False).login(linked)['type'] == 'operationFailed'
	assert Lobby().login(linked)['type'] == 'operationFailed'
	assert Lobby(encrypted=False).login(guest2)['type'] == 'clientLoginSuccess'

	# logout makes only its own cookie invalid, logout everywhere is ignored for guests
	j = Lobby()
	guest3 = j.register('Thirdguest')
	Lobby().logout(guest3, everywhere=True)
	assert Lobby().login(guest3)['type'] == 'operationFailed'
	Lobby().logout(created, everywhere=False)
	assert Lobby().login(created)['type'] == 'operationFailed'
	assert Lobby().login(again)['type'] == 'clientLoginSuccess'
	Lobby().logout(again, everywhere=True)
	assert Lobby().login(robert)['type'] == 'clientLoginSuccess'
	assert Lobby().login(again)['type'] == 'operationFailed'

	print('All lobby sign-in checks passed')


if __name__ == '__main__':
	check()
