"""A look at the game's EE code: a disassembly without its nops, and who calls an address.

usage: python tools/ee_dis.py FROM TO [OVERLAY]      (hex; OVERLAY: BTL, FIELD, SFD or SKIT, else the main program)
       python tools/ee_dis.py callers ADDRESS        in the main program and every overlay
Needs capstone (pip install capstone) and build/*.elf, which build.bat generate writes. lq and sq are named; other instructions of the EE alone show as .word or
as another processor's. The bounds of functions are in build/toa_functions.csv and build/ovl_*_functions.csv.
"""
import struct
import sys

from capstone import CS_ARCH_MIPS, CS_MODE_LITTLE_ENDIAN, CS_MODE_MIPS64, Cs

FILES = {'': 'build/SLUS_213.86.elf', **{o: f'build/OV_PDVD_{o}_US.elf' for o in ('BTL', 'FIELD', 'SFD', 'SKIT')}}


def segments(overlay):
    d = open(FILES[overlay], 'rb').read()
    at, count = struct.unpack_from('<I', d, 28)[0], struct.unpack_from('<H', d, 44)[0]
    for i in range(count):
        kind, offset, address, _, size = struct.unpack_from('<5I', d, at + 32 * i)
        if kind == 1 and size:
            yield address, d[offset:offset + size]


if __name__ == '__main__':
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    if sys.argv[1] == 'callers':
        target = int(sys.argv[2], 16)
        for overlay in FILES:
            for address, code in segments(overlay):
                words = struct.unpack(f'<{len(code) // 4}I', code[:len(code) // 4 * 4])
                hits = [hex(address + 4 * i) for i, w in enumerate(words) if w >> 26 in (2, 3) and (w & 0x3FFFFFF) << 2 == target]
                if hits:
                    print(overlay or 'main', len(hits), *hits)
    else:
        begin, end = int(sys.argv[1], 16), int(sys.argv[2], 16)
        engine = Cs(CS_ARCH_MIPS, CS_MODE_MIPS64 | CS_MODE_LITTLE_ENDIAN)
        for address, code in segments(sys.argv[3] if len(sys.argv) > 3 else ''):
            for a in range(max(begin, address), min(end, address + len(code) - 3), 4):
                raw = code[a - address:a - address + 4]
                word = struct.unpack('<I', raw)[0]
                if word >> 26 in (0x1E, 0x1F):
                    line = '%s $%d, %d($%d)' % ('lq' if word >> 26 == 0x1E else 'sq', word >> 16 & 31, (word & 0xFFFF ^ 0x8000) - 0x8000, word >> 21 & 31)
                else:
                    found = list(engine.disasm(raw, a))
                    line = f'{found[0].mnemonic} {found[0].op_str}' if found else '.word %08x' % word
                if line.strip() != 'nop':
                    print('%06x %s' % (a, line))
