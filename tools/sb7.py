"""The maps' scripts (SB7, docs/fork/guide.md and script-events.md) out of a disc image, and as readable text.

usage: python tools/sb7.py extract IMAGE FOLDER          every map's script to FOLDER/sb7, their text to FOLDER/text (about a minute)
       python tools/sb7.py show FOLDER MAP FUNCTION...   functions of one map (cas_d04 554 584)

In the text: F12(...) is the script's function 12 (0 to 221 are the library, the same in every map), 434(...) a command of the game (hex), v88 the shared
variable 0x88, a0 an argument, l0 a local; "ifnot X goto L20" jumps when X is false. <8:3f20> before a line of talk is its voice. FOLDER must stay out of
the repository: it holds the game's data. The image is only read.
"""
import os
import struct
import sys
from multiprocessing import Pool

SECTOR = 2048
COMPARE = {0x24: '==', 0x25: '!=', 0x26: '<', 0x27: '<=', 0x28: '>', 0x29: '>='}


class Volume:  # ISO 9660; a .CVM on the disc holds another one
    def __init__(self, file, base=0):
        self.file, self.base = file, base
        file.seek(base + 16 * SECTOR)
        head = file.read(SECTOR)
        self.root = struct.unpack_from('<I', head, 158)[0], struct.unpack_from('<I', head, 166)[0]

    def files(self):
        self.file.seek(self.base + self.root[0] * SECTOR)
        d, o = self.file.read(self.root[1]), 0
        while o < len(d):
            if d[o] == 0:
                o = (o // SECTOR + 1) * SECTOR
                continue
            if not d[o + 25] & 2:
                name = d[o + 33:o + 33 + d[o + 32]].decode('latin1').split(';')[0]
                yield name, struct.unpack_from('<I', d, o + 2)[0], struct.unpack_from('<I', d, o + 10)[0]
            o += d[o]

    def read(self, sector, size):
        self.file.seek(self.base + sector * SECTOR)
        return self.file.read(size)


def archive(file, name):  # a .CVM of the image, as a volume, with its files
    at = {n: a for n, a, _ in Volume(file).files()}[name] * SECTOR
    file.seek(at)
    volume = Volume(file, at + file.read(0x20000).find(b'\x01CD001') - 16 * SECTOR)
    return volume, {n: (a, z) for n, a, z in volume.files()}


def unpack(d, most=None):  # the Tales SLZ container, or its beginning; the window starts as the game's decoders have it, not with zeros
    kind, packed, size = d[0], *struct.unpack_from('<II', d, 1)
    size = min(size, most or size)
    if kind == 0:
        return d[9:9 + size]
    ring, p = bytearray(4096), 0
    for n in range(512):
        for k in range(8 if n < 256 else 7):
            ring[p] = (n & 255) if k % 2 == 0 else (0 if n < 256 else 255)
            p += 1
    s, end, w, out, flags = 9, 9 + packed, 0xFEE if kind == 1 else 0xFEF, bytearray(), 0
    while len(out) < size and s < end:
        flags >>= 1
        if not flags & 0x100:
            flags = d[s] | 0xFF00
            s += 1
        if flags & 1:
            run = d[s:s + 1]
            s += 1
        else:
            a, b = d[s], d[s + 1]
            s += 2
            at, n = a | (b & 0xF0) << 4, (b & 15) + 3
            if kind == 3 and b & 15 == 15:
                if b >> 4 == 0:
                    n, v = a + 19, d[s]
                    s += 1
                else:
                    n, v = (b >> 4) + 3, a
                run = bytes([v]) * n
            else:
                for i in range(n):  # may read what it writes
                    v = ring[(at + i) & 4095]
                    out.append(v)
                    ring[w] = v
                    w = (w + 1) & 4095
                continue
        for v in run:
            out.append(v)
            ring[w] = v
            w = (w + 1) & 4095
    return bytes(out[:size])


class Script:
    def __init__(self, path):
        self.d = open(path, 'rb').read()
        u = self.u32
        self.count, self.table, self.code, self.texts = u(0x28), u(0x30), u(0x48), u(0x50)
        base, tables = u(0x40), u(0x38)
        ends = [u(base + 4 * i) for i in range(tables)] + [u(0x3C)]
        self.tables = [[self.text(self.texts + u(base + a)) for a in range(ends[i], ends[i + 1], 4)] for i in range(tables)]
        self.functions = [struct.unpack_from('<10I', self.d, self.table + 40 * i) for i in range(self.count)]

    def u32(self, at):
        return struct.unpack_from('<I', self.d, at)[0]

    def text(self, at):
        out, start = '', at
        while at < len(self.d) and self.d[at] and at - start < 1500:
            if self.d[at] in (2, 4, 8):  # a control code and its word: 8 is the voice
                out += '<%d:%x>' % (self.d[at], self.u32(at + 1))
                at += 5
            else:
                out += chr(self.d[at])
                at += 1
        return out

    def constant(self, kind, value, type_):
        if kind == 2:
            return repr(self.text(self.texts + value))
        if kind != 1:
            return f'K{kind}:{value:x}:{type_:x}'
        if type_ & 15 == 3 or 0x3A000000 < value & 0x7FFFFFFF < 0x4B000000:
            return '%gf' % struct.unpack('<f', struct.pack('<I', value))[0]
        return str(value - (1 << 32) if value >> 31 else value)

    def lines(self, k):
        f = self.functions[k]
        ops = [struct.unpack_from('<4I', self.d, self.code + f[4] + 16 * i) for i in range(f[5])]
        labels = {o[3] // 16 for o in ops if o[0] in (0xD, 0xE, 0xF)}
        stack, out = [], []

        def pop():
            return stack.pop() if stack else '_'

        def variable(a, b, c):
            return {0x22: f'v{a:x}', 0x12: f'a{a}', 0x13: f'l{a}'}.get(c, f'v{a:x}:{b:x}:{c:x}') if b == 1 else f'v{a:x}:{b:x}:{c:x}'

        def flush(text=''):
            line = text + '; '.join(stack)
            stack.clear()
            if line.strip():
                out.append('  ' + line)

        for i, (op, a, b, c) in enumerate(ops):
            if i in labels:
                out.append(f'L{i}:')
            if op == 0:
                stack.append(variable(a, b, c))
            elif op == 1:
                stack.append('&' + variable(a, b, c))
            elif op == 2 and a == 0x5D:  # an entry of a table of texts
                n, rows = pop(), self.tables[c // 4]
                stack.append(repr(rows[int(n)]) if n.isdigit() and int(n) < len(rows) else f'T{c // 4}[{n}]')
            elif op == 2:
                stack.append(self.constant(a, b, c))
            elif op == 3:
                flush()
            elif op == 4:
                value, where = pop(), pop()
                stack.append(f'{where} = {value}')
            elif 5 <= op <= 9 or op in (0x1B, 0x1C) or op == 0xB:
                right, left = pop(), pop()
                sign = COMPARE.get(a, hex(a)) if op == 0xB else {0x1B: '&', 0x1C: '|'}.get(op) or '+-*/%'[op - 5]
                stack.append(f'({left} {sign} {right})')
            elif op == 0xA:
                stack.append('-' + pop())
            elif op == 0xC:
                flush('return ')
            elif op == 0xD:
                out.append(f'  goto L{c // 16}')
            elif op in (0xE, 0xF):
                out.append(f'  if{"not" if op == 0xE else ""} {pop()} goto L{c // 16}' + (' (kept)' if b == 1 else ''))
                if b == 1:
                    stack.append('&')
            elif op == 0x21:
                stack.append('!' + pop())
            elif op == 0x10:
                n = self.functions[c // 40][1] if c // 40 < self.count else 0
                stack.append(f'F{c // 40}({", ".join([pop() for _ in range(n)][::-1])})')
            elif op >= 0x3ED:
                stack.append(f'{op:X}({", ".join([pop() for _ in range(a)][::-1])})')
            else:
                name = {0x12: 'switch', 0x13: 'end switch', 0x14: 'case', 0x15: 'case range', 0x16: 'default'}.get(op, f'<{op:x} {a:x} {b:x} {c:x}>')
                flush(name + ' ')
        return out


def write(job):
    folder, name, packed = job
    d = packed
    if name.endswith('.PKB'):  # a map's package: the script stands near its beginning
        head, d = unpack(packed, 0x2000), b''
        if head[:4] == b'FPS2':
            for i in range(min(struct.unpack_from('<I', head, 4)[0], (len(head) - 0x38) // 12)):
                at, size, kind = struct.unpack_from('<II4s', head, 0x38 + 12 * i)
                if kind[:3] == b'sb7' and size:
                    d = unpack(packed, at + size)[at:]
    if d[:4] != b'SB7 ':
        return 0
    name = name.lower()[:-4]
    open(f'{folder}/sb7/{name}.sb7', 'wb').write(d)
    s = Script(f'{folder}/sb7/{name}.sb7')
    with open(f'{folder}/text/{name}.txt', 'w', encoding='utf-8') as f:
        for k, w in enumerate(s.functions):
            f.write(f'== F{k} main={w[0]:x} args={w[1]} trigger={w[8]}:{w[9]}\n' + '\n'.join(s.lines(k)) + '\n')
    return 1


def jobs(image, folder):
    with open(image, 'rb') as file:
        for of, kind in (('TO7ROOT.CVM', '.SB7'), ('TO7MAP.CVM', '.PKB')):  # the world map's, the maps'
            volume, files = archive(file, of)
            for name in files:
                if name.endswith(kind):
                    yield folder, name, volume.read(*files[name])


def extract(image, folder):
    os.makedirs(folder + '/sb7', exist_ok=True)
    os.makedirs(folder + '/text', exist_ok=True)
    with Pool(4) as pool:
        print(sum(pool.imap_unordered(write, jobs(image, folder), 4)), 'scripts')


if __name__ == '__main__':
    if len(sys.argv) == 4 and sys.argv[1] == 'extract':
        extract(sys.argv[2], sys.argv[3])
    elif len(sys.argv) > 4 and sys.argv[1] == 'show':
        sys.stdout.reconfigure(encoding='utf-8')
        s = Script(f'{sys.argv[2]}/sb7/{sys.argv[3]}.sb7')
        for k in map(int, sys.argv[4:]):
            print(f'== F{k} args={s.functions[k][1]} trigger={s.functions[k][8]}:{s.functions[k][9]}\n' + '\n'.join(s.lines(k)))
    else:
        sys.exit(__doc__)
