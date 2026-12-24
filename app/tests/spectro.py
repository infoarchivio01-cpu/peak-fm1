"""Spectrograms of rendered WAVs on one sheet: spectro.py OUT.png a.wav b.wav ... (log frequency 40 Hz - 16 kHz, 70 dB)"""
import sys, wave, numpy as np
from PIL import Image, ImageDraw
W, H, C = 380, 170, 4
fs = sys.argv[2:]; rows = (len(fs) + C - 1) // C
im = Image.new("RGB", (W * C, (H + 16) * rows)); dr = ImageDraw.Draw(im)
for n, f in enumerate(fs):
    w = wave.open(f); d = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).mean(1) / 32768; N = 4096
    t = np.linspace(0, len(d) - N, W - 6).astype(int); s = np.array([np.abs(np.fft.rfft(d[i:i + N] * np.hanning(N))) for i in t]).T
    k = (40 * 400 ** (np.arange(H) / H) / 44100 * N).astype(int); y = 20 * np.log10(s[k] + 1e-6); v = np.clip((y - y.max() + 70) / 70, 0, 1)[::-1]
    rgb = np.stack([v ** 1.2 * 255, v ** 2 * 200, (v ** 0.7) * 150 * (1 - v) + v ** 4 * 200], -1).astype(np.uint8)
    im.paste(Image.fromarray(rgb), ((n % C) * W, (n // C) * (H + 16) + 14)); dr.text(((n % C) * W + 4, (n // C) * (H + 16) + 1), f.split("/")[-1], fill="white")
im.save(sys.argv[1])
