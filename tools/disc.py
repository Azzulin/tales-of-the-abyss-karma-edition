#!/usr/bin/env python3
"""Disc image tools for Tales of the Abyss (USA, SLUS-21386; Japan, SLPS-25586).

  python tools/disc.py check   <image.iso>            is this the supported disc, and a good dump?
  python tools/disc.py extract <image.iso> <outdir>   write the files the build needs to <outdir>
  python tools/disc.py verify  <outdir>               are the files extract wrote there all present and unchanged?

The image is only read. extract writes the main executable, SYSTEM.CNF, the IOP modules and the four code
overlays from TO7ROOT.CVM, and refuses files whose SHA-1 differs from the retail disc. Exit code 0 = OK.
"""
import argparse
import hashlib
import os
import struct
import sys
import zlib

SEC = 2048
BOOT = b'cdrom0:\\SLUS_213.86;1'
# Redump disc 3798: Tales of the Abyss (USA), version 1.00, one DVD-5 track.
REDUMP = {'size': 4048191488, 'crc32': '17988afa', 'md5': '7629b262da685bc46fcb1e6d5fc831e0',
          'sha1': 'ee645c3a336cebb2a087bcbf7ef47f8d437d5533'}
# CRI CVM (ROFS): the ISO9660 image starts after the CVMH and ZONE headers; it is not scrambled on this disc.
CVM_ISO_OFF = 0x1800
OVERLAY_CVM = 'TO7ROOT.CVM'
# SHA-1 of every file extract writes, from the retail disc.
FILES = {
    'SYSTEM.CNF': 'd982570ec80f4639d722844a9ab78a25d61fe2c2',
    'SLUS_213.86': '14433ab91a8d93a83a34cefba41b93d843912bb2',
    'IOPRP300.IMG': '13e6a7b48c3af96840c6a7f6a2bd807c504a60a3',
    'IRXARC.BIN': '30911d45c2b971a1e9e62b2243b9212337f66626',
    'CEI.IRX': 'd8b4bf2c50ad562c7f2484457516e912fca77faa',
    'PFM.IRX': '87371b3924bfca183ea682d60e144e0a2a5d0715',
    'SDM.IRX': '8590d26f8038f5c161c85a6aedcff5d5fd98e238',
    'OV_PDVD_BTL_US.OVL': '187902b1495ad7f4b61d68738c748b0bdd02430c',
    'OV_PDVD_FIELD_US.OVL': '2d019c6db8afe9436ac38d283f20657ddc98eca3',
    'OV_PDVD_SFD_US.OVL': '28acbd182fb42f87dfe5d9a79345a79b60bb0701',
    'OV_PDVD_SKIT_US.OVL': 'dd4d5760f7f556a18478030770e5392b47513e82',
}
# The one other digest accepted per file: SLUS_213.86 of an undubbed image made from the USA disc (one word differs,
# which the recompiled code never reads).
ALT = {'SLUS_213.86': '2084196b15f559e3ecd8a2d30694fc273cdf9fe5'}
# The Japanese release (SLPS-25586, VER 1.05; toa_jp): the same files, its overlays without the _US suffix.
JP_FILES = {
    'SYSTEM.CNF': 'd982570ec80f4639d722844a9ab78a25d61fe2c2',  # TO7ROOT.CVM's copy (as on the USA disc), as extract takes it
    'SLPS_255.86': '2d49d09817f38849273cbbf899a8387ebc808fd8',
    'IOPRP300.IMG': '13e6a7b48c3af96840c6a7f6a2bd807c504a60a3',
    'IRXARC.BIN': '30911d45c2b971a1e9e62b2243b9212337f66626',
    'CEI.IRX': '187595b9c6432cdb7ea7c0847f3f20d22058e428',
    'PFM.IRX': '2fa3e83a11bf0582ed8319257b2994cd0b9315e1',
    'SDM.IRX': '081fdadeffd4ac9d9b00a6decbe232f1d3459e96',
    'OV_PDVD_BTL.OVL': '7c144f542721ab1f136448e7d33507e972fa8d6d',
    'OV_PDVD_FIELD.OVL': '9178be4cf6bc92705b11d1cddb2c9d97e5a7d233',
    'OV_PDVD_SFD.OVL': '2f7598a940dd3cec9d3a2bd053a761ef2164c2e9',
    'OV_PDVD_SKIT.OVL': '54e7d9922ae853bbd0a08c3d38ff31453717dc90',
}
# One entry per supported release, picked by the boot file in SYSTEM.CNF (extract, check) or by the main executable in
# the folder (verify). No Redump record of the Japanese disc is checked yet: check hashes it and says so.
PROFILES = {
    'USA': {'serial': 'SLUS-21386', 'elf': 'SLUS_213.86', 'boot': BOOT, 'files': FILES, 'alt': ALT, 'redump': REDUMP},
    'JP': {'serial': 'SLPS-25586', 'elf': 'SLPS_255.86', 'boot': b'cdrom0:\\SLPS_255.86;1', 'files': JP_FILES,
           'alt': {}, 'redump': None},
}


def known(name, digest, prof=PROFILES['USA']):
    return digest in (prof['files'][name], prof['alt'].get(name))


class DiscError(Exception):
    pass


def read_at(f, base, limit, lba, size):
    off = base + lba * SEC
    if lba < 0 or size < 0 or off + size > limit:
        raise DiscError('an entry points outside the image (LBA %d, %d bytes): the image is truncated or '
                        'is not this disc' % (lba, size))
    f.seek(off)
    data = f.read(size)
    if len(data) != size:
        raise DiscError('short read at LBA %d' % lba)
    return data


def walk(f, base, limit, lba, size, prefix, out, depth=0):
    if depth > 16:
        raise DiscError('directory tree deeper than 16 levels: not an ISO9660 image of this disc')
    data = read_at(f, base, limit, lba, size)
    i = 0
    while i < len(data):
        ln = data[i]
        if ln == 0:  # records never cross a sector; the rest of this one is padding
            i = (i // SEC + 1) * SEC
            continue
        if ln < 34 or i + ln > len(data):
            raise DiscError('bad directory record in /%s' % prefix)
        rec = data[i:i + ln]
        i += ln
        elba, esz = struct.unpack_from('<I', rec, 2)[0], struct.unpack_from('<I', rec, 10)[0]
        name = rec[33:33 + rec[32]]
        if name in (b'\0', b'\1'):
            continue
        name = name.decode('ascii', 'replace').split(';')[0]
        if rec[25] & 2:
            walk(f, base, limit, elba, esz, prefix + name + '/', out, depth + 1)
        else:
            out[prefix + name] = (elba, esz)


def volume(f, base, limit):
    """{path: (lba, size)} of the ISO9660 volume at byte offset base (LBAs relative to base)."""
    pvd = read_at(f, base, limit, 16, SEC)
    if pvd[1:6] != b'CD001':
        raise DiscError('no ISO9660 volume descriptor at byte %d' % (base + 16 * SEC))
    files = {}
    walk(f, base, limit, struct.unpack_from('<I', pvd, 156 + 2)[0], struct.unpack_from('<I', pvd, 156 + 10)[0],
         '', files)
    return files


def open_disc(path):
    f = open(path, 'rb')
    try:
        size = os.fstat(f.fileno()).st_size
        files = volume(f, 0, size)
        if 'SYSTEM.CNF' not in files:
            raise DiscError('no SYSTEM.CNF: not a PlayStation 2 disc image')
        cnf = read_at(f, 0, size, *files['SYSTEM.CNF'])
        for prof in PROFILES.values():
            if prof['boot'] in cnf:
                return f, size, files, prof
        raise DiscError('SYSTEM.CNF boots neither SLUS_213.86 nor SLPS_255.86: only the USA disc (SLUS-21386) and the '
                        'Japanese disc (SLPS-25586) are supported')
    except Exception:
        f.close()
        raise


def check(args):
    f, size, _, prof = open_disc(args.image)
    redump = prof['redump']
    with f:
        print('disc     %s (SYSTEM.CNF boots %s)' % (prof['serial'], prof['boot'].decode()))
        print('size     %d bytes (Redump: %s)' % (size, redump['size'] if redump else 'no record checked'))
        sha1, md5, crc, done = hashlib.sha1(), hashlib.md5(), 0, 0
        f.seek(0)
        while True:
            block = f.read(8 << 20)
            if not block:
                break
            sha1.update(block)
            md5.update(block)
            crc = zlib.crc32(block, crc)
            done += len(block)
            if sys.stderr.isatty():
                sys.stderr.write('\rhashing  %3d%%' % (done * 100 // size))
        if sys.stderr.isatty():
            sys.stderr.write('\r')
    got = {'size': size, 'crc32': '%08x' % crc, 'md5': md5.hexdigest(), 'sha1': sha1.hexdigest()}
    for k in ('crc32', 'md5', 'sha1'):
        print('%-8s %s' % (k, got[k]))
    if redump is None:
        print('no Redump record of %s is checked here: extract still checks every file it needs.' % prof['serial'])
        return 0
    if got == redump:
        print('OK: matches the Redump dump of the USA disc, version 1.00')
        return 0
    print('DIFFERENT from the Redump dump (version 1.00): another revision, a modified image or a bad dump. '
          'extract still checks every file it needs.')
    return 1


def write_atomic(path, data):
    tmp = path + '.tmp'
    with open(tmp, 'wb') as o:
        o.write(data)
        o.flush()
        os.fsync(o.fileno())
    os.replace(tmp, path)


def extract(args):
    f, size, files, prof = open_disc(args.image)
    FILES = prof['files']
    with f:
        found = {}
        for path, (lba, n) in files.items():
            if '/' not in path and path in FILES:
                found[path] = (0, size, lba, n)
        if OVERLAY_CVM not in files:
            raise DiscError('%s is missing from the disc' % OVERLAY_CVM)
        lba, n = files[OVERLAY_CVM]
        base = lba * SEC + CVM_ISO_OFF
        limit = lba * SEC + n
        if limit > size:
            raise DiscError('%s runs past the end of the image' % OVERLAY_CVM)
        for path, (ilba, isz) in volume(f, base, limit).items():
            name = path.rsplit('/', 1)[-1]
            if name in FILES:
                found[name] = (base, limit, ilba, isz)
        missing = sorted(set(FILES) - set(found))
        if missing:
            raise DiscError('not on the disc: ' + ', '.join(missing))
        blobs, bad = {}, []
        for name in FILES:
            data = read_at(f, *found[name])
            digest = hashlib.sha1(data).hexdigest()
            ok = FILES[name] is None or known(name, digest, prof)
            print('%-22s %9d  %s%s' % (name, len(data), digest, '' if ok else '  DIFFERS'))
            if not ok:
                bad.append(name)
            blobs[name] = data
    if bad:
        raise DiscError('%s differ from the retail disc (%s); nothing was written' % (', '.join(bad), prof['serial']))
    os.makedirs(args.outdir, exist_ok=True)
    for name, data in blobs.items():
        write_atomic(os.path.join(args.outdir, name), data)
    print('wrote %d files to %s' % (len(blobs), args.outdir))
    return 0


def verify(args):
    """The build's first check (tools/generate.sh): every file extract writes is in <outdir>, byte for byte the
    retail disc's."""
    hint = 'extract it from your disc image first: python tools/disc.py extract <image.iso> %s' % args.outdir
    prof = next((p for p in PROFILES.values() if os.path.isfile(os.path.join(args.outdir, p['elf']))), PROFILES['USA'])
    FILES = prof['files']
    missing = [n for n in FILES if not os.path.isfile(os.path.join(args.outdir, n))]
    if missing:
        raise DiscError('%s: missing %s; %s' % (args.outdir, ', '.join(missing), hint))
    bad = []
    for name in FILES:
        with open(os.path.join(args.outdir, name), 'rb') as fh:
            if not known(name, hashlib.sha1(fh.read()).hexdigest(), prof):
                bad.append(name)
    if bad:
        raise DiscError('%s: not the files of the retail disc (%s): %s; %s'
                        % (args.outdir, prof['serial'], ', '.join(bad), hint))
    print('%s: the %d files of %s are present and unchanged' % (args.outdir, len(FILES), prof['serial']))
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = p.add_subparsers(dest='cmd', required=True)
    c = sub.add_parser('check', help='verify the disc image')
    c.add_argument('image')
    c.set_defaults(func=check)
    e = sub.add_parser('extract', help='write the files the build needs')
    e.add_argument('image')
    e.add_argument('outdir')
    e.set_defaults(func=extract)
    v = sub.add_parser('verify', help='check the files extract wrote')
    v.add_argument('outdir')
    v.set_defaults(func=verify)
    args = p.parse_args()
    if args.cmd in ('check', 'extract') and not os.path.isfile(args.image):
        print('error: disc image not found: %s (the Tales of the Abyss USA or Japanese disc)' % args.image,
              file=sys.stderr)
        return 1
    try:
        return args.func(args)
    except (DiscError, OSError) as ex:
        print('error: %s' % ex, file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
