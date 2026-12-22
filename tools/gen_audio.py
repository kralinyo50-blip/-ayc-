#!/usr/bin/env python3
# Prosedürel ses ureteci: assets/audio icine sfx_0..17.wav + amb_0..6.wav
# Saf Python (numpy yok). 16-bit PCM mono WAV.
import math, random, struct, os, sys

SR_SFX = 44100
SR_AMB = 22050

random.seed(20261221)


def clamp(x, lo=-1.0, hi=1.0):
    return lo if x < lo else (hi if x > hi else x)


def write_wav(path, samples, rate):
    n = len(samples)
    data = bytearray(n * 2)
    for i, v in enumerate(samples):
        iv = int(clamp(v) * 32767)
        data[i * 2] = iv & 0xFF
        data[i * 2 + 1] = (iv >> 8) & 0xFF
    hdr = b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVE'
    hdr += b'fmt ' + struct.pack('<IHHIIHH', 16, 1, 1, rate, rate * 2, 2, 16)
    hdr += b'data' + struct.pack('<I', len(data))
    with open(path, 'wb') as f:
        f.write(hdr + bytes(data))


def sine(freq, t):
    return math.sin(2 * math.pi * freq * t)


def lowpass(samples, cutoff, rate):
    # tek kutuplu
    a = math.exp(-2 * math.pi * cutoff / rate)
    y = 0.0
    out = []
    for x in samples:
        y = (1 - a) * x + a * y
        out.append(y)
    return out


def highpass(samples, cutoff, rate):
    lp = lowpass(samples, cutoff, rate)
    return [samples[i] - lp[i] for i in range(len(samples))]


def env_exp(n, rate, tau):
    return [math.exp(-i / (rate * tau)) for i in range(n)]


def apply_env(sig, env):
    return [sig[i] * env[i] for i in range(len(sig))]


    pass


def mix_sigs(*sigs, gains=None):
    n = max(len(s) for s in sigs)
    if gains is None:
        gains = [1.0] * len(sigs)
    out = [0.0] * n
    for s, g in zip(sigs, gains):
        for i, v in enumerate(s):
            out[i] += v * g
    return out


def normalize(sig, peak=0.85):
    m = max(abs(v) for v in sig) if sig else 0
    if m < 1e-9:
        return sig
    k = peak / m
    return [v * k for v in sig]


# ---------------- SFX ----------------

def sfx_click(freq=1200.0):
    n = int(0.06 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        e = math.exp(-t * 60)
        v = sine(freq, t) * e
        if i < 40:
            v += random.uniform(-1, 1) * (1 - i / 40) * 0.4
        sig.append(v * 0.8)
    return normalize(sig)


def sfx_error():
    n = int(0.18 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        e = min(1.0, t * 60) * math.exp(-t * 8)
        sq = 1.0 if sine(220, t) > 0 else -1.0
        trem = 0.7 + 0.3 * sine(30, t)
        sig.append(sq * e * trem * 0.7)
    return normalize(sig)


def sfx_cash():
    n = int(0.45 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        # ilk ping
        v = sine(1650, t) * math.exp(-t * 7) * 0.8
        v += sine(2475, t) * math.exp(-t * 5) * 0.5
        # ikinci ping (gecikmeli)
        t2 = t - 0.12
        if t2 > 0:
            v += sine(2100, t2) * math.exp(-t2 * 6) * 0.7
            v += sine(3150, t2) * math.exp(-t2 * 8) * 0.4
        # metal gurultu
        if t < 0.05:
            v += random.uniform(-1, 1) * (1 - t / 0.05) * 0.5
        sig.append(v * 0.8)
    return normalize(sig)


def sfx_door():
    n = int(0.55 * SR_SFX)
    white = [random.uniform(-1, 1) for _ in range(n)]
    rumble = lowpass(white, 120, SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        # carpma
        v = 0.0
        if t < 0.12:
            v += sine(70, t) * math.exp(-t * 30) * 1.2
        # gicirdi
        creak = 0.0
        if 0.05 < t < 0.45:
            f = 150 + 80 * math.sin(t * 18)
            creak = (1.0 if sine(f, t) > 0 else -1.0) * 0.18
            creak *= math.sin((t - 0.05) / 0.4 * math.pi)
        sig.append(rumble[i] * 1.2 * math.exp(-t * 5) + creak)
    return normalize(sig)


def sfx_pour():
    n = int(0.75 * SR_SFX)
    white = [random.uniform(-1, 1) for _ in range(n)]
    body = lowpass(white, 2500, SR_SFX)
    hiss = highpass(white, 4000, SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        # kabarciklar
        bub = 0.0
        if random.random() < 0.004:
            bub = random.uniform(0.3, 0.9)
        f = 350 + 500 * random.random()
        bubble = sine(f, t) * bub * math.exp(-((i % 2000) / 300.0)) if bub > 0 else 0.0
        fade = min(1.0, t * 8) * min(1.0, (0.75 - t) * 6)
        v = (body[i] * 0.9 + hiss[i] * 0.5 + bubble) * fade * 0.9
        sig.append(v)
    return normalize(sig)


def sfx_boil():
    n = int(0.6 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        fade = min(1.0, t * 10) * min(1.0, (0.6 - t) * 5)
        vib = 30 * sine(6, t)
        v = sine(2750 + vib, t) * 0.5 + sine(4125 + vib, t) * 0.2
        v += random.uniform(-1, 1) * 0.05
        sig.append(v * fade)
    return normalize(sig)


def sfx_clink():
    n = int(0.3 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        v = sine(2150, t) * math.exp(-t * 18)
        v += sine(3230, t) * math.exp(-t * 24) * 0.6
        v += sine(4700, t) * math.exp(-t * 30) * 0.3
        if t < 0.004:
            v += random.uniform(-1, 1) * 0.8
        sig.append(v)
    return normalize(sig)


def sfx_wash():
    n = int(0.5 * SR_SFX)
    white = [random.uniform(-1, 1) for _ in range(n)]
    body = lowpass(white, 1800, SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        scrub = max(0.0, math.sin(2 * math.pi * 7 * t)) ** 2
        fade = min(1.0, t * 12) * min(1.0, (0.5 - t) * 6)
        sig.append(body[i] * scrub * fade * 1.4)
    return normalize(sig)


def sfx_sizzle():
    n = int(0.6 * SR_SFX)
    white = [random.uniform(-1, 1) for _ in range(n)]
    bright = highpass(white, 3500, SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        fade = min(1.0, t * 15) * min(1.0, (0.6 - t) * 5)
        v = bright[i] * 0.8
        if random.random() < 0.01:
            v += random.uniform(-0.6, 0.6)
        sig.append(v * fade)
    return normalize(sig)


def sfx_page():
    n = int(0.28 * SR_SFX)
    white = [random.uniform(-1, 1) for _ in range(n)]
    band = lowpass(highpass(white, 1500, SR_SFX), 7000, SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        flutter = 0.4 + 0.6 * abs(math.sin(2 * math.pi * 23 * t + math.sin(t * 40)))
        fade = math.exp(-t * 9) * min(1.0, t * 100)
        sig.append(band[i] * flutter * fade * 1.6)
    return normalize(sig)


def sfx_fanfare():
    notes = [523.25, 659.25, 783.99, 1046.5]
    step = 0.16
    n = int(0.85 * SR_SFX)
    sig = [0.0] * n
    for k, f in enumerate(notes):
        start = int(k * step * SR_SFX)
        ln = int(0.35 * SR_SFX)
        for i in range(ln):
            j = start + i
            if j >= n:
                break
            t = i / SR_SFX
            e = min(1.0, t * 40) * math.exp(-t * 6)
            sq = 1.0 if sine(f, t) > 0 else -1.0
            sq2 = 1.0 if sine(f * 1.005, t) > 0 else -1.0
            sig[j] += (sq * 0.5 + sq2 * 0.3 + sine(f * 2, t) * 0.2) * e * 0.5
    # son nota uzun
    start = int(len(notes) * step * SR_SFX)
    for i in range(int(0.4 * SR_SFX)):
        j = start + i
        if j >= n:
            break
        t = i / SR_SFX
        e = min(1.0, t * 30) * math.exp(-t * 5)
        sq = 1.0 if sine(1046.5, t) > 0 else -1.0
        sig[j] += sq * e * 0.45
    return normalize(sig)


def sfx_bell():
    n = int(0.75 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        v = sine(1573, t) * math.exp(-t * 4.5)
        v += sine(2360, t) * math.exp(-t * 6) * 0.5
        v += sine(3920, t) * math.exp(-t * 9) * 0.25
        if t < 0.006:
            v += random.uniform(-1, 1) * 0.7
        sig.append(v * 0.9)
    return normalize(sig)


def sfx_chair():
    n = int(0.35 * SR_SFX)
    white = [random.uniform(-1, 1) for _ in range(n)]
    body = lowpass(white, 500, SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        fade = min(1.0, t * 25) * math.exp(-t * 7)
        v = body[i] * 2.5 + sine(110, t) * 0.3 * math.exp(-t * 10)
        # kertme
        if random.random() < 0.008:
            v += random.uniform(-0.5, 0.5)
        sig.append(v * fade)
    return normalize(sig)


def sfx_cup():
    n = int(0.3 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        v = 0.0
        if t < 0.06:
            v += sine(160, t) * math.exp(-t * 60) * 0.9
            v += random.uniform(-1, 1) * math.exp(-t * 120) * 0.4
        v += sine(1850, t) * math.exp(-t * 14) * 0.5
        v += sine(2780, t) * math.exp(-t * 20) * 0.25
        sig.append(v)
    return normalize(sig)


def sfx_pop():
    n = int(0.1 * SR_SFX)
    sig = []
    for i in range(n):
        t = i / SR_SFX
        f = 900 * math.exp(-t * 18) + 250
        v = sine(f, t) * math.exp(-t * 35)
        if i < 30:
            v += random.uniform(-1, 1) * (1 - i / 30) * 0.3
        sig.append(v)
    return normalize(sig)


def sfx_levelup():
    notes = [523.25, 659.25, 783.99, 1046.5, 1318.5]
    n = int(0.95 * SR_SFX)
    sig = [0.0] * n
    for k, f in enumerate(notes):
        start = int(k * 0.11 * SR_SFX)
        for i in range(int(0.5 * SR_SFX)):
            j = start + i
            if j >= n:
                break
            t = i / SR_SFX
            e = min(1.0, t * 50) * math.exp(-t * 7)
            v = sine(f, t) * 0.6 + sine(f * 2, t) * 0.2 + sine(f * 3, t) * 0.08
            sig[j] += v * e * 0.55
    # parlama
    for _ in range(14):
        st = random.randint(0, n - 2000)
        f = random.choice([1568, 1760, 2093, 2637, 3136])
        for i in range(1500):
            t = i / SR_SFX
            sig[st + i] += sine(f, t) * math.exp(-t * 18) * 0.12
    return normalize(sig)


def sfx_tray():
    n = int(0.45 * SR_SFX)
    sig = []
    partials = [(1210, 1.0), (1735, 0.7), (2410, 0.5), (3350, 0.3), (4600, 0.2)]
    for i in range(n):
        t = i / SR_SFX
        v = 0.0
        for f, a in partials:
            v += sine(f, t) * a * math.exp(-t * (7 + f / 900.0))
        # cinlti
        rattle = max(0.0, math.sin(2 * math.pi * 28 * t)) ** 3
        if t < 0.3:
            v += random.uniform(-1, 1) * rattle * 0.35 * math.exp(-t * 6)
        sig.append(v * 0.8)
    return normalize(sig)


# ---------------- AMBIYANS ----------------

def brown_noise(n):
    out = []
    prev = 0.0
    for _ in range(n):
        w = random.uniform(-1, 1)
        prev = (prev + 0.02 * w) / 1.02
        out.append(prev * 3.5)
    return out


def make_loop(sig, rate, xf=1.0):
    # bas ile sonu birlestir (crossfade)
    xfn = int(xf * rate)
    if xfn <= 0 or len(sig) <= xfn * 2:
        return sig
    head = sig[:xfn]
    tail = sig[-xfn:]
    out = sig[: len(sig) - xfn]
    for i in range(xfn):
        t = i / xfn
        out[i] = out[i] * t + tail[i] * (1 - t)
    return out


def amb_room(dur):
    n = int(dur * SR_AMB)
    bn = brown_noise(n)
    bn = lowpass(bn, 300, SR_AMB)
    sig = []
    for i in range(n):
        t = i / SR_AMB
        hum = sine(50, t) * 0.03 + sine(100, t) * 0.015
        v = bn[i] * 0.5 + hum
        # hafif nefes
        v += brown_noise(1)[0] * 0.0
        sig.append(v)
    # ara ara cok hafif gece sesi
    return make_loop(normalize(sig, 0.5), SR_AMB)


def amb_street(dur):
    n = int(dur * SR_AMB)
    white = [random.uniform(-1, 1) for _ in range(n)]
    traffic = lowpass(white, 400, SR_AMB)
    hiss = lowpass(white, 2500, SR_AMB)
    sig = []
    # uzak kornalar
    honks = []
    tt = 1.5
    while tt < dur - 2:
        honks.append(tt)
        tt += random.uniform(2.5, 5.0)
    for i in range(n):
        t = i / SR_AMB
        v = traffic[i] * 1.6 + hiss[i] * 0.25
        v *= 0.75 + 0.25 * sine(0.13, t)
        for h in honks:
            dt = t - h
            if 0 <= dt < 0.35:
                e = math.sin(dt / 0.35 * math.pi)
                v += (sine(620, dt) * 0.5 + sine(780, dt) * 0.3) * e * 0.16
        # ayak sesi tiklari
        if random.random() < 0.0006:
            v += random.uniform(-1, 1) * 0.25
        sig.append(v)
    return make_loop(normalize(sig, 0.55), SR_AMB)


def amb_rain(dur):
    n = int(dur * SR_AMB)
    white = [random.uniform(-1, 1) for _ in range(n)]
    body = lowpass(white, 5500, SR_AMB)
    hiss = highpass(white, 6000, SR_AMB)
    sig = []
    for i in range(n):
        v = body[i] * 1.1 + hiss[i] * 0.45
        # damlalar
        if random.random() < 0.01:
            f = random.uniform(1800, 4200)
            for k in range(min(400, n - i)):
                v += sine(f, k / SR_AMB) * math.exp(-k / (SR_AMB * 0.01)) * 0.4
                if k > 60:
                    break
        sig.append(v)
    return make_loop(normalize(sig, 0.55), SR_AMB)


def amb_sea(dur):
    n = int(dur * SR_AMB)
    white = [random.uniform(-1, 1) for _ in range(n)]
    surf = lowpass(white, 1200, SR_AMB)
    foam = highpass(white, 3000, SR_AMB)
    sig = []
    for i in range(n):
        t = i / SR_AMB
        swell = 0.55 + 0.45 * math.sin(2 * math.pi * 0.09 * t)
        swell2 = 0.6 + 0.4 * math.sin(2 * math.pi * 0.045 * t + 1.3)
        v = surf[i] * 2.2 * swell + foam[i] * 0.5 * swell2
        sig.append(v)
    return make_loop(normalize(sig, 0.6), SR_AMB)


def amb_night(dur):
    n = int(dur * SR_AMB)
    bn = brown_noise(n)
    bn = lowpass(bn, 250, SR_AMB)
    sig = [b * 0.4 for b in bn]
    # cırcır böcekleri
    cricket_t = 0.4
    while cricket_t < dur - 1:
        f = random.choice([3800, 4200, 4600])
        chirp_len = random.uniform(0.18, 0.3)
        start = int(cricket_t * SR_AMB)
        pulses = int(chirp_len * 26)  # ~26 hiz/s
        for p in range(pulses):
            base = start + int(p * SR_AMB / 26)
            amp = 0.16 * random.uniform(0.7, 1.0)
            for k in range(int(SR_AMB / 26 * 0.5)):
                j = base + k
                if j >= n:
                    break
                t = k / SR_AMB
                e = math.sin(min(1.0, k / (SR_AMB / 26 * 0.5)) * math.pi)
                sig[j] += sine(f, t) * e * amp
        cricket_t += random.uniform(0.5, 1.6)
    # arada kus
    return make_loop(normalize(sig, 0.5), SR_AMB)


def amb_winter(dur):
    n = int(dur * SR_AMB)
    white = [random.uniform(-1, 1) for _ in range(n)]
    gust_base = lowpass(white, 350, SR_AMB)
    sig = []
    for i in range(n):
        t = i / SR_AMB
        # uluman
        f = 320 + 180 * math.sin(2 * math.pi * 0.05 * t) + 60 * math.sin(2 * math.pi * 0.11 * t)
        howl = sine(f, t) * 0.12 * (0.5 + 0.5 * math.sin(2 * math.pi * 0.07 * t))
        breath = 0.7 + 0.3 * math.sin(2 * math.pi * 0.04 * t + 0.7)
        v = gust_base[i] * 2.0 * breath + howl
        sig.append(v)
    return make_loop(normalize(sig, 0.55), SR_AMB)


def amb_kahvehane(dur):
    n = int(dur * SR_AMB)
    white = [random.uniform(-1, 1) for _ in range(n)]
    # konusma mirmiri: uc katmanli, farkli modulasyon
    band1 = lowpass(white, 500, SR_AMB)
    band2 = lowpass(white, 900, SR_AMB)
    band3 = lowpass(white, 350, SR_AMB)
    sig = []
    for i in range(n):
        t = i / SR_AMB
        m1 = 0.5 + 0.5 * math.sin(2 * math.pi * 1.7 * t + math.sin(t * 0.9))
        m2 = 0.5 + 0.5 * math.sin(2 * math.pi * 2.3 * t + 2)
        m3 = 0.4 + 0.6 * abs(math.sin(2 * math.pi * 0.8 * t))
        v = band1[i] * m1 * 1.1 + band2[i] * m2 * 0.7 + band3[i] * m3 * 0.9
        v *= 0.8
        sig.append(v)
    room = amb_room(dur)
    for i in range(n):
        if i < len(room):
            sig[i] += room[i] * 0.5
    # arada clink
    for _ in range(4):
        st = random.randint(int(0.5 * SR_AMB), n - int(0.3 * SR_AMB))
        f = random.choice([2150, 2600, 3100])
        for k in range(int(0.25 * SR_AMB)):
            t = k / SR_AMB
            sig[st + k] += sine(f, t) * math.exp(-t * 16) * 0.14
    return make_loop(normalize(sig, 0.5), SR_AMB)


def main():
    out_dir = os.path.join(os.path.dirname(__file__), '..', 'assets', 'audio')
    os.makedirs(out_dir, exist_ok=True)

    sfx = [
        ('sfx_0.wav', sfx_click(1200)),
        ('sfx_1.wav', sfx_click(900)),
        ('sfx_2.wav', sfx_error()),
        ('sfx_3.wav', sfx_cash()),
        ('sfx_4.wav', sfx_door()),
        ('sfx_5.wav', sfx_pour()),
        ('sfx_6.wav', sfx_boil()),
        ('sfx_7.wav', sfx_clink()),
        ('sfx_8.wav', sfx_wash()),
        ('sfx_9.wav', sfx_sizzle()),
        ('sfx_10.wav', sfx_page()),
        ('sfx_11.wav', sfx_fanfare()),
        ('sfx_12.wav', sfx_bell()),
        ('sfx_13.wav', sfx_chair()),
        ('sfx_14.wav', sfx_cup()),
        ('sfx_15.wav', sfx_pop()),
        ('sfx_16.wav', sfx_levelup()),
        ('sfx_17.wav', sfx_tray()),
    ]
    for name, sig in sfx:
        p = os.path.join(out_dir, name)
        write_wav(p, sig, SR_SFX)
        print('%s  %.2fs' % (name, len(sig) / SR_SFX))

    dur = 12.0
    ambs = [
        ('amb_0.wav', amb_room(dur)),
        ('amb_1.wav', amb_street(dur)),
        ('amb_2.wav', amb_rain(dur)),
        ('amb_3.wav', amb_sea(dur)),
        ('amb_4.wav', amb_night(dur)),
        ('amb_5.wav', amb_winter(dur)),
        ('amb_6.wav', amb_kahvehane(dur)),
    ]
    for name, sig in ambs:
        p = os.path.join(out_dir, name)
        write_wav(p, sig, SR_AMB)
        print('%s  %.2fs' % (name, len(sig) / SR_AMB))
    print('OK ->', out_dir)


if __name__ == '__main__':
    main()
