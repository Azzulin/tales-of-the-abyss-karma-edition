"""Battles with random swaps (docs/fork/battle-roster.md), each brought to its end and back to the field.

usage: python tools/battle_stress.py RUN SECONDS FORMATION...     (from the repository; FORMATION in hex, as 15B)

build/runs/RUN/run.bat must start the game with PS2X_PAD_FIFO=build\\runs\\RUN\\fifo.txt, TOA_ROSTER_LOG=1, TOA_SWAP_INTERVAL=0 and
PS2X_MEMCARD=0 (a button meant for the results can reach a save point), with its output in build\\runs\\RUN\\log.txt. SEED
picks the sequence, RESONANCE (0 to 1) how often Luke's arte takes a swap's place. A battle that does not end leaves pictures and stuck.bin (EE RAM) in the run folder. Only the game
started here is stopped.
"""
import os, random, subprocess, sys, time

run, seconds, formations = sys.argv[1], float(sys.argv[2]), sys.argv[3:]
random.seed(int(os.environ.get('SEED', '7')))
folder = os.path.join('build', 'runs', run)
fifo, log = os.path.join(folder, 'fifo.txt'), os.path.join(folder, 'log.txt')


def games():
    out = subprocess.run(['tasklist', '/fo', 'csv', '/nh', '/fi', 'imagename eq toa.exe'], capture_output=True, text=True).stdout
    return {line.split(',')[1].strip('"') for line in out.splitlines() if line.startswith('"toa')}


def send(line):
    with open(fifo, 'a', newline='\n') as f:
        f.write(line + '\n')


def text():
    return open(log, encoding='utf-8', errors='replace').read()


def random_swap():
    if random.random() < float(os.environ.get('RESONANCE', '0')):
        send(random.choice(['!cmd resonance', 'r3:0.1']))
    elif random.random() < 0.6:
        send('!cmd call %d %d' % (random.randrange(4), random.randrange(1, 8)))
    else:
        send('l2:0.1'); time.sleep(0.3)
        for _ in range(random.randrange(4)):
            send('up:0.08'); time.sleep(0.2)
        send(random.choice(['left:0.1', 'right:0.1', 'down:0.1', 'circle:0.1']))
    time.sleep(random.uniform(0.3, 1.2))


open(fifo, 'w').close()
before = games()
game = subprocess.Popen(['cmd', '/c', os.path.abspath(os.path.join(folder, 'run.bat'))])
time.sleep(25); send('!load'); time.sleep(6)
for formation in formations:
    mark = len(text())
    for line in ('!poke BD0C88 61', '!poke BD0C8C ' + formation, '!poke 6D2C0C 80060008'):
        send(line); time.sleep(0.25)
    end = time.time() + 40
    while 'battle state 6\n' not in text()[mark:] and time.time() < end and game.poll() is None:
        time.sleep(0.2)
    if 'battle state 6\n' not in text()[mark:]:
        print(formation, 'no fight; exit code', game.poll()); break
    start, state = time.time(), '6'
    while time.time() - start < seconds + 60 and game.poll() is None:
        seen = text()[mark:]
        state = seen[seen.rindex('battle state ') + 13:].split()[0]
        if 'the battle ends' in seen or state in ('11', '0', '1', '2'):
            break
        if state == '6' and time.time() - start < seconds:
            send('cross:0.06'); random_swap()
        elif state == '6':
            if seen.rfind('choice open') > seen.rfind('choice closed'): # a refused choice stays open, as a menu does
                send('circle:0.1'); time.sleep(0.4)
            send('!cmd weaken'); send('cross:0.1'); time.sleep(0.7)
        elif state in ('9', '10', '266'): # the results
            send('cross:0.1'); time.sleep(1.2)
        else:
            time.sleep(0.3)
    seen = text()[mark:]
    failed = game.poll() is not None or 'missing-target' in seen
    print(formation, '%.0f s' % (time.time() - start), {'6': 'NOT ENDED', '11': 'lost'}.get(state, 'won'), seen.count('] swap '), 'swaps',
          seen.count('cut short'), 'cut', seen.count('no swap'), 'refused', 'window closed by hand' if 'window close requested' in seen else 'CRASH' if failed else '', flush=True)
    if state == '6':
        for _ in range(3):
            send('!shot'); send('!cmd roster'); time.sleep(1.5)
        send('!dump ' + folder.replace('\\', '/') + '/stuck.bin'); time.sleep(3)
    if state in ('6', '11') or failed:
        break
    time.sleep(7)
print('alive', game.poll() is None)
for pid in games() - before:
    subprocess.run(['taskkill', '/f', '/pid', pid], capture_output=True)
