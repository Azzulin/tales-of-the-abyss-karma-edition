"""Copy the saves of one game from a PS2 memory card image of any size into a new 8 MB card image with ECC.

usage: python -I tools/card_to_8mb.py SRC.ps2 DST.ps2 [PREFIX]     (SRC is only read; PREFIX default BASLUS-21386)
For a PCSX2 card larger than 8 MB, which the save import refuses: DST then goes to memcards/Mcd001.ps2. Uses tools/mcformat.py
for the empty card's layout and ECC. Check: reading DST back gives the same files as SRC's saves.
"""
import importlib.util
import struct
import sys
from pathlib import Path

spec = importlib.util.spec_from_file_location("mcformat", Path(__file__).resolve().parent / "mcformat.py")
mc = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mc)


class Src:
    def __init__(self, path):
        data = Path(path).read_bytes()
        assert data.startswith(b"Sony PS2 Memory Card Format")
        page, per = struct.unpack_from("<HH", data, 0x28)
        clusters, self.first, _, self.root = struct.unpack_from("<IIII", data, 0x30)
        self.ifc = struct.unpack_from("<32I", data, 0x50)
        raw = page + (16 if len(data) >= clusters * per * (page + 16) else 0)
        self.csize = page * per
        self.read = lambda n: b"".join(data[(n * per + i) * raw:(n * per + i) * raw + page] for i in range(per))

    def next(self, c):
        per = self.csize // 4
        table = struct.unpack_from("<I", self.read(self.ifc[c // per // per]), c // per % per * 4)[0]
        return struct.unpack_from("<I", self.read(table), c % per * 4)[0]

    def chain(self, c, length):
        out = bytearray()
        while len(out) < length:
            out += self.read(self.first + c)
            link = self.next(c)
            if link == 0xFFFFFFFF:
                break
            c = link & 0x7FFFFFFF
        return bytes(out[:length])

    def raw_entries(self, c, count):
        data = self.chain(c, count * 512)
        return [data[i:i + 512] for i in range(0, len(data), 512)]


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    src, dst = Src(sys.argv[1]), Path(sys.argv[2])
    prefix = sys.argv[3] if len(sys.argv) == 4 else "BASLUS-21386"
    assert src.csize == mc.CLUSTER
    root_count = struct.unpack_from("<I", src.read(src.first + src.root), 4)[0]
    saves = []
    for e in src.raw_entries(src.root, root_count):
        mode, _, length = struct.unpack_from("<HHI", e)
        name = e[0x40:0x60].split(b"\0")[0].decode("latin1")
        if mode & 0x8000 and mode & 0x20 and name.startswith(prefix):
            start = struct.unpack_from("<I", e, 0x10)[0]
            inner = src.raw_entries(start, length)
            files = []
            for f in inner[2:]:
                fmode, _, flen = struct.unpack_from("<HHI", f)
                if fmode & 0x8000:
                    files.append((f, src.chain(struct.unpack_from("<I", f, 0x10)[0], flen) if flen else b""))
            saves.append((e, inner[0], inner[1], files))
            print(name, len(files), "files")

    # Build on the formatted empty card: clusters are allocatable numbers (0 = root).
    image = bytearray(mc.image())
    raw_page = mc.PAGE + mc.SPARE
    fat = {}
    content = {}
    free = [1]

    def alloc(data):
        n = max(1, -(-len(data) // mc.CLUSTER))
        first = free[0]
        for i in range(n):
            fat[first + i] = 0x80000000 | (first + i + 1) if i < n - 1 else mc.FAT_END
            content[first + i] = data[i * mc.CLUSTER:(i + 1) * mc.CLUSTER].ljust(mc.CLUSTER, b"\0")
        free[0] += n
        return first

    root_entries = [None, None]  # "." and ".." from the formatted card, kept
    for index, (entry, dot, dotdot, files) in enumerate(saves, start=2):
        new_files = []
        for f, data in files:
            f = bytearray(f)
            struct.pack_into("<I", f, 0x10, alloc(data) if data else 0)
            new_files.append(bytes(f))
        dot = bytearray(dot)
        struct.pack_into("<II", dot, 0x10, 0, index)  # parent: the root, at this index
        dirdata = bytes(dot) + bytes(dotdot) + b"".join(new_files)
        entry = bytearray(entry)
        struct.pack_into("<I", entry, 4, 2 + len(new_files))
        struct.pack_into("<I", entry, 0x10, alloc(dirdata))
        root_entries.append(bytes(entry))

    def put_cluster(alloc_n, data):
        cluster = mc.ALLOC_OFFSET + alloc_n
        for p in range(mc.PAGES_PER_CLUSTER):
            page = cluster * mc.PAGES_PER_CLUSTER + p
            image[page * raw_page:(page + 1) * raw_page] = mc.written(bytes(data[p * mc.PAGE:(p + 1) * mc.PAGE]))

    def get_cluster(alloc_n):
        cluster = mc.ALLOC_OFFSET + alloc_n
        return b"".join(image[(cluster * 2 + p) * raw_page:(cluster * 2 + p) * raw_page + mc.PAGE] for p in range(2))

    # Root: its first cluster (0) holds "." and ".."; more entries need more clusters chained from it.
    old = get_cluster(0)
    dot = bytearray(old[:512])
    struct.pack_into("<I", dot, 4, len(root_entries))
    rootdata = bytes(dot) + old[512:1024] + b"".join(root_entries[2:])
    chunks = [rootdata[i:i + mc.CLUSTER].ljust(mc.CLUSTER, b"\0") for i in range(0, len(rootdata), mc.CLUSTER)]
    put_cluster(0, chunks[0])
    prev = 0
    for chunk in chunks[1:]:
        n = free[0]
        free[0] += 1
        content[n] = chunk
        fat[prev] = 0x80000000 | n
        fat[n] = mc.FAT_END
        prev = n
    for n, data in content.items():
        put_cluster(n, data)
    # FAT clusters: entries per cluster = 256; the FAT lives right after the indirect FAT.
    fat_first = mc.FIRST_IFC + mc.IFC_CLUSTERS
    for n, value in fat.items():
        fc = fat_first + n // mc.ENTRIES
        page = fc * 2 + (n % mc.ENTRIES) * 4 // mc.PAGE
        at = page * raw_page
        data = bytearray(image[at:at + mc.PAGE])
        struct.pack_into("<I", data, (n % mc.ENTRIES) * 4 % mc.PAGE, value)
        image[at:at + raw_page] = mc.written(bytes(data))
    dst.write_bytes(bytes(image))
    print("wrote", dst, len(saves), "saves,", free[0] - 1, "clusters used")


main()
