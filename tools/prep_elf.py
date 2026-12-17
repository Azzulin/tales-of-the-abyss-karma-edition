#!/usr/bin/env python3
"""Give the main executable real section headers for the recompiler.

  python tools/prep_elf.py <SLUS_213.86> <out.elf>

The retail ELF has one unnamed RWX section over its whole image (code, VU microcode and data alike), so the
recompiler would decode data and VU microcode as EE code. The output is the same file with a new section header
table that names the code (.text), the VU microcode (.vutext, kept out of EE discovery) and the data (.data,
.bss); the program headers and every loaded byte stay as they are. The ranges are in finding 003.
"""
import hashlib
import os
import struct
import sys

SHA1 = '14433ab91a8d93a83a34cefba41b93d843912bb2'  # SLUS_213.86 of the USA disc, version 1.00
UNDUB_SHA1 = '2084196b15f559e3ecd8a2d30694fc273cdf9fe5'  # the same, from an undubbed image (tools/disc.py ALT)
UNDUB_WORD = (0x002445E8, 0x10A3001E)  # beq $a1,$v1 in the retail program, 0 (nop) in the undubbed one
IMAGE = (0x00100000, 0x00100, 0x004D7800)  # address, file offset, size of the loaded image
BSS_END = 0x0064B880
# (name, start, end): consecutive, covering the whole image
REGIONS = (
    ('.text', 0x00100000, 0x003C4030),    # game, RenderWare and library code
    ('.data', 0x003C4030, 0x003C4080),    # padding
    ('.vutext', 0x003C4080, 0x003EFE40),  # VU microcode (paired 64-bit words, VU NOP 0x000002FF/0x8000033C)
    ('.data', 0x003EFE40, 0x003F0078),    # libgraph tag, pointer tables
    ('.text', 0x003F0078, 0x003F0350),    # Sony kernel setup code (mtc0/tlbwi)
    ('.data', 0x003F0350, 0x003F06E8),    # its syscall patch and TLB entry tables
    ('.text', 0x003F06E8, 0x003F15A0),
    ('.data', 0x003F15A0, 0x005C9000),    # data and strings, RenderWare microcode packets
    ('.text', 0x005C9000, 0x005D0540),    # functions listed by the table at 0x005D0540 (likely static initialisers)
    ('.data', 0x005D0540, 0x005D7800),    # that table, more data
)

# The Japanese release (SLPS_255.86, VER 1.05; toa_jp): the same layout, found by matching the USA ranges' bytes
# (the VU microcode is byte-identical, 0x5700 higher); its text ends 0x10 after the USA one moved up (a function at
# 0x003C9720 the static initialisers call).
JP = {
    'sha1': '2d49d09817f38849273cbbf899a8387ebc808fd8',
    'image': (0x00100000, 0x00100, 0x004D9900),
    'bss_end': 0x0064E000,
    'regions': (
        ('.text', 0x00100000, 0x003C9740),
        ('.data', 0x003C9740, 0x003C9780),
        ('.vutext', 0x003C9780, 0x003F5540),
        ('.data', 0x003F5540, 0x003F5778),
        ('.text', 0x003F5778, 0x003F5A50),
        ('.data', 0x003F5A50, 0x003F5DE8),
        ('.text', 0x003F5DE8, 0x003F6CA0),
        ('.data', 0x003F6CA0, 0x005CAE00),
        ('.text', 0x005CAE00, 0x005D2490),  # 289 static initialisers, table at 0x005D2490
        ('.data', 0x005D2490, 0x005D9900),
    ),
}
SHT_PROGBITS, SHT_NOBITS, SHT_STRTAB = 1, 8, 3
SHF_WRITE, SHF_ALLOC, SHF_EXECINSTR = 1, 2, 4
FLAGS = {'.text': SHF_ALLOC | SHF_EXECINSTR, '.vutext': SHF_ALLOC | SHF_EXECINSTR,
         '.data': SHF_ALLOC | SHF_WRITE, '.bss': SHF_ALLOC | SHF_WRITE}


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    src, dst = sys.argv[1], sys.argv[2]
    data = open(src, 'rb').read()
    digest = hashlib.sha1(data).hexdigest()
    if digest == UNDUB_SHA1:
        # An undubbed image's SLUS_213.86 differs from the retail one by a nop in place of the branch at 0x2445E8.
        # Put the branch back so the build is the retail program; src/undub_talk.cpp skips it at run time for such
        # an image, which the launcher and the game recognise by this digest.
        pos = IMAGE[1] + UNDUB_WORD[0] - IMAGE[0]
        if struct.unpack_from('<I', data, pos)[0] != 0:
            print('error: %s: no nop at 0x%08X' % (src, UNDUB_WORD[0]), file=sys.stderr)
            return 1
        patched = bytearray(data)
        struct.pack_into('<I', patched, pos, UNDUB_WORD[1])
        data = bytes(patched)
        digest = hashlib.sha1(data).hexdigest()
        if digest != SHA1:
            print('error: %s: the undubbed program with its branch put back is not the retail one' % src,
                  file=sys.stderr)
            return 1
        print('undubbed SLUS_213.86: branch at 0x%08X put back, now the retail program' % UNDUB_WORD[0])
    if digest == JP['sha1']:
        image, bss_end, regions = JP['image'], JP['bss_end'], JP['regions']
    elif digest == SHA1:
        image, bss_end, regions = IMAGE, BSS_END, REGIONS
    else:
        print('error: %s is neither SLUS_213.86 of the USA disc nor SLPS_255.86 of the Japanese disc (run tools/disc.py '
              'extract)' % src, file=sys.stderr)
        return 1
    addr, off, size = image
    assert regions[0][1] == addr and regions[-1][2] == addr + size
    assert all(a[2] == b[1] for a, b in zip(regions, regions[1:]))

    names = b'\0'
    name_off = {}
    for n in ['.shstrtab'] + sorted({r[0] for r in regions} | {'.bss'}):
        name_off[n] = len(names)
        names += n.encode() + b'\0'

    out = bytearray(data)
    while len(out) % 4:
        out += b'\0'
    strtab_off = len(out)
    out += names
    while len(out) % 4:
        out += b'\0'
    shoff = len(out)

    sh = [struct.pack('<10I', *([0] * 10))]
    for n, lo, hi in regions:
        sh.append(struct.pack('<10I', name_off[n], SHT_PROGBITS, FLAGS[n], lo, off + lo - addr, hi - lo, 0, 0,
                              8 if n == '.vutext' else 4, 0))
    end = addr + size
    sh.append(struct.pack('<10I', name_off['.bss'], SHT_NOBITS, FLAGS['.bss'], end, off + size, bss_end - end,
                          0, 0, 16, 0))
    shstrndx = len(sh)
    sh.append(struct.pack('<10I', name_off['.shstrtab'], SHT_STRTAB, 0, 0, strtab_off, len(names), 0, 0, 1, 0))
    for s in sh:
        out += s
    # e_shoff, then e_shentsize, e_shnum, e_shstrndx
    struct.pack_into('<I', out, 32, shoff)
    struct.pack_into('<HHH', out, 46, 40, len(sh), shstrndx)

    tmp = dst + '.tmp'
    with open(tmp, 'wb') as o:
        o.write(out)
    os.replace(tmp, dst)
    for n, lo, hi in regions:
        print('%-8s %08X-%08X %8d bytes' % (n, lo, hi, hi - lo))
    print('.bss     %08X-%08X %8d bytes' % (end, bss_end, bss_end - end))
    print('wrote', dst)
    return 0


if __name__ == '__main__':
    sys.exit(main())
