"""A stand-in for RetroAchievements on this PC, to test src/achievements.cpp and the launcher's sign-in without the site or an account.

usage: python tools/ra_stand_in.py PORT LOG [ok | bad | late]      then start toa.exe or toa_launcher.exe with TOA_RA_HOST=http://127.0.0.1:PORT
The password is "right", the token TESTTOKEN. bad: it refuses the token; late: it answers 503 for the first 45 s. Every request goes to LOG.
Achievement 2 unlocks when the word at 0xF0000 becomes 1 (pad FIFO: !poke 000F0000 1), 3 after 600 fields with 1 at 0xF0004.
"""
import http.server
import json
import sys
import time
import urllib.parse

if len(sys.argv) < 3:
    sys.exit(__doc__)
port, log, mode, start = int(sys.argv[1]), sys.argv[2], (sys.argv + ['ok'])[3], time.time()
here = f'http://127.0.0.1:{port}/'
achievements = [{'ID': i, 'Title': title, 'Description': text, 'Flags': 3, 'Points': points, 'MemAddr': conditions, 'Author': 'x', 'BadgeName': '00000', 'Created': 1,
                 'Modified': 1, 'Type': None, 'Rarity': 50.0, 'RarityHardcore': 10.0, 'BadgeURL': here, 'BadgeLockedURL': here}
                for i, title, text, points, conditions in ((1, 'Already Yours', 'Unlocked before on the site', 5, '0xX0f0000=77'),
                                                           (2, 'The First Poke', 'Write a one where nobody looks', 10, '0xX0f0000=1'),
                                                           (3, 'Ten Seconds', 'Stay for six hundred fields', 25, 'M:0xX0f0004=1.600.'))]


def answer(q):
    r = q.get('r')
    if mode == 'late' and time.time() - start < 45:
        return 503, None
    if r == 'login2':
        if q.get('p') == 'right' or (mode != 'bad' and q.get('t') == 'TESTTOKEN'):
            return 200, {'User': 'Tester', 'AccountType': 'Registered', 'Score': 1, 'SoftcoreScore': 2, 'Messages': 0, 'Permissions': 1, 'Token': 'TESTTOKEN'}
        return 401, {'Success': False, 'Error': 'Invalid user/password combination. Please try again.', 'Code': 'invalid_credentials', 'Status': 401}
    if r == 'achievementsets':
        return 200, {'GameId': 1, 'Title': 'Tales of the Abyss', 'ConsoleId': 21, 'ImageIconUrl': here, 'RichPresenceGameId': 1, 'RichPresencePatch': 'Display:\r\nTesting\r\n',
                     'Sets': [{'AchievementSetId': 1, 'GameId': 1, 'Title': None, 'Type': 'core', 'ImageIconUrl': here, 'Achievements': achievements, 'Leaderboards': []}]}
    if r == 'startsession':
        return 200, {'Unlocks': [{'ID': 1, 'When': 1}], 'HardcoreUnlocks': [], 'ServerNow': int(time.time())}
    if r == 'awardachievement':
        return 200, {'Score': 1, 'SoftcoreScore': 7, 'AchievementID': int(q['a']), 'AchievementsRemaining': 1}
    return 200, {}


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_POST(self):
        q = dict(urllib.parse.parse_qsl(self.rfile.read(int(self.headers.get('Content-Length', 0))).decode()))
        with open(log, 'a') as f:
            f.write(f'{time.time() - start:.1f} {q} | {self.headers.get("User-Agent")}\n')
        code, body = answer(q)
        data = b'' if body is None else json.dumps({'Success': True, **body}).encode()
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)


http.server.ThreadingHTTPServer(('127.0.0.1', port), Handler).serve_forever()
