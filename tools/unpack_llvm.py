"""Unpacks from LLVM's Windows release only what tools/build_windows.ps1 needs: python tools/unpack_llvm.py ARCHIVE.tar.xz FOLDER (1 GB instead of 4)."""
import sys
import tarfile

PROGRAMS = {'clang-cl.exe', 'clang.exe', 'clang-scan-deps.exe', 'lld-link.exe', 'llvm-lib.exe', 'llvm-ar.exe', 'llvm-rc.exe', 'llvm-mt.exe', 'llvm-ranlib.exe', 'llvm-nm.exe'}
found = 0
safe = {'filter': 'data'} if hasattr(tarfile, 'data_filter') else {}
with tarfile.open(sys.argv[1], 'r|xz') as archive:
    for member in archive:
        parts = member.name.split('/')
        if '..' in parts or not (member.isfile() or member.isdir()):
            continue
        if parts[1:3] == ['lib', 'clang'] or (parts[1:2] == ['bin'] and parts[-1] in PROGRAMS):
            archive.extract(member, sys.argv[2], **safe)
            found += 1
print(found, 'files')
sys.exit(0 if found > 100 else 1)
