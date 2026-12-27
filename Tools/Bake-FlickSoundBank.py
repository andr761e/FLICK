"""Bake the approved Sound Lab edits. Only the single PCM bank is required at runtime."""
from pathlib import Path
import argparse
import io
import math
import struct
import wave
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
LAB = ROOT / 'Deliverables/SoundLab'
DEST = ROOT / 'Content/Audio/FLICK.sfx'
RATE = 48000
# Numeric keys are independent of Unreal enum order. Keep in sync with FlickSoundBank.h.
PICKS = {
    'P': '01A 02A 03A 04A 05A 06A 07A 08A 09A',
    'A': '01A 02B 03B 04A 06A',
    'B': '02B 04C',
    'T': '01C 02C 03B 04C 05B 06C 07A 08B 09B 10C 11B 12C',
    'S': '01A 02B 03C 04C 05C 06C 07C 08C 09B 10B 11C 12C 13C 14C',
    'K': '01B 02B 03C 04C 05C 06C 07C 08C 09B 10B 11C 12C 13C 14C 15B 16B 17B 18A 19B 20B',
    'U': '02A 03A 05C 07A 08B 09C',
}
# Split at the actual seal / landing transient, not the midpoint of the file.
LANDING_MS = [0, 381, 120, 120, 120, 120, 120, 120, 382, 382, 63, 120, 120, 120]


def ms(n):
    return round(RATE*n/1000)


def taper(x, attack=1, release=8):
    x = x.copy()
    for side, time in [(x, attack), (x[::-1], release)]:
        n = min(ms(time), len(side))
        side[:n] *= np.sin(np.linspace(0, math.pi/2, n))**2
    return x


def fit(x, duration):
    return np.interp(np.linspace(0, len(x)-1, ms(duration)), np.arange(len(x)), x)


def wake(x):
    # The audition contained a pass-by envelope. Remove its quiet ends and
    # equal-power splice the moving section. The game drives the envelope.
    x = x[ms(240):ms(1030)].copy()
    n = ms(160)
    angle = np.linspace(0, math.pi/2, n)
    x[-n:] = x[-n:]*np.cos(angle) + x[:n]*np.sin(angle)
    x = x[n:]
    # Level the sustained sound with a slow envelope, leaving grain transients.
    sq = np.cumsum(np.r_[0, np.pad(x*x, ms(80), mode='wrap')])
    rms = np.sqrt((sq[ms(160):]-sq[:-ms(160)])/ms(160))
    return x*np.clip(.058/np.maximum(.001, rms[:-1]), .65, 2.4)


def prepare(key, x):
    if key in (202, 203):
        # The board rises in 75 ms and retracts in 300 ms. Use the accelerating
        # portion of the servo and isolate the lock so it can never fire early.
        if key == 202:
            motor, stop = fit(x[ms(401):ms(515)], 75), x[ms(539):]
        else:
            motor, stop = fit(x[ms(13):ms(414)], 300), x[ms(448):]
        yield key+1000, taper(motor, 4, 6)
        yield key, taper(stop, .6, 18)*2.1
    elif 400 < key < 500:
        yield key, wake(x)
    elif 501 < key <= 514:
        # Energy Beam has a long upward sweep. Let it peak on contact
        # rather than half a second after the filaments converge.
        if key == 507:
            yield key+1000, taper(x[:ms(565)], 22, 7)
            yield key, taper(x[ms(120):ms(323)], .5, 65)
            return
        cut = ms(LANDING_MS[key-501])
        gather = x[:cut]
        # Extend short ripples backwards as a quiet suction into the drop.
        if cut < ms(200):
            gather = np.r_[taper(x[cut:cut+ms(235)][::-1], 120, 25)*.43, taper(gather)]
        yield key+1000, taper(gather, 30, 5)
        # The two atmospheric samples have long sustained tails. Fit the
        # floor pulse into the visible galaxy / spirit afterglow.
        if key in (513, 514):
            yield key, taper(x[cut:cut+ms(770)], .5, 420)
        else:
            yield key, taper(x[cut:], .5, 58)
    elif key in (602, 618):
        # The pressure rings have three distinct leading edges. Echo only the
        # short attack of this same recording, fading each successive crest.
        spacing = ms(135 if key == 602 else 70)
        impact = taper(x, .4, 35)
        crest = taper(x[:spacing], 1, 25)
        for i, weight in enumerate((.39, .22), 1):
            impact[i*spacing:(i+1)*spacing] += crest*weight
        yield key, impact
    elif key == 606:
        # Phase Collapse implodes for 460 ms before the outward shock.
        yield key+1000, taper(fit(x[:ms(183)], 460), 16, 8)
        yield key, taper(x[ms(182):], .5, 18)
    elif key // 100 == 6:
        # Shorten the "pull" before immediate outward bursts. Preserve the
        # longer anticipation on smoke, fluid and spiralling particle effects.
        trim = {603:139,604:150,605:126,607:155,608:86,611:135,612:125,613:56,614:38}
        yield key, taper(x[ms(trim.get(key, 0)):], 3 if key in trim else .4, 35)
    else:
        yield key, taper(x[ms(5):], .4, 12)


def bake(check=False):
    samples = {}
    for group, ids in PICKS.items():
        for suffix in ids.split():
            path, = LAB.glob('0*/'+group+suffix+' - *.wav')
            with wave.open(str(path)) as f:
                assert (f.getframerate(), f.getnchannels(), f.getsampwidth()) == (RATE,1,2)
                x = np.frombuffer(f.readframes(f.getnframes()), '<i2') / 32768.
            key = ('PABTSKU'.index(group)+1)*100 + int(suffix[:2])
            for code, clip in prepare(key, x):
                assert code not in samples and .001 < max(abs(clip)) < .999
                # Temper repetitive high tones and sustained bass under impacts.
                trim = {403:.87, 407:.9, 410:.83, 411:.65, 412:.82, 513:.72,
                        514:.85, 604:.87, 607:.86, 610:.8, 614:.72, 618:.92}
                samples[code] = np.round(clip*trim.get(code, 1)*32767).astype('<i2').tobytes()
    with io.BytesIO() as f:
        f.write(struct.pack('<4sII', b'FSX1', RATE, len(samples)))
        for key, pcm in sorted(samples.items()):
            f.write(struct.pack('<II', key, len(pcm)//2))
            f.write(pcm)
        bank = f.getvalue()
    if check:
        if DEST.read_bytes() != bank:
            raise SystemExit("Bank differs from the selected Sound Lab sources")
    else:
        DEST.parent.mkdir(parents=True, exist_ok=True)
        DEST.write_bytes(bank)
    print(len(samples), 'clips including split cues,', len(bank), 'bytes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Compare the staged bank without writing it.')
    bake(parser.parse_args().check)
