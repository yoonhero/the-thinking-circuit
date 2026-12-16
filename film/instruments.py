"""Original electromechanical instruments built at the workbench sample rate."""

from functools import lru_cache

import numpy as np
from scipy import signal

RATE = 48000
BEAT = RATE // 2
TAU = np.pi * 2


def hz(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def clock(length):
    return np.arange(int(RATE * length)) / RATE


def filt(x, cutoff, mode="lowpass", order=2):
    return signal.sosfilt(signal.butter(order, cutoff, btype=mode, fs=RATE, output="sos"), x, axis=0)


def env(t, attack, decay, gate=None):
    tail = np.minimum(1, (t[-1] - t) / 0.012)
    if gate is not None:
        tail *= np.exp(-np.maximum(0, t - gate) / 0.045)
    return -np.expm1(-t / attack) * np.exp(-t / decay) * tail


def noise(t, seed):
    return np.random.default_rng(seed).standard_normal(len(t))


def phase(t, f, bend=0, tc=0.015):
    return TAU * (f * t - bend * tc * np.expm1(-t / tc))


@lru_cache(None)
def thud():
    """Short felt beater and the bottom of a drum, with space for pitched bass."""
    t = clock(0.404)
    f = phase(t, 59, 81, 0.026)
    skin = np.tanh(
        1.54 * np.sin(f + 0.76 * -np.expm1(-t / 0.0015)) + 0.22 * np.sin(f * 1.92) * np.exp(-t / 0.049)
    )
    body = skin * env(t, 0.00116, 0.126)
    felt = filt(noise(t, 19), [670, 5100], "bandpass") * 0.52 * env(t, 0.00019, 0.0041)
    return body + felt + 0.17 * np.sin(phase(t, 127, 315, 0.005)) * env(t, 0.0004, 0.022)


@lru_cache(None)
def rim(kind):
    """The wood hits first. The wire clicks just behind it."""
    t = clock(0.194)
    f = phase(t, 194 + kind * 6, 77, 0.008)
    head = 0.49 * np.sin(f) + 0.21 * np.sin(1.96 * f) + 0.13 * np.sin(3.83 * f) + 0.14 * np.sin(5.4 * f)
    brush = filt(noise(t, 88 + kind), [1250, 9200], "bandpass")
    taps = sum(
        a * np.where(t > at, np.exp(-np.maximum(t - at, 0) / dur), 0)
        for a, at, dur in [
            (1.09, 0, 0.003),
            (0.51, 0.005, 0.009),
            (0.285, 0.012 + 0.0007 * kind, 0.033 + 0.006 * kind),
        ]
    )
    return np.tanh(head * env(t, 0.00018, 0.045) + brush * taps * 0.93)


@lru_cache(None)
def paper(j, opened=False):
    t = clock(0.246 if opened else 0.121)
    grain = filt(noise(t, 102 + j), [4350 + j * 211, 11100 + j * 248], "bandpass")
    beads = sum(0.069 * np.sin(phase(t, f, 41, 0.003)) for f in (3350, 4820, 7348, 8682))
    return (0.569 * grain + beads) * env(t, 0.00024, 0.065 if opened else 0.016 + 0.003 * (j % 3))


@lru_cache(None)
def bass(n, d):
    t = clock(d * 0.5 + 0.29)
    p = phase(t, hz(n), 3.46, 0.02)
    # Five damped partials and a fret. Short notes are palm-muted.
    damp = 1.45 if d < 0.26 else 1
    tone = sum(
        a * np.sin(p * j - 0.08 * j) * np.exp(-t * k * damp)
        for j, a, k in [
            (1, 1, 1.13),
            (2.002, 0.463, 3.27),
            (3.007, 0.298, 4.81),
            (4.012, 0.167, 7.2),
            (5.021, 0.093, 9.3),
        ]
    )
    fret = filt(noise(t, 250 + n), [410, 2450], "bandpass") * env(t, 0.00012, 0.006)
    return 0.97 * np.tanh(1.33 * tone) * env(t, 0.0023, 1.41, d * 0.5) + 0.187 * fret


@lru_cache(None)
def tine(n, d):
    """Small electric piano. The tine and tone bar drift apart at the release."""
    t = clock(d * 0.5 + 0.394)
    f = hz(n)
    p = phase(t, f, 0.004 * f, 0.023) + 0.014 * np.sin(TAU * 5.2 * t)
    bark = 0.41 * np.exp(-t / 0.089) * np.sin(p * 2.003) + 0.093 * np.exp(-t / 0.2) * np.sin(p * 3.01)
    tone = np.sin(p + bark) + 0.158 * np.sin(p * 1.001 + 0.4) + 0.22 * np.sin(p * 2.005) * np.exp(-t / 0.29)
    tone += 0.157 * np.sin(p * 4.96) * np.exp(-t / 0.049) + 0.087 * np.sin(p * 7.12) * np.exp(-t / 0.022)
    trem = 0.958 + 0.042 * np.cos(t * TAU * 4.42 + n * 0.9)
    brush = 0.144 * filt(noise(t, 405 + n), [840, 4950], "bandpass") * env(t, 0.00016, 0.009)
    return 0.754 * np.tanh(0.997 * tone) * trem * env(t, 0.0036, 0.72, d * 0.5) + brush


@lru_cache(None)
def wood(n, d):
    """Hollow mallet with a soft tap of felt on the lowest mode."""
    t = clock(d * 0.5 + 0.39)
    p = phase(t, hz(n), 0.012 * hz(n), 0.019)
    body = np.sin(p) + 0.174 * np.sin(2.004 * p) * np.exp(-t / 0.144)
    ring = 0.24 * np.sin(3.95 * p) * np.exp(-t / 0.075) + 0.102 * np.sin(6.73 * p) * np.exp(-t / 0.024)
    attack = 0.223 * filt(noise(t, 739 + n), [880, 5440], "bandpass") * env(t, 0.0002, 0.009)
    return (
        0.852 * np.tanh(0.97 * body + 0.579 * ring) * env(t, 0.00129, 0.385 if d > 0.21 else 0.121, d * 0.5)
        + attack
    )


@lru_cache(None)
def string(n, d, rectify=False):
    """A picked string. The ReLU line opens only on its positive half cycles."""
    t = clock(d * 0.5 + 0.33)
    p = phase(t, hz(n), hz(n) * 0.018, 0.012) + 0.039 * np.sin(TAU * 5.24 * t) * np.minimum(t * 6, 1)
    tone = sum(
        a * np.sin(p * j + 0.05 * j) * np.exp(-t * k)
        for j, a, k in [
            (1, 0.88, 1.1),
            (2.001, 0.31, 4.4),
            (3.003, -0.31, 7.3),
            (4.008, -0.18, 12),
            (5.016, 0.115, 13.5),
            (6.022, 0.1, 18),
            (7.04, -0.066, 27),
        ]
    )
    if rectify:
        tone = 1.57 * filt(np.maximum(0, tone), 0.62 * hz(n), "highpass")
    attack = 0.233 * filt(noise(t, 333 + n), [1810, 6820], "bandpass") * env(t, 0.00034, 0.004)
    return 0.821 * filt(tone, 3100) * env(t, 0.00193, 0.427, d * 0.5) + attack
