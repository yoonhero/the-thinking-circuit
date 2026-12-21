"""Snap Fit 2. Score clock, instrument voices and sound printing for The Thinking Circuit.
No sample library. MIDI 60 = C4. All units in a score are counted from zero.
"""

import re
import subprocess
from functools import lru_cache

import numpy as np
from scipy import signal

SR = 48000
TAU = 2 * np.pi
ALBUM = "The Thinking Circuit — Snap Fit 2"
# Native resource ID, menu title, frames, measures, meter numerator and denominator.
SLOTS = [
    ("01-Crossed-Wires.flac", "Snap Fit", 3072000, 32, 4, 4),
    ("02-One-More.flac", "Plus One", 1440000, 24, 6, 8),
    ("03-Now-You-Dont.flac", "Cut Here", 1843200, 16, 4, 4),
    ("04-Mind-the-Step.flac", "On or Off", 1440000, 16, 4, 4),
    ("05-Two-Floors-Down.flac", "Shift Key", 1920000, 20, 3, 4),
    ("06-Time-and-a-Half.flac", "Stretch Test", 1536000, 16, 4, 4),
    ("07-Swap-Meet.flac", "Crossbar", 1474560, 16, 4, 4),
    ("08-Just-One.flac", "Either Side", 1536000, 16, 4, 4),
]
QUESTION = (67, 64, 72, 69)
ANSWER = tuple(k for j in (0, 2) for k in sorted(QUESTION[j : j + 2]))
DRUMS = {
    "foot": 36,
    "paper": 38,
    "shut": 42,
    "fizz": 46,
    "case": 37,
    "rim": 39,
    "zip": 70,
}
BASSES = ("bass", "thumb", "round")


def filt(x, hz, kind="lowpass", order=2):
    return signal.sosfilt(
        signal.butter(order, hz, btype=kind, output="sos", fs=SR), x, axis=0
    )


def gate(y, edge):
    n = min(len(y) // 2, max(1, round(edge * SR)))
    y[-n:] *= np.cos(np.linspace(0, np.pi / 2, n)) ** 2
    return y


def osc(t):
    return np.sin(TAU * t)


@lru_cache(maxsize=210)
def voice(name, n, frames):
    """One short keyed sample. Dry enough for a second gesture to be distinct."""
    t = np.arange(frames) / SR
    hz = 440 * 2 ** ((n - 69) / 12)
    octave = hz / 440
    u = hz * t
    rng = np.random.default_rng(617 + 57 * n + sum(ord(c) for c in name))
    air = rng.standard_normal(len(t))

    def noise(lo, hi):
        s = filt(air, (lo, hi), "bandpass")
        return s / max(0.001, s.std())

    def swell(a):
        return -np.expm1(-t / a)

    def fall(a):
        return np.exp(-t / a)

    release = 0.036
    if name in BASSES:
        # Round attack followed by the well-damped second harmonic of a stopped string.
        p = u + 0.025 * swell(0.017)
        bright = {"bass": 0.91, "thumb": 1.09, "round": 0.79}[name]
        y = osc(p) + bright * (
            0.52 * osc(2 * p + 0.045) * fall(0.38)
            + 0.22 * osc(3 * p + 0.10) * fall(0.191)
            + 0.135 * osc(4.003 * p) * fall(0.052)
            + 0.09 * osc(6 * p) * fall(0.03)
        )
        y += 0.035 * bright * noise(340, 1150) * fall(0.017)
        y *= swell(0.005) * (0.41 * fall(0.185) + 0.59 * fall(0.82))
        y = filt(y, 1350, order=2)
        release = 0.084
    elif name == "snap":
        # Plucked key. A wood knock, then a vowel that lasts long enough to sing.
        p = u + 0.047 * swell(0.014) - 0.015 * swell(0.07)
        body = 0.74 * osc(p + 0.066 * osc(p) * fall(0.084)) + 0.216 * osc(
            0.9986 * p + 0.033
        )
        y = (
            body
            + 0.387 * osc(2.001 * p + 0.053) * fall(0.192)
            + 0.322 * osc(3.006 * p - 0.061) * fall(0.154)
        )
        y += 0.118 * osc(4.028 * p + 0.075) * fall(0.053) + 0.126 * osc(
            6.83 * p + 0.032
        ) * fall(0.015)
        y += 0.052 * noise(1340, 4250) * fall(0.013) + 0.035 * noise(570, 1210) * fall(
            0.016
        )
        y += 0.14 * osc(5.015 * p + 0.034) * fall(0.063) + 0.109 * osc(
            3 * p - 0.04
        ) * fall(0.24)
        y *= swell(0.0025) * (0.321 * fall(0.127) + 0.679 * fall(0.611))
        y += 0.104 * osc(3.994 * p + 0.06) * fall(0.073) * swell(0.002)
        y = filt(y, 5070, order=2) * min(1.11, octave**-0.31)
        release = 0.064
    elif name in ("pin", "reed"):
        # Odd harmonics of a little console pulse, rounded edges. No bit reduction.
        vibrato = 0.0025 * (1 - fall(0.132)) * np.sin(2 * np.pi * t * 5)
        p = u + 0.031 * swell(0.020) + vibrato * octave * 2.5
        if name == "reed":
            p = u - 0.065 * swell(0.03) + vibrato * octave * 13.2
            y = (
                0.715 * osc(p)
                + 0.146 * osc(1.003 * p + 0.016)
                + 0.252 * osc(2 * p + 0.038)
                + 0.298 * osc(3.001 * p + 0.044)
                + 0.116 * osc(5 * p + 0.24)
            )
            y += 0.033 * noise(1250, 2950)
            env = swell(0.015) * (0.23 * fall(0.167) + 0.77 * fall(0.95))
            cut = 3000
        else:
            y = (
                0.855 * osc(p + 0.129 * osc(p) * fall(0.043))
                + 0.24 * osc(2.003 * p - 0.039) * fall(0.18)
                + 0.17 * osc(3 * p + 0.08) * fall(0.257)
                + 0.162 * osc(3 * p) * fall(0.055)
            )
            y += 0.082 * osc(4 * p + 0.041) * fall(0.123)
            env = swell(0.0029) * (0.28 * fall(0.082) + 0.72 * fall(0.408))
            cut = 5000
        y = filt(y * env, cut, order=2) * min(1.18, octave**-0.27)
        release = 0.055 if name == "reed" else 0.052
    elif name in ("key", "mute", "wire"):
        p = u + 0.018 * swell(0.008)
        if name == "key":
            y = 0.7 * osc(p + 0.091 * osc(2.001 * p) * fall(0.21)) + 0.27 * osc(
                p * 1.0015 + 0.036
            )
            y += (
                0.245 * osc(2 * p) * fall(0.28)
                + 0.18 * osc(3 * p + 0.06) * fall(0.12)
                + 0.12 * osc(6.98 * p) * fall(0.031)
            )
            env = swell(0.0067) * (0.31 * fall(0.14) + 0.69 * fall(0.84))
            cut = 3300
        elif name == "wire":
            y = (
                osc(p + 0.116 * osc(1.002 * p) * fall(0.025))
                + 0.22 * osc(2 * p + 0.10) * fall(0.27)
                + 0.28 * osc(3 * p) * fall(0.147)
            )
            y += 0.22 * osc(5.009 * p + 0.06) * fall(0.068) + 0.081 * noise(
                780, 3940
            ) * fall(0.012)
            env = swell(0.0023) * (0.42 * fall(0.062) + 0.58 * fall(0.29))
            cut = 4900
        else:
            y = (
                osc(p + 0.12 * osc(p + 0.04) * fall(0.037))
                + 0.51 * osc(2 * p) * fall(0.092)
                + 0.35 * osc(3 * p + 0.037) * fall(0.115)
                + 0.16 * osc(5 * p) * fall(0.045)
            )
            y += 0.155 * osc(6 * p + 0.22) * fall(0.042) + 0.068 * noise(
                1330, 4990
            ) * fall(0.025)
            env = swell(0.0029) * (0.48 * fall(0.048) + 0.52 * fall(0.138))
            cut = 3890
        y = filt(y * env, cut, order=3) * min(1.12, octave**-0.23)
        release = 0.106 if name == "key" else 0.057
    elif name in ("elastic", "clip", "switch", "whizz", "slip"):
        if name == "switch":
            p = u + 0.026 * swell(0.012) - 0.017 * swell(0.038)
            y = (
                0.718 * osc(p)
                + 0.146 * osc(2 * p - 0.121)
                + 0.235 * osc(3 * p - 0.072)
                + 0.084 * osc(5 * p - 0.105)
                + 0.043 * osc(7 * p)
            )
            y += 0.181 * osc(2 * p + 0.055) * fall(0.044) + 0.072 * osc(
                4 * p + 0.13
            ) * fall(0.072)
            y *= swell(0.0048) * (0.32 * fall(0.136) + 0.68 * fall(0.913))
            y = filt(y, 2780, order=3)
            release = 0.028
        elif name == "elastic":
            p = u + 0.069 * swell(0.013) - 0.019 * swell(0.085)
            y = (
                osc(p + 0.037 * osc(p) * fall(0.068))
                + 0.34 * osc(2.001 * p + 0.03) * fall(0.083)
                + 0.32 * osc(3.016 * p - 0.045) * fall(0.052)
            )
            y += 0.071 * noise(800, 4000) * fall(0.009)
            y *= swell(0.0036) * (0.575 * fall(0.103) + 0.425 * fall(0.452))
            release = 0.035
        elif name == "clip":
            p = u + 0.058 * swell(0.007)
            y = (
                osc(p + 0.092 * osc(2 * p + 0.014) * fall(0.065))
                + 0.2 * osc(2 * p + 0.103)
                + 0.185 * osc(3.004 * p) * fall(0.132)
            )
            y += 0.095 * osc(5.003 * p) * fall(0.093) + 0.07 * noise(2080, 3290) * fall(
                0.023
            )
            y *= swell(0.0021) * (0.36 * fall(0.084) + 0.64 * fall(0.287))
            y = filt(y, 3310)
        elif name == "whizz":
            p = u - 0.149 * swell(0.029) + 0.055 * osc(4.9 * t) * swell(0.19) * octave
            y = (
                0.65 * osc(p)
                + 0.244 * osc(1.003 * p + 0.05)
                + 0.21 * osc(2 * p + 0.07)
                + 0.066 * osc(3 * p - 0.16) * fall(0.215)
            )
            y += 0.033 * noise(1300, 3790) * (0.59 + fall(0.049))
            y *= swell(0.012) * (0.35 * fall(0.15) + 0.65 * fall(0.903))
            release = 0.055
        elif name == "slip":
            p = u + 0.032 * swell(0.018) + 0.011 * osc(5.2 * t)
            y = (
                osc(p + 0.044 * osc(3 * p) * fall(0.23))
                + 0.35 * osc(2 * p + 0.02) * fall(0.193)
                + 0.098 * osc(3 * p - 0.037)
            )
            y += 0.036 * noise(520, 2350) * fall(0.081)
            y *= swell(0.0041) * (0.45 * fall(0.138) + 0.55 * fall(0.29))
            release = 0.034
        y *= min(1.16, octave**-0.22)
    elif name == "airpipe":
        # Blown across a short tube. Start with a quieter breath, then lock the pitch.
        p = u - 0.048 * swell(0.026) + 0.028 * osc(t * 5.47) * swell(0.16)
        wind = noise(1220, 5700) * (0.032 + 0.069 * fall(0.077))
        hiss = 0.112 * noise(0.89 * hz, 1.12 * hz) * fall(0.073) + 0.083 * noise(
            2.85 * hz, 3.21 * hz
        ) * fall(0.11)
        y = 0.767 * osc(p + 0.031 * osc(p) * fall(0.097)) + 0.178 * osc(
            2 * p + 0.027
        ) * fall(0.22)
        y += 0.145 * osc(3.004 * p - 0.078) + 0.091 * osc(4.001 * p - 0.082) * fall(
            0.052
        )
        y = (
            y * swell(0.019)
            + (0.23 * osc(2.003 * p + 0.09) + 0.038 * osc(5 * p)) * swell(0.043)
            + wind
            + hiss
        )
        y *= (
            swell(0.004)
            * (0.157 * fall(0.125) + 0.843 * fall(0.784))
            * min(1.09, octave**-0.31)
        )
        y = filt(y, 4700)
        release = 0.058
    elif name == "carriage":
        # Pitched sprag and the metal tongue it releases. The very short band of
        # inharmonic noise gives two inputs a different attack from their output.
        p = u + 0.027 * swell(0.007)
        z = 0.90 * osc(p + 0.077 * osc(3.001 * p) * fall(0.033)) + 0.41 * osc(
            2.014 * p + 0.03
        ) * fall(0.127)
        z += 0.28 * osc(3.147 * p - 0.021) * fall(0.028) + 0.21 * osc(
            6.57 * p + 0.14
        ) * fall(0.043)
        z += 0.115 * osc(8.243 * p + 0.118) * fall(0.025) + 0.146 * noise(
            1660, 6200
        ) * fall(0.015)
        y = (
            filt(z, 5730, order=3)
            * swell(0.0016)
            * (0.62 * fall(0.043) + 0.38 * fall(0.31))
        )
        y *= min(1.11, octave**-0.29)
        release = 0.028
    elif name == "tension":
        # For the middle of Stretch Test the same vibrating strip is held at the tip.
        p = u - 0.071 * octave * swell(0.016) + 0.097 * octave * swell(0.089)
        q = p + (0.055 * osc(2 * p + 0.072) + 0.035 * osc(p + 0.042)) * fall(0.105)
        z = (
            0.932 * osc(q - 0.025)
            + 0.328 * osc(2.004 * p + 0.101) * fall(0.27)
            + 0.162 * osc(3.001 * p - 0.02)
        )
        z += 0.078 * osc(5.01 * p + 0.162) * fall(0.11) + 0.079 * osc(
            7.005 * p + 0.195
        ) * fall(0.066)
        z += 0.065 * noise(376, 2112) * fall(0.018)
        y = filt(z, 2810) + filt(z, (564, 1364), "bandpass") * 0.266
        y *= (
            swell(0.008)
            * (0.224 * fall(0.11) + 0.776 * fall(0.548))
            * min(1.02, octave**-0.24)
        )
        release = 0.064
    elif name == "glide":
        # Soft little portamento, like a synth with a ribbon controller.
        p = (
            u
            - 0.182 * octave * swell(0.037)
            + 0.044 * octave * osc(4.89 * t) * swell(0.199)
        )
        y = 0.747 * osc(
            p
            + 0.089 * osc(2 * p - 0.013) * fall(0.186)
            + 0.064 * osc(p - 0.115) * fall(0.19)
        ) + 0.18 * osc(2 * p + 0.13) * fall(0.41)
        y += (
            0.221 * osc(0.9981 * p + 0.082)
            + 0.209 * osc(3 * p + 0.02) * fall(0.341)
            + 0.094 * osc(5.011 * p) * fall(0.118)
            + 0.157 * osc(2.002 * p - 0.04) * fall(0.5)
        )
        y += 0.014 * noise(1450, 2900) * fall(0.16)
        y *= swell(0.011) * (0.244 * fall(0.204) + 0.756 * fall(0.954))
        y *= min(1.17, octave**-0.31)
        release = 0.097
    elif name == "spring":
        # A bowed plastic ruler with a tiny wah, pitched motion only at the attack.
        p = u - 0.097 * octave * swell(0.016) + 0.077 * octave * swell(0.097)
        q = p + (0.017 + 0.11 * swell(0.031) * fall(0.176)) * osc(p + 0.073)
        z = (
            0.84 * osc(q)
            + 0.355 * osc(2.004 * q + 0.025)
            + 0.24 * osc(3.003 * q - 0.058)
        )
        z += 0.116 * osc(5.007 * q + 0.05) * fall(0.14) + 0.043 * noise(
            490, 2550
        ) * fall(0.085)
        y = filt(z, 2740) + 0.375 * filt(z, (430, 1340), "bandpass")
        y *= (
            swell(0.009)
            * (0.33 * fall(0.146) + 0.67 * fall(0.506))
            * min(1.02, octave**-0.23)
        )
        release = 0.048
    elif name in ("pulse", "shard"):
        # Same register and related overtones. A voiced square answers the short keys.
        if name == "pulse":
            p = (
                u
                - 0.105 * octave * swell(0.021)
                + 0.054 * octave * osc(4.7 * t) * swell(0.19)
            )
            q = p + 0.059 * osc(2 * p - 0.06) * fall(0.092)
            z = (
                0.882 * osc(q)
                + 0.425 * osc(2.001 * p - 0.132)
                + 0.318 * osc(3 * p - 0.034)
            )
            z += (
                0.098 * osc(5 * p - 0.013)
                + 0.139 * osc(4 * p - 0.19) * fall(0.127)
                + 0.039 * osc(7 * p - 0.056)
            )
            y = (
                filt(z, 2900, order=3)
                * (0.26 * fall(0.114) + 0.74 * fall(0.753))
                * swell(0.009)
            )
            release = 0.052
        else:
            p = u + 0.053 * swell(0.014) - 0.034 * swell(0.082)
            z = 0.854 * osc(p + 0.064 * osc(p) * fall(0.069)) + 0.359 * osc(
                2.006 * p + 0.07
            ) * fall(0.249)
            z += 0.178 * osc(3.009 * p + 0.012) * fall(0.149) + 0.132 * osc(
                4.99 * p - 0.068
            ) * fall(0.087)
            z += 0.069 * osc(6.94 * p) * fall(0.038) + 0.063 * noise(2310, 5340) * fall(
                0.016
            )
            y = (
                filt(z, 4620)
                * (0.35 * fall(0.094) + 0.65 * fall(0.434))
                * swell(0.0041)
            )
            release = 0.041
        y *= min(1.16, octave**-0.273)
    elif name == "chop":
        # A palm-damped pickup sound. Quick upper partials fade into the stopped string.
        p = u + 0.054 * swell(0.009) - 0.018 * swell(0.092)
        z = 0.875 * osc(p + 0.096 * osc(2 * p + 0.07) * fall(0.076)) + 0.56 * osc(
            2.003 * p - 0.06
        ) * fall(0.162)
        z += 0.175 * osc(3.007 * p + 0.095) + 0.255 * osc(4.009 * p + 0.17) * fall(
            0.131
        )
        z += 0.233 * osc(5.01 * p + 0.087) * fall(0.085) + 0.159 * osc(
            7.021 * p
        ) * fall(0.041)
        z += 0.183 * noise(900, 4600) * fall(0.013) + 0.058 * noise(280, 1750) * fall(
            0.025
        )
        y = (
            np.tanh(z * 1.07)
            * (0.497 * fall(0.062) + 0.508 * fall(0.463))
            * swell(0.0028)
        )
        y = filt(y, 3260) + 0.225 * filt(y, (1200, 2350), "bandpass")
        release = 0.035
    elif name == "foot":
        p = 69 * t + 2.1 * swell(0.019)
        y = (
            0.75 * osc(p)
            + 0.19 * osc(2 * p) * fall(0.043)
            + 0.04 * noise(1450, 3600) * fall(0.007)
        )
        y *= swell(0.0023) * fall(0.054)
        release = 0.018
    elif name in ("shut", "fizz", "zip"):
        # Paper and brushed teeth rather than a bright metronome.
        if name == "zip":
            y = (
                (0.61 * noise(3750, 8500) + 0.21 * noise(1280, 4600))
                * (0.75 - 0.18 * osc(t * 44))
                * swell(0.025)
                * fall(0.12)
            )
        else:
            y = (
                (0.73 * noise(5300, 10800) + 0.19 * noise(2500, 10500))
                * swell(0.0018)
                * fall(0.023 if name == "shut" else 0.079)
            )
        release = 0.019
    elif name == "paper":
        y = (
            (0.69 * noise(950, 4950) + 0.28 * noise(5650, 9400))
            * (0.65 + 0.35 * osc(62 * t))
            * fall(0.042)
        )
        y += 0.56 * osc(208 * t + 0.34 * swell(0.008)) * fall(0.048)
        y *= swell(0.002)
    elif name == "rim":
        y = 0.49 * osc(532 * t + 0.2 * swell(0.002)) * fall(0.014) + 0.23 * osc(
            1631 * t
        ) * fall(0.018)
        y += (0.28 * noise(2200, 5500) + 0.2 * noise(530, 1030)) * fall(0.033)
        y *= swell(0.0009)
    elif name == "case":
        y = 0.44 * osc(326 * t + 0.36 * swell(0.0036)) * fall(0.024) + 0.29 * osc(
            490 * t
        ) * fall(0.021)
        y += 0.24 * noise(770, 2150) * fall(0.041) + 0.22 * noise(2300, 5500) * fall(
            0.021
        )
        y *= swell(0.0017)
    else:
        raise ValueError(name)
    return gate(y, release)


class Score:
    def __init__(self, index):
        self.index = index
        self.filename, self.title, self.frames, self.bars, self.meter, self.denom = SLOTS[
            index - 1
        ]
        self.unit = self.frames / (self.bars * self.meter)
        self.events = []
        self.bpm = round(60 * SR / self.unit * 4 / self.denom, 6)

    def note(self, bar, beat, n, duration, level, voice="snap", part="lead", pan=0):
        if n is None:
            return
        t = round((bar * self.meter + beat) * self.unit)
        assert 0 <= t < self.frames and duration > 0 and 0 < level <= 1.5, (
            bar,
            beat,
            n,
        )
        count = min(round(duration * self.unit), self.frames - t)
        assert count > 64 and (part != "lead" or pan == 0)
        self.events.append((t, voice, n, count, round(level, 6), part, pan))

    def line(self, bar, events, voice="snap", volume=1, shift=0, part="lead", pan=0):
        for beat, n, d, *vel in events:
            self.note(
                bar,
                beat,
                n + shift,
                d,
                (vel[0] if vel else 0.83) * volume,
                voice,
                part,
                pan,
            )

    def bass(self, bar, notes, voice="bass", weight=1):
        for t, n, d, *vel in notes:
            self.note(bar, t, n, d, (vel[0] if vel else 0.48) * weight, voice, "bass")

    def chord(
        self, bar, t, notes, d=0.54, v=0.16, voice="key", pan=0, spread=0, part="chord"
    ):
        for j, k in enumerate(notes):
            self.note(
                bar,
                t + spread * j,
                k,
                d,
                v * (1 - 0.065 * j),
                voice,
                part,
                pan + 0.22 * (2 * j / (len(notes) - 1) - 1 if len(notes) > 1 else 0),
            )

    def tick(self, bar, name, pattern, vol=1, pan=0):
        for z in pattern:
            t, v = z
            secs = 0.31 if name in ("fizz", "foot", "zip") else 0.17
            self.note(
                bar, t, DRUMS[name], secs * SR / self.unit, v * vol, name, "drums", pan
            )


def echo(x, side, amount):
    """Very short, dark tap reflections. Leave open time behind the release."""
    z = filt(x, 225, "highpass")
    z = filt(z, 4560)
    y = np.zeros_like(x)
    for i, (d, g) in enumerate(
        [
            (11, 0.49),
            (23, -0.31),
            (33, 0.38),
            (47, 0.29),
            (66, -0.25),
            (85, 0.18),
            (112, 0.15),
            (143, -0.087),
            (196, 0.061),
        ]
    ):
        delay = round(SR * (d + side * (1.5 + 0.57 * i)) / 1000)
        y[delay:] += g * amount * z[:-delay]
    return x + y


def render(s, seconds=None, solo=None):
    frames = s.frames if seconds is None else min(s.frames, round(seconds * SR))
    x = np.zeros((frames, 3))
    for t, what, n, count, level, part, pan in sorted(s.events):
        if t >= frames or (solo and part not in solo):
            continue
        end = min(t + count, frames)
        sound = voice(what, n, count)[: end - t] * level
        if part == "lead":
            x[t:end, 2] += sound
        elif s.index == 7 and part == "answer" and what in ("pin", "carriage"):
            # Centre the body on the same stem as the tune. Send only its L-R
            # difference to the sides so the native music duck releases the middle.
            x[t:end, 2] += sound
            x[t:end, 0] -= pan * sound
            x[t:end, 1] += pan * sound
        else:
            x[t:end, 0] += sound * (1 - pan)
            x[t:end, 1] += sound * (1 + pan)
    x = filt(x, 36, "highpass")
    room = (0.189, 0.198, 0.119, 0.112, 0.222, 0.159, 0.15, 0.139)[s.index - 1]
    # High-passed early reflections live on the source stem, including the melody.
    for k, side in enumerate((1, -1, 0)):
        x[:, k] = echo(x[:, k], side, room * (1 if k != 2 else 0.92))
    # Opening and closing samples are quiet, even for two different adjacent loops.
    x[:432] *= np.sin(np.linspace(0, np.pi / 2, 432))[:, None] ** 2
    length = round(SR * (0.046 if frames == s.frames else 0.14))
    x[-length:] *= np.cos(np.linspace(0, np.pi / 2, length))[:, None] ** 2
    x[0] = x[-1] = 0
    return x


def measure(stereo):
    r = subprocess.run(
        [
            "ffmpeg",
            "-nostdin",
            "-hide_banner",
            "-f",
            "f32le",
            "-ar",
            str(SR),
            "-ac",
            "2",
            "-i",
            "-",
            "-af",
            "ebur128=peak=true",
            "-f",
            "null",
            "-",
        ],
        input=stereo.astype("<f4").tobytes(),
        capture_output=True,
        check=True,
    )
    stats = r.stderr.decode().split("Summary:")[-1]
    return [
        float(re.search(label + r":\s+([-0-9.]+)", stats)[1]) for label in ("I", "Peak")
    ]


def save(path, pcm, title, i):
    fmt = "3.0" if pcm.shape[1] == 3 else "stereo"
    subprocess.run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-nostdin",
            "-y",
            "-f",
            "s16le",
            "-ar",
            str(SR),
            "-channel_layout",
            fmt,
            "-i",
            "pipe:0",
            "-c:a",
            "flac",
            "-metadata",
            "title=" + title,
            "-metadata",
            "album=" + ALBUM,
            "-metadata",
            f"track={i}/8",
            path,
        ],
        input=pcm.tobytes(),
        check=True,
    )
    decoded = subprocess.check_output(
        ["ffmpeg", "-v", "error", "-nostdin", "-i", path, "-f", "s16le", "-"]
    )
    assert decoded == pcm.tobytes(), path
