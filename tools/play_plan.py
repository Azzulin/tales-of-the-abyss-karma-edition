"""Plays a plan of timed steps in the game and takes pictures of its window, the port's own drawings included (Windows).

usage: python tools/play_plan.py PLAN NAME [VARIABLE=VALUE...]      from the repository; TOA_ISO names the disc image
Everything goes to build/runs/NAME: the game's output (log.txt), the pictures. The window may be covered and does not come to the front; the game started here is
stopped at the end. Muted, without memory cards, 16:9, 4x; the VARIABLEs change that. TOA_EXE names another copy of the game (its saves are next to it).

A line of a plan: seconds to wait after the line before, then
  !load, cross:0.1, !poke ADDRESS VALUE...   a line for the pad FIFO (docs/BUILDING.md)
  @picture                                   a picture of the window
  *picture SECONDS                           as many as can be taken meanwhile
  warp MAP X Y Z FACING                      another map (not the one it is on)
  pos X Y Z                                  puts the party's leader there, on this map
  walk X Z [NEAR]                            walks the leader there with the left stick (needs TOA_ASCH_WHERE=FILE among the VARIABLEs:
                                             the port writes the leader's place there); learns how the stick turns with the camera
Start with "20 !load": the title is up by then, and states/quick.state is the ruins. One game at a time when something is measured.
"""
import ctypes as C
import os
import struct
import subprocess
import sys
import time
from ctypes import wintypes as W

from PIL import Image

if len(sys.argv) < 3 or not os.environ.get('TOA_ISO'):
    sys.exit(__doc__)
plan, folder = sys.argv[1], os.path.abspath(os.path.join('build', 'runs', sys.argv[2]))
os.makedirs(folder, exist_ok=True)
fifo, memory = os.path.join(folder, 'fifo.txt'), os.path.join(folder, 'memory.bin')
open(fifo, 'w').close()

user, gdi = C.windll.user32, C.windll.gdi32
user.SetProcessDpiAwarenessContext(C.c_void_p(-4))
user.GetDC.restype = gdi.CreateCompatibleDC.restype = gdi.CreateCompatibleBitmap.restype = gdi.SelectObject.restype = C.c_void_p
gdi.CreateCompatibleDC.argtypes = gdi.DeleteDC.argtypes = gdi.DeleteObject.argtypes = [C.c_void_p]
gdi.CreateCompatibleBitmap.argtypes = [C.c_void_p, C.c_int, C.c_int]
gdi.SelectObject.argtypes = [C.c_void_p] * 2
gdi.GetDIBits.argtypes = [C.c_void_p, C.c_void_p, W.UINT, W.UINT, C.c_void_p, C.c_void_p, W.UINT]
user.PrintWindow.argtypes = [W.HWND, C.c_void_p, W.UINT]
user.ReleaseDC.argtypes = [W.HWND, C.c_void_p]
user.SetWindowPos.argtypes = [W.HWND, C.c_void_p] + [C.c_int] * 4 + [W.UINT]

environment = dict(os.environ, PS2X_PAD_FIFO=fifo, PS2X_GS_SCALE='4', PS2X_WIDESCREEN='16:9', PS2X_FRAME_RATE='60', PS2X_SHOW_FPS='0', PS2X_SKIP_INTRO='1',
                   PS2X_AUDIO_MUTE='1', PS2X_MEMCARD='0', PS2X_SCREENSHOT_DIR=folder)
environment.update(v.split('=', 1) for v in sys.argv[3:])
game = subprocess.Popen([os.environ.get('TOA_EXE') or os.path.join('build', 'clang', 'bin', 'toa.exe'), '--iso', os.environ['TOA_ISO']], env=environment,
                        stdout=open(os.path.join(folder, 'log.txt'), 'w'), stderr=subprocess.STDOUT, creationflags=0x4000)  # below normal


def window():
    found = []

    @C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def look(handle, _):
        owner = W.DWORD()
        user.GetWindowThreadProcessId(handle, C.byref(owner))
        if owner.value == game.pid and user.IsWindowVisible(handle):
            found.append(handle)
        return True

    user.EnumWindows(look, 0)
    return found[0] if found else None


class Header(C.Structure):
    _fields_ = [('size', W.DWORD), ('width', C.c_long), ('height', C.c_long), ('planes', W.WORD), ('bits', W.WORD), ('rest', W.DWORD * 6)]


def picture():
    handle, area = window(), W.RECT()
    user.GetClientRect(handle, C.byref(area))
    w, h = area.right, area.bottom
    screen = user.GetDC(handle)
    device = gdi.CreateCompatibleDC(screen)
    bitmap = gdi.CreateCompatibleBitmap(screen, w, h)
    before = gdi.SelectObject(device, bitmap)
    user.PrintWindow(handle, device, 3)
    gdi.SelectObject(device, before)
    pixels, header = C.create_string_buffer(w * h * 4), Header(40, w, -h, 1, 32)
    gdi.GetDIBits(device, bitmap, 0, h, pixels, C.byref(header), 0)
    gdi.DeleteObject(bitmap)
    gdi.DeleteDC(device)
    user.ReleaseDC(handle, screen)
    return Image.frombuffer('RGB', (w, h), pixels, 'raw', 'BGRX', 0, 1)


def send(line):
    with open(fifo, 'a', newline='\n') as f:
        f.write(line + '\n')


def poke(address, value):
    send('!poke %x %s' % (address, struct.pack('>f', value).hex()))


changes = 0x1000


def warp(number, x, y, z, facing):
    global changes
    changes += 0x40
    send('!poke 6D2C24 %x' % int(number))
    for i, v in enumerate((x, y, z, facing)):
        poke(0x6D2C2C + 4 * i, v)
    send('!poke 6D2C28 %x' % changes)


def place(x, y, z):
    if os.path.exists(memory):
        os.remove(memory)
    send('!dump ' + memory.replace('\\', '/'))
    time.sleep(1.2)
    ram = open(memory, 'rb').read()

    def word(a):
        return struct.unpack_from('<I', ram, a & 0x7FFFFFF)[0]

    node, leader = word(word(word(word(0x5D7AE4) + 0xC0)) + 4), 0  # the scene's list of objects: {object, order, previous, next}
    while 0x100000 < node < 0x8000000 and not leader:
        thing = word(node)
        leader = thing if 0x100000 < thing < 0x8000000 and 1 <= word(thing + 0x14) <= 7 else 0
        node = word(node + 12)
    if not leader:
        return print('pos: the leader is not found')
    for _ in range(2):  # the three words may arrive in different frames
        for i, v in enumerate((x, y, z)):
            poke(leader + 0x18 + 4 * i, v)
        time.sleep(0.05)


STICK = {'lup': (0, 1), 'lup+lright': (0.707, 0.707), 'lright': (1, 0), 'ldown+lright': (0.707, -0.707), 'ldown': (0, -1),
         'ldown+lleft': (-0.707, -0.707), 'lleft': (-1, 0), 'lup+lleft': (-0.707, 0.707)}
turn, hand = None, 1.0  # the camera: a stick direction's angle in the world is turn + hand * its own (hand -1: the picture is mirrored)


def where():
    for _ in range(10):  # the port may be writing it right now
        try:
            words = open(environment['TOA_ASCH_WHERE']).read().split()
            return int(words[0]), float(words[1]), float(words[2]), float(words[3]), int(words[4])
        except (OSError, KeyError, ValueError, IndexError):
            time.sleep(0.02)
    return None


def push(name, hold):
    """The stick held one way; how the leader moved (dx, dz), or None when the map changed."""
    here = where()
    send(f'{name}:{hold}')
    time.sleep(hold + 0.3)
    after = where()
    if not here or not after or after[0] != here[0]:
        return None
    return after[1] - here[1], after[3] - here[3]


def battle_waited():
    """When the field stands still (a battle), waits for it to end, the leader fighting on his own, closing its results; True then."""
    first = where()
    time.sleep(0.5)
    if not first or (where() or first)[4] != first[4]:
        return False
    for _ in range(150):  # up to five minutes
        time.sleep(2.0)
        send('cross:0.15')
        if (now := where()) and now[4] != first[4]:
            time.sleep(1.5)
            return True
    return True


def walk(x, z, near=80.0):
    import math
    global turn, hand
    angle = lambda v: math.atan2(v[1], v[0])
    while battle_waited():  # a battle that began before the walk
        print('walk: a battle first, over now')
    if turn is None:  # two directions: the turn, and whether the picture is mirrored
        def moving(name):
            for _ in range(4):
                if (m := push(name, 0.35)) and math.hypot(*m) >= 10:
                    return m
            return None
        up, right = moving('lup'), moving('lright')
        if not up or not right or math.hypot(*up) < 10 or math.hypot(*right) < 10:
            return print('walk: the stick did not move the leader', up, right)
        hand = 1.0 if math.remainder(angle(right) - angle(up), math.tau) < 0 else -1.0
        turn = angle(up) - hand * math.pi / 2
    stuck, trail = 0, []
    for _ in range(80):
        here = where()
        if not here:
            time.sleep(0.3)
            continue
        dx, dz = x - here[1], z - here[3]
        if math.hypot(dx, dz) < near:
            return print(f'walk: at ({here[1]:.0f}, {here[2]:.0f}, {here[3]:.0f}) on map {here[0]}')
        want = math.atan2(dz, dx)
        name = min(STICK, key=lambda n: abs(math.remainder(turn + hand * angle(STICK[n]) - want, math.tau)))
        moved = push(name, min(0.7, max(0.2, math.hypot(dx, dz) / 600.0)))
        trail.append(f'{here[1]:.0f},{here[2]:.0f},{here[3]:.0f}')
        if moved is None:
            after = where()
            return print(f'walk: on map {after[0] if after else "?"} now')
        if math.hypot(*moved) > 15.0:
            seen = angle(moved) - hand * angle(STICK[name])
            turn += 0.5 * math.remainder(seen - turn, math.tau)
            stuck = 0
        elif battle_waited():
            print('walk: a battle on the way, over now')
        else:
            stuck += 1
            if stuck >= 3:
                print('walk: by', ' '.join(trail[-12:]))
                return print(f'walk: stuck at ({here[1]:.0f}, {here[2]:.0f}, {here[3]:.0f}) on map {here[0]}')
    print('walk: not there after 80 steps', where())


try:
    start = time.time()
    while not window() and time.time() - start < 40 and game.poll() is None:
        time.sleep(0.2)
    time.sleep(1)
    user.SetWindowPos(window(), C.c_void_p(1), 0, 0, 1936, 1119, 0x10)
    for line in open(plan, encoding='utf-8').read().splitlines():
        if not line.strip():
            continue
        wait, step = line.split(' ', 1)
        until = time.time() + float(wait)
        while time.time() < until and game.poll() is None:
            time.sleep(0.02)
        if game.poll() is not None:
            sys.exit(f'the game ended ({game.returncode}) before: {step}')
        words = step.split()
        if step[0] == '@':
            picture().save(os.path.join(folder, step[1:] + '.png'), compress_level=1)
        elif step[0] == '*':
            taken, until = [], time.time() + float(words[1])
            while time.time() < until:
                taken.append(picture())
            for i, p in enumerate(taken):
                p.save(os.path.join(folder, f'{words[0][1:]}{i:03d}.png'), compress_level=1)
        elif words[0] == 'warp':
            warp(*map(float, words[1:]))
        elif words[0] == 'pos':
            place(*map(float, words[1:]))
        elif words[0] == 'walk':
            walk(*map(float, words[1:]))
        else:
            send(step)
finally:
    if game.poll() is None:
        game.kill()
    if os.path.exists(memory):
        os.remove(memory)
print('done:', folder)
