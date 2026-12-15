#!/usr/bin/env python3
# Writes generated/undub_talk_variant.inc, the copy of the script "talk" command (sub_00244550) that src/undub_talk.cpp
# binds for undubbed images: the recompiled function renamed, with its branch at 0x2445e8 never taken (an undubbed
# SLUS_213.86 has a nop there: skits keep their voices). USA release only.
# The build runs it right after the recompiler (tools/generate.sh, build.bat), so the function comes from the player's
# own disc like the rest of generated/; nothing of the game is in the repository. It stops, writing nothing, when the
# recompiled function is not the one this edit was made for.
# Usage: python3 -I tools/gen_undub_talk.py <generated dir> <out .inc>
import os
import re
import sys

SOURCE = 'sub_00244550_0x244550.cpp'
SIGNATURE = 'void sub_00244550_0x244550(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {\n'
RENAMED = 'static void sub_00244550_undub(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {\n'
WORD = '    // 0x2445e8: 0x10a3001e '  # beq $a1,$v1: skip the talk's voice in skits (mode 11)
BRANCH = '        const bool branch_taken_0x2445e8 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 3));\n'
NEVER = '        const bool branch_taken_0x2445e8 = false; // undub: a nop here, the skit (mode 11) talk keeps its voice\n'
# Where the dispatcher can resume the function; with its start these are kEntries in src/undub_talk.cpp.
RESUMES = [0x2445D0, 0x2445D4, 0x244624, 0x24463C, 0x24465C, 0x24466C, 0x24467C, 0x244694]


def fail(message):
    raise SystemExit('gen_undub_talk: ' + message)


def once(text, part, what, path):
    count = text.count(part)
    if count != 1:
        fail('%s: expected one %s, found %d; the recompiler output changed, so check this tool and src/undub_talk.cpp'
             % (path, what, count))


def main(argv):
    if len(argv) != 2:
        fail('usage: gen_undub_talk.py <generated dir> <out .inc>')
    path, out = os.path.join(argv[0], SOURCE), argv[1]
    try:
        with open(path, encoding='utf-8') as f:
            text = f.read()
    except OSError as e:
        fail('cannot read the recompiled talk command: %s' % e)
    once(text, SIGNATURE, 'function sub_00244550_0x244550', path)
    once(text, WORD, 'USA branch word (0x10a3001e) at 0x2445e8', path)
    once(text, BRANCH, 'branch condition at 0x2445e8', path)
    resumes = [int(a, 16) for a in re.findall(r'^        case (0x[0-9a-f]+)u: goto label_', text, re.M)]
    if resumes != RESUMES:
        fail('%s: resumes at %s, expected %s; kEntries in src/undub_talk.cpp must match'
             % (path, [hex(a) for a in resumes], [hex(a) for a in RESUMES]))
    # From the recompiler's "// Function:" comment to the end; the includes are undub_talk.cpp's.
    start = text.rfind('// Function: sub_00244550\n', 0, text.index(SIGNATURE))
    if start < 0:
        fail('%s: no "// Function: sub_00244550" line before the function' % path)
    body = text[start:].replace(SIGNATURE, RENAMED).replace(BRANCH, NEVER)
    head = ('// Written by tools/gen_undub_talk.py from %s. Do not edit.\n' % SOURCE)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    tmp = out + '.tmp'
    with open(tmp, 'w', encoding='utf-8', newline='\n') as f:
        f.write(head + body)
    os.replace(tmp, out)
    print('gen_undub_talk: %s, %d lines' % (out, (head + body).count('\n')))


if __name__ == '__main__':
    main(sys.argv[1:])
