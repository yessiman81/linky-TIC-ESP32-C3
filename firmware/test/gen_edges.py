"""Génère les fronts (horodatage µs, niveau logique) que verrait GPIO20 pour 3 trames TIC standard
réelles, à travers le modèle PC814 → 2N7002 de tests/t3_signal.py. Sert à test_softrx.cpp."""
import os, sys, math, numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'simulations'))
F = open('frame_std.bin', 'rb').read()
def wave(data, vpk, ctr, K, R2, R1, f=50e3, baud=9600):
    tb = 1/baud; dt = 0.25e-6
    bits = [1]*40
    for b in data:
        d = [(b >> i) & 1 for i in range(7)]
        bits += [0] + d + [sum(d) & 1] + [1]
    bits += [1]*40
    n = int(len(bits)*tb/dt); t = np.arange(n)*dt
    bit = np.array(bits)[np.minimum((t/tb).astype(int), len(bits)-1)]
    v = np.where(bit == 0, vpk, 0.2)*np.sin(2*math.pi*f*t + 0.7)
    If = np.maximum(0, np.abs(v)-1.0)/R1
    from scipy.signal import lfilter
    a = dt/2e-6; Iff = lfilter([a], [1, -(1-a)], If)
    vt = np.minimum(3.1, ctr*Iff*R2)
    an, af = dt/(2e-6 + R2*20e-12), dt/(R2*K)
    ve = np.empty(n); y = 0.0
    for i in range(n):
        d_ = vt[i]-y; y += d_*(an if d_ > 0 else af); ve[i] = y
    return t, ve
cas = [("actuel_K3_s1",   1200, 10e3, 3e-9, 1.0),
       ("actuel_K6_s1",   1200, 10e3, 6e-9, 1.0),   # UART en échec dans la simulation d'hier
       ("actuel_K6_s25",  1200, 10e3, 6e-9, 2.5),
       ("actuel_K12_s25", 1200, 10e3, 12e-9, 2.5),
       ("modifie_K6_s1",   680, 4.7e3, 6e-9, 1.0),
       ("modifie_K12_s1",  680, 4.7e3, 12e-9, 1.0)]
for nom, R1, R2, K, vth in cas:
    t, ve = wave(F*3, 4.0, 1.0, K, R2, R1)
    rx = (ve < vth).astype(np.int8)          # 1 = Q1 bloqué = ligne au repos
    idx = np.flatnonzero(np.diff(rx)) + 1
    with open(f'edges/{nom}.txt', 'w') as fh:
        for i in idx: fh.write(f"{int(t[i]*1e6)} {int(rx[i])}\n")
        fh.write(f"END {int(t[-1]*1e6)}\n")
    print(nom, len(idx), "fronts")
