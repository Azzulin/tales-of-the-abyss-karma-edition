"""Names the music in a recording of the game's mix, second by second, by comparing it with tracks of the disc.

usage: python tools/heard_music.py IMAGE RECORDING.wav TRACK...      (T002 D022 B001: TOA_SFXBGM_T002.ADX and so on)
The recording: PS2X_CRI_REALTIME=0 TOA_CRI_AUDIO_DUMP=file.wav, muted or not. A track takes some ten seconds to decode. Needs numpy.
"match" is the correlation of a second with the best place in a track, 1 the same; under 0.55 none is named (other sounds over it, or another track).
"""
import math
import struct
import sys

import numpy as np

from sb7 import archive

RATE = 6000  # compared at


def track(d):  # CRI's ADX, the left channel
    at, channels, cut = struct.unpack_from('>H', d, 2)[0] + 4, d[7], struct.unpack_from('>H', d, 16)[0]
    a, b = math.sqrt(2) - math.cos(2 * math.pi * cut / 48000), math.sqrt(2) - 1
    c = (a - math.sqrt((a + b) * (a - b))) / b
    c1, c2 = int(c * 8192), int(-c * c * 4096)
    n = (len(d) - at) // (18 * channels)
    frames = np.frombuffer(d, np.uint8, n * 18 * channels, at).reshape(n, channels, 18)[:, 0]
    scale = (frames[:, 0].astype(int) << 8 | frames[:, 1]) + 1
    nibbles = np.empty((n, 32), int)
    nibbles[:, 0::2], nibbles[:, 1::2] = frames[:, 2:] >> 4, frames[:, 2:] & 15
    nibbles[nibbles > 7] -= 16
    out, one, two = [], 0, 0
    for v in (nibbles * scale[:, None]).ravel().tolist():
        s = max(-32768, min(32767, v + ((c1 * one + c2 * two) >> 12)))
        out.append(s)
        one, two = s, one
    return thin(np.array(out))


def thin(x):
    return x[:len(x) // 8 * 8].reshape(-1, 8).mean(1).astype(np.float32)


def best(second, tracks):
    if np.sqrt((second ** 2).mean()) < 20:
        return 'silence', 0.0, 0.0
    second = second - second.mean()
    found = '?', 0.0, 0.0
    for name, t in tracks.items():
        size = 1 << (len(t) + len(second) - 1).bit_length()
        c = np.fft.irfft(np.fft.rfft(t, size) * np.conj(np.fft.rfft(second, size)), size)[:len(t) - len(second)]
        power = np.concatenate([[0], np.cumsum(t.astype(np.float64) ** 2)])
        level = np.sqrt(np.maximum(power[len(second):len(second) + len(c)] - power[:len(c)], 1))
        k = int(np.argmax(c / level))
        match = float(c[k] / level[k] / np.linalg.norm(second))
        if match > found[1]:
            found = name, match, k / RATE
    return found


if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    with open(sys.argv[1], 'rb') as image:
        volume, files = archive(image, 'TO7BGM.CVM')
        tracks = {n: track(volume.read(*files[f'TOA_SFXBGM_{n}.ADX'])) for n in sys.argv[3:]}
    sound = np.frombuffer(open(sys.argv[2], 'rb').read()[44:], np.uint8)
    sound = thin(sound[:len(sound) // 4 * 4].view(np.int16).reshape(-1, 2)[:, 0])
    last = None
    for i in range(0, len(sound) - RATE, RATE):
        name, match, where = best(sound[i:i + RATE], tracks)
        name = name if match > 0.55 or name == 'silence' else '?'
        if name != last:
            print(f'{i // RATE:5d} s  {name:8} match {match:.2f}, {where:.1f} s into it')
            last = name
    print(f'{len(sound) // RATE:5d} s  end')
