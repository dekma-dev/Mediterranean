"""Local score, dialogue, sound design and timed captions for False Call.

Uses only the project's existing soundtrack masters, field recordings, and
the local Russian takes made by trailer-voices.ps1. No downloads or playback.
"""
import argparse
import json
import wave
from pathlib import Path
import numpy as np

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--workspace', type=Path, default=root / 'build-trailer-bells')
parser.add_argument('--sources', type=Path, default=root / 'build-audio-recordings')
args = parser.parse_args()
dest = args.workspace / 'release'
dest.mkdir(parents=True, exist_ok=True)
lines = json.loads((root/'scripts'/'trailer-lines.json').read_text(encoding='utf8'))
rate = 48000
seconds = 66
size = seconds * rate
t = np.arange(size) / rate
rng = np.random.default_rng(66981)
score, voice, foley = [np.zeros((size, 2), np.float32) for _ in range(3)]
duck = np.ones(size)
pi = np.pi


def wav(path, speed=1., start=0., length=100):
    with wave.open(str(path), 'rb') as w:
        sr, n = w.getframerate(), w.getnchannels()
        w.setpos(round(sr * start))
        raw = w.readframes(round(sr * length))
        if w.getsampwidth() == 3:
            a = np.frombuffer(raw, np.uint8).reshape(-1, 3).astype(np.int32)
            v = a[:, 0] + (a[:, 1] << 8) + (a[:, 2] << 16)
            v = ((v ^ 8388608) - 8388608).astype(np.float32) / 8388608
        elif w.getsampwidth() == 2:
            v = np.frombuffer(raw, '<i2').astype(np.float32) / 32768
        else:
            raise ValueError(path)
    v = v.reshape(-1, n)
    when = np.arange(0, len(v), sr * speed / rate)
    return np.stack([np.interp(when, np.arange(len(v)), c) for c in v.T], axis=1)


def env(time, a, b):
    f = np.clip((time - a) / (b - a), 0., 1.)
    return f * f * (3 - 2 * f)


def add(bus, at, clip, level=1., pan=0.):
    i = round(at * rate)
    n = min(len(clip), size - i)
    assert i >= 0 and n > 0
    a = clip[:n]
    if a.ndim == 1:
        a = a[:, None]
    bus[i:i+n] += a * level * np.sqrt([1 - pan, 1 + pan])


def band(x, low, high):
    # Zero padding keeps the attack outside the tail of the symmetric filter.
    padded = 1 << (len(x) + 16384).bit_length()
    freq = np.fft.rfftfreq(padded, 1/rate)
    response = env(freq, low * .41, low) * env(freq, high * 1.32, high * .77)
    return np.fft.irfft(np.fft.rfft(x, padded) * response, padded)[:len(x)]


def peak(x):
    return x / max(1e-7, np.max(np.abs(x)))


def noise(length, low, high):
    x = band(rng.normal(size=length), low, high)
    return x / max(1e-7, np.std(x))


def space(bus, at, dry, wet, decay):
    # Independent late fields and a few coherent stone-wall reflections.
    for channel in range(2):
        n = int(rate * decay)
        tt = np.arange(n) / rate
        ir = noise(n, 180, 3950) * np.exp(-5.9 * tt / decay) * env(tt, .03, .092)
        ir = ir / np.linalg.norm(ir)
        for delay, gain in ((.037, .41), (.063, .28), (.133, .23)):
            ir[int(rate * (delay + channel * .006))] += gain
        span = 1 << (len(ir) + len(dry)).bit_length()
        a = np.fft.irfft(np.fft.rfft(dry, span) * np.fft.rfft(ir, span), span)
        start = round(at * rate)
        count = min(len(dry)+n, size - start)
        bus[start:start+count, channel] += a[:count] * wet


def clock(v):
    ms = round(1000*v)
    return f'00:{ms//60000:02}:{ms//1000%60:02},{ms%1000:03}'


subtitles = []
last = 0
for i, (at, role, _, _, text) in enumerate(lines):
    male = role == 'Pavel'
    line = wav(args.workspace/'dialogue'/f'line-{i:02}.wav', .934 if male else .971)[:, 0]
    audible = np.flatnonzero(np.abs(line) > .004)
    line = line[max(0, audible[0]-1152):audible[-1]+2700]
    # Keep the centre consonants dry and let the vowels ring in the side field.
    line = band(line, 75 if male else 108, 7200)
    line += .25*band(line, 1800, 3900) + (.29 if male else .16)*band(line, 110, 225)
    line = np.tanh(peak(line)*2.4)
    line *= .128 / np.std(line)
    line = .63 * np.tanh(line/.61)
    end = at + len(line)/rate
    if at < last:
        raise RuntimeError('Overlapping dialogue at ' + str(at))
    print(role, round(at, 2), round(end, 2), round(np.std(line), 3))
    last = end
    add(voice, at, line)
    space(voice, at, line, .134 if male else .185, 1.73 if male else 2.3)
    duck = np.minimum(duck, 1-.67*env(t, at-.34, at+.06)*env(t, end+.58, end-.035))
    subtitles.append([at, end, text])

# Group the short takes into natural subtitle phrases.
for a, b in ((0, 2), (3, 3), (4, 4), (5, 6), (7, 8), (9, 9), (10, 10),
             (11, 11), (12, 12), (13, 13)):
    if a == 0:
        cues = []
    words = ' '.join(row[2] for row in subtitles[a:b+1])
    cues.append(f'{len(cues)+1}\n{clock(subtitles[a][0])} --> {clock(subtitles[b][1]+.21)}\n{words}\n')
(dest/'Mediterranean-False-Call-RU.srt').write_text('\n'.join(cues), encoding='utf-8-sig')

# The first hymn builds from strings into choir. The bells carry through the
# break in the score. The second hymn lands its brass cadence on the seal.
hymn = wav(args.sources/'Fantasy Choir 1.wav', 1.05, 1.87, 46.9)
add(score, 0, hymn, .57)
score *= (env(t, .34, 4.5)*env(t, 44.56, 43.13))[:, None]
tail = wav(args.sources/'Fantasy Choir 3.wav', 1., 69.2, 20.9)
tt = np.arange(len(tail))/rate
add(score, 45.5, tail*(env(tt, .6, 5.7)*env(tt, 20.47, 18.56))[:,None], .61)
score *= (1-.85*env(t, 56.76, 57.62)*env(t, 60.29, 59.41))[:, None]


def toll(at, note, level, muffled=False):
    tt = np.arange(int(rate*5.1))/rate
    # Split partials make a slow beat around the hum and the minor third.
    y = np.zeros_like(tt)
    for k, gain, damping in ((.5,.32,.63),(1,.62,.87),(1.192,.23,.91),
                             (1.507,.31,1.28),(2.01,.32,.91),(2.68,.19,1.9),(3.91,.11,3.2)):
        if muffled and k > 1.5:
            continue
        for v in (1, 1.0032):
            y += gain*np.sin(2*pi*note*k*v*tt)*np.exp(-damping*tt)
    y = peak(y*env(tt, 0, .012)*env(tt, 5.07, 4.5))*level
    add(foley, at, y)
    space(foley, at, y, .27, 3.69)
    if not muffled:
        add(foley, at, peak(wav(args.sources/'bell.wav', .52)), level*.27)


def hit(at, gain, pitch=54, pan=0.):
    tt = np.arange(int(rate*1.63))/rate
    wave1 = np.sin(2*pi*(pitch*tt+2.28*(1-np.exp(-31*tt))))
    wave2 = np.sin(2*pi*(pitch*1.49*tt+1.12*(1-np.exp(-41*tt))))
    y = wave1*np.exp(-4.33*tt)+.58*wave2*np.exp(-7*tt)
    y += .36*noise(len(tt),65,340)*np.exp(-9*tt)+.21*noise(len(tt),770,4700)*np.exp(-42*tt)
    y = peak(y*env(tt,0,.004))*gain
    add(foley,at,y,pan=pan)
    space(foley,at,y,.22,2.41)


def sweep(at, length, level, direction=1):
    tt = np.arange(int(rate*length))/rate
    x = tt/length
    air = noise(len(tt),95,805)+.21*noise(len(tt),1300,4800)
    wind = air*x**2*env(x,1,.799)
    add(foley,at-length*.84,peak(wind)[:,None]*np.sqrt(np.stack([1-direction*(x-.5),1+direction*(x-.5)],axis=1)),level)


for at, gain in ((1.,.39),(2.5,.345),(4.68,.388),(30.11,.29),(43.32,.39),(60.07,.42)):
    toll(at,146.83,gain)
    hit(at,gain*.71,49)
toll(46.54,110,.24,True)
toll(48.44,110,.15,True)
for k, at in enumerate((9.47,13.99,15.76,20.98,27.52,31.47,33.55,35.5,37.1,38.2,39.67,41.53,42.35,43.31,49.95,51.5,53.1,55.72,56.41,60.16,62.63)):
    hit(at, .405 if at in (13.99,27.52,43.31,56.41,60.16) else .246, 43+7*(k%4), .28*(-1)**k)
for k,at in enumerate((4.66,9.52,13.96,20.97,27.43,29.46,31.44,35.47,37.19,38.77,40.49,42.28,43.31,49.96,51.45,53.09,55.91,60.05)):
    sweep(at,1.56 if k<7 or k==17 else .68,.153 if at!=60.05 else .265,(-1)**k)
for name, at, gain, speed in (('fireball',15.42,.11,.65),('handbow-release',36.32,.221,.81),
                                ('fireball',39.15,.237,.87),('fireball',43.13,.197,.56)):
    add(foley,at,peak(wav(args.sources/(name+'.wav'),speed)),gain)

for pan in (-.71,.71):
    tt = np.arange(10*rate)/rate
    sea = (.021*noise(len(tt),42,268)+.011*noise(len(tt),224,3240))
    sea *= env(tt,0,3)*env(tt,10,9.37)*(.43+env(tt,5,9.19))
    add(foley,47.05,sea,pan=pan)
    opening = noise(len(tt),46,267)*env(tt,0,1.09)*env(tt,9.7,6.72)
    add(foley,0,opening,.016,pan)

master = score*duck[:,None]+voice+foley*(.62+.38*duck[:,None])
master *= (env(t,0,.37)*env(t,65.93,64.27))[:,None]
master = .846*np.tanh(master*1.349)
assert np.all(np.isfinite(master))
pcm = np.round(master*32767).astype('<i2')
(dest/'music.pcm').write_bytes(pcm.tobytes())
with wave.open(str(args.workspace/'mix.wav'),'wb') as w:
    w.setparams((2,2,rate,0,'NONE','NONE'))
    w.writeframes(pcm.tobytes())
print('Seconds',len(master)/rate,'RMS',np.std(master),'peak',abs(master).max())
