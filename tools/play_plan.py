"""Plays a plan of timed steps in the game and takes pictures of its window, the port's own drawings included (Windows).

usage: python tools/play_plan.py PLAN NAME [VARIABLE=VALUE...]      from the repository; TOA_ISO names the disc image
Everything goes to build/runs/NAME: the game's output (log.txt), the pictures. The window may be covered and does not come to the front; the game started here is
stopped at the end. Muted, without memory cards, 16:9, 4x; the VARIABLEs change that.

A line of a plan: seconds to wait after the line before, then
  !load, cross:0.1, !poke ADDRESS VALUE...   a line for the pad FIFO (docs/BUILDING.md)
  @picture                                   a picture of the window
  *picture SECONDS                           as many as can be taken meanwhile
  warp MAP X Y Z FACING                      another map (not the one it is on)
  pos X Y Z                                  puts the party's leader there, on this map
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
game = subprocess.Popen([os.path.join('build', 'clang', 'bin', 'toa.exe'), '--iso', os.environ['TOA_ISO']], env=environment,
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
        else:
            send(step)
finally:
    if game.poll() is None:
        game.kill()
    if os.path.exists(memory):
        os.remove(memory)
print('done:', folder)
