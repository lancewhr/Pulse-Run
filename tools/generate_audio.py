"""Generate Pulse Run's synth loop, failure cue and victory cue with crowd cheers."""
from pathlib import Path
import wave
import numpy as np

RATE = 44100
BEAT = 60 / 132
STEP = BEAT / 4
ROOT = Path(__file__).resolve().parents[1] / "resources" / "audio"
rng = np.random.default_rng(1230)


def note(midi):
    return 440 * 2 ** ((midi - 69) / 12)


def write(name, signal):
    signal = np.tanh(signal * 1.1)
    signal *= .86 / max(.86, np.max(np.abs(signal)))
    pcm = np.rint(signal * 32767).astype("<i2")
    with wave.open(str(ROOT / name), "wb") as output:
        output.setnchannels(2)
        output.setsampwidth(2)
        output.setframerate(RATE)
        output.writeframes(pcm.tobytes())
    print(f"{name}: {len(signal)/RATE:.2f}s, peak={np.max(np.abs(signal)):.3f}, RMS={np.sqrt(np.mean(signal**2)):.3f}")


def make_music():
    total = round(16 * 4 * BEAT * RATE)
    drums = np.zeros((total, 2))
    synth = np.zeros_like(drums)

    def add(track, signal, when, gain=1, pan=0, echo=False):
        start = round(when * RATE)
        stereo = signal[:, None] * np.array([1 - .3 * pan, 1 + .3 * pan]) * gain
        indices = (np.arange(len(signal)) + start) % total
        np.add.at(track, indices, stereo)
        if echo:
            np.add.at(track, (indices + round(BEAT * .75 * RATE)) % total, stereo[:, ::-1] * .23)

    t = np.arange(round(.32 * RATE)) / RATE
    phase = 2 * np.pi * (49 * t + 105 * .018 * (1 - np.exp(-t / .018)))
    kick = np.tanh(np.sin(phase) * 1.8) * np.exp(-t * 15)
    kick += .13 * rng.uniform(-1, 1, len(t)) * np.exp(-t * 200)
    kick *= np.minimum(t / .001, 1)
    t = np.arange(round(.23 * RATE)) / RATE
    noise = rng.normal(0, .5, len(t))
    snare = .6 * (noise - np.roll(noise, 1)) * np.exp(-t * 24)
    snare += .28 * np.sin(2 * np.pi * 185 * t) * np.exp(-t * 28)
    snare *= np.minimum(t / .001, 1)

    roots = [30, 26, 33, 28]
    chords = [[54, 57, 61, 64], [50, 54, 57, 61], [45, 49, 52, 56], [52, 56, 59, 62]]
    for bar in range(16):
        start = bar * 4 * BEAT
        for beat in range(4):
            add(drums, kick, start + beat * BEAT, .72)
            if beat in (1, 3):
                add(drums, snare, start + beat * BEAT, .44)
        for step in range(16):
            if step % 2 == 0 and bar < 4 and step % 4 != 2:
                continue
            duration = .11 if step % 4 == 2 else .035
            t = np.arange(round(duration * RATE)) / RATE
            noise = rng.normal(0, .3, len(t))
            hat = (noise - np.roll(noise, 1)) * np.exp(-t / (duration * .23))
            add(drums, hat, start + step * STEP, .15 if step % 4 == 2 else .085,
                -.6 if step % 2 else .6)
        root = roots[bar % 4]
        for step in [0, 3, 4, 6, 8, 11, 12, 14]:
            t = np.arange(round(STEP * 1.45 * RATE)) / RATE
            frequency = note(root + (12 if step in (6, 14) else 0))
            bass = sum(np.sin(2 * np.pi * frequency * h * t) / h ** 1.5 for h in range(1, 8))
            envelope = np.minimum(t / .004, 1) * np.exp(-t * 12) * np.minimum((t[-1] - t) / .018, 1)
            add(synth, bass * envelope, start + step * STEP, .34)
        for step in range(16):
            if bar < 4 and step % 2:
                continue
            midi = chords[bar % 4][[0, 2, 1, 3, 2, 1, 3, 2][step % 8]] + 12
            if bar >= 8 and step % 4 == 3:
                midi += 12
            t = np.arange(round(STEP * 2.3 * RATE)) / RATE
            f = note(midi)
            arp = np.sin(2 * np.pi * f * t + .8 * np.sin(2 * np.pi * f * 2 * t) * np.exp(-t * 13))
            arp += .18 * np.sin(2 * np.pi * f * 1.003 * t)
            env = np.minimum(t / .006, 1) * np.exp(-t * 17) * np.minimum((t[-1] - t) / .025, 1)
            add(synth, arp * env, start + step * STEP, .095 if bar < 4 else .13,
                np.sin(step * 1.4) * .7, True)
        if bar % 4 == 3:
            for step in [14, 15, 15.5]:
                add(drums, snare, start + step * STEP, .15)

    time = np.arange(total) / RATE
    pump = .38 + .62 * (1 - np.exp(-(time % BEAT) * 15))
    music = drums + synth * pump[:, None]
    return music


def make_failure():
    t = np.arange(round(.72 * RATE)) / RATE
    phase = 2 * np.pi * (48 * t + (700 - 48) * .065 * (1 - np.exp(-t / .065)))
    drop = .44 * np.sin(phase + .9 * np.sin(phase * 1.98)) * np.exp(-t * 8)
    noise = rng.normal(0, .3, len(t))
    grit = (noise - np.roll(noise, 1)) * np.exp(-t * 32) * .4
    crack = np.zeros_like(t)
    for when, frequency in [(0, 2800), (.025, 1900), (.055, 3400), (.095, 1200)]:
        age = np.maximum(t - when, 0)
        crack += np.where(t >= when, .16 * np.sin(2 * np.pi * frequency * age) * np.exp(-age * 65), 0)
    signal = (drop + grit + crack) * np.minimum(t / .0015, 1) * np.minimum((t[-1] - t) / .04, 1)
    stereo = np.column_stack([signal, signal * .94])
    delay = round(.085 * RATE)
    stereo[delay:] += stereo[:-delay, ::-1] * .18
    return stereo


def make_victory():
    result = np.zeros((round(3.45 * RATE), 2))
    for when, midi, gain in [(0, 73, .22), (.09, 78, .24), (.18, 82, .25)]:
        start = round(when * RATE)
        t = np.arange(len(result) - start) / RATE
        frequency = note(midi)
        chime = np.sin(2 * np.pi * frequency * t) + .18 * np.sin(2 * np.pi * frequency * 2 * t)
        envelope = np.minimum(t / .004, 1) * np.exp(-t * 9)
        result[start:] += (chime * envelope * gain)[:, None] * np.array([1, .95])
    t = np.arange(len(result)) / RATE
    for midi in [54, 61, 70]:
        age = np.maximum(t - .18, 0)
        chord = np.sin(2 * np.pi * note(midi) * age) * np.exp(-age * 7)
        chord *= np.minimum(age / .008, 1) * .07
        result += chord[:, None] * np.array([.95, 1])
    with wave.open(str(ROOT / "cheer_source.wav"), "rb") as source:
        if (source.getnchannels(), source.getsampwidth(), source.getframerate()) != (2, 2, RATE):
            raise ValueError("cheer_source.wav must be stereo 44.1 kHz PCM16")
        crowd = np.frombuffer(source.readframes(source.getnframes()), dtype="<i2").reshape(-1, 2) / 32768.
    crowd = crowd - crowd.mean(axis=0)
    crowd *= min(2.5, .20 / max(float(np.sqrt(np.mean(crowd**2))), .001))
    age = np.arange(len(crowd)) / RATE
    crowd *= (np.minimum(age / .045, 1) * np.minimum((age[-1] - age) / .85, 1))[:, None]
    start = round(.20 * RATE)
    count = min(len(crowd), len(result) - start)
    result[start:start + count] += crowd[:count]
    result *= np.minimum((t[-1] - t) / .08, 1)[:, None]
    return result


if __name__ == "__main__":
    ROOT.mkdir(parents=True, exist_ok=True)
    write("cyber_pulse.wav", make_music())
    write("failure.wav", make_failure())
    write("victory.wav", make_victory())
