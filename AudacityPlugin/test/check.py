"""Compare the LV2 plugin against an independent numpy model of the Wwise
ToneFilterFX::Execute algorithm (1024-frame buffers, zeroed accumulator).

usage: python3 check.py <test_host> <plugin.so>
"""

import os
import subprocess
import sys
import tempfile

import numpy as np

BLOCK = 1024
Q = 40.0
FREQS = np.array([
    185.00, 196.00, 207.65, 220.00, 233.08, 246.94, 261.63, 277.18,
    293.66, 311.13, 329.63, 349.23, 369.99, 392.00, 415.30, 440.00,
    466.16, 493.88, 523.25, 554.37, 587.33, 622.25, 659.25, 698.46,
    739.99, 783.99, 830.61, 880.00, 932.33, 987.77, 1046.50, 1108.73,
    1174.66, 1244.51, 1318.51, 1396.91, 1479.98, 1567.98, 1661.22, 1760.00,
    1864.66, 1975.53, 2093.00, 2217.46, 2349.32, 2489.02, 2637.02, 2793.83,
])


def reference(x, rate, mix):
    """Wwise Execute(), one engine buffer of BLOCK frames at a time."""
    w = 2 * np.pi * FREQS / rate
    alpha = np.sin(w) / (2 * Q)
    scale = 1 / (1 + alpha)
    b0, b2 = alpha * scale, -alpha * scale
    a1, a2 = -2 * np.cos(w) * scale, (1 - alpha) * scale
    s1 = np.zeros_like(FREQS)
    s2 = np.zeros_like(FREQS)

    out = np.zeros(len(x))
    for start in range(0, len(x) - BLOCK + 1, BLOCK):
        blk = x[start:start + BLOCK].astype(np.float64)
        bands = np.empty((BLOCK, len(FREQS)))
        for i, xi in enumerate(blk):
            y = b0 * xi + s1
            s1 = -a1 * y + s2
            s2 = b2 * xi - a2 * y
            bands[i] = y
        rms = np.sqrt(np.mean(bands ** 2, axis=0))
        wet = np.where(bands > 0, rms, -rms).sum(axis=1)
        out[start:start + BLOCK] = wet * mix + blk * (1 - mix)
    return out


def make_signal(rate, seconds=0.6):
    rng = np.random.default_rng(7)
    t = np.arange(int(rate * seconds)) / rate
    sig = 0.3 * np.sin(2 * np.pi * 440 * t) + 0.2 * np.sin(2 * np.pi * 1318.5 * t)
    sig += 0.1 * rng.standard_normal(len(t))
    sig[len(t) // 2: len(t) // 2 + 3000] = 0.0  # a stretch of silence
    return sig.astype(np.float32)


def run_plugin(host, lib, rate, mix, sig, tmp):
    src, dst = os.path.join(tmp, "in.f32"), os.path.join(tmp, "out.f32")
    sig.tofile(src)
    res = subprocess.run([host, lib, str(rate), str(mix), src, dst],
                         check=True, capture_output=True, text=True)
    return int(res.stdout.strip()), np.fromfile(dst, dtype=np.float32)


def main():
    host, lib = sys.argv[1], sys.argv[2]
    failures = 0
    with tempfile.TemporaryDirectory() as tmp:
        for rate in (44100, 48000):
            sig = make_signal(rate)
            for mix in (0.0, 0.5, 1.0):
                latency, out = run_plugin(host, lib, rate, mix, sig, tmp)
                ref = reference(sig, rate, mix)
                n = (len(sig) // BLOCK) * BLOCK
                got = out[latency:latency + n - latency] if latency else out[:n]
                exp = ref[:len(got)]
                err = float(np.max(np.abs(got - exp)))
                peak = float(np.max(np.abs(exp)))
                ok = latency == BLOCK and np.all(out[:latency] == 0) and err <= 1e-5 * max(1.0, peak)
                failures += not ok
                print(f"{'PASS' if ok else 'FAIL'} rate={rate} mix={mix} "
                      f"latency={latency} max_err={err:.2e} peak={peak:.3f}")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
