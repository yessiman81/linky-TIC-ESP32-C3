"""Chaîne de réception TIC : I1–I2 (porteuse 50 kHz modulée en tout-ou-rien) → R1 1,2 kΩ → PC814 → émetteur
sur R2 → 2N7002 (Q1) → GPIO20, décodé comme le ferait l'UART (échantillon au milieu du bit, 7E1).

Modèle comportemental du phototransistor (fiche Sharp PC814) :
 - courant LED  If = (|v| − 1,0 V) / R1  (LED tête-bêche : conduit sur les deux alternances)
 - réponse propre : fc ≈ 80 kHz sous 100 Ω → τ ≈ 2 µs
 - montée : la tension d'émetteur tend vers min(3,3 − 0,2 V ; CTR·If·R2)
 - descente : décharge de la capacité collecteur-base amplifiée par le gain, τoff ≈ R2·K, K = 3 à 12 ns
   (soit ≈ 30 à 120 µs sous 10 kΩ, cohérent avec fc ≈ 1,3 à 5 kHz pour RL = 10 kΩ sur les courbes Sharp).
Spéc. Enedis : '0' = porteuse 1,2 V à 5 V crête (charge 100 Ω–2 kΩ) ; '1' = résidu ≤ 0,2 V crête.
"""
import numpy as np, math, json, itertools
rng = np.random.default_rng(7)

def frame_bits(byte):
    d = [(byte >> i) & 1 for i in range(7)]
    return [0] + d + [sum(d) & 1] + [1]           # start, 7 bits LSB d'abord, parité paire, stop

def simulate(baud, vpk, ctr, K, R2, R1=1200, nbytes=60, f=50e3):
    tb = 1 / baud; dt = 0.25e-6 if baud > 2000 else 1e-6
    data = rng.integers(0, 128, nbytes)
    # motif difficile en tête : 0x55/0x2A (alternance), 0x7F (un seul 0), 0x00
    data[:4] = [0x55, 0x2A, 0x7F, 0x40]
    bits = []
    for b in data: bits += frame_bits(int(b)) + [1, 1]     # 2 bits d'arrêt de repos entre caractères
    n = int(len(bits) * tb / dt)
    t = np.arange(n) * dt
    bit = np.array(bits)[np.minimum((t / tb).astype(int), len(bits) - 1)]
    amp = np.where(bit == 0, vpk, 0.2)
    v = amp * np.sin(2 * math.pi * f * t + 0.7)
    If = np.maximum(0, np.abs(v) - 1.0) / R1
    # filtre propre du phototransistor (τ 2 µs)
    a = dt / 2e-6; Iff = np.empty(n); y = 0.0
    for i in range(n): y += (If[i] - y) * a; Iff[i] = y
    vt = np.minimum(3.1, ctr * Iff * R2)
    ton = 2e-6 + R2 * 20e-12; toff = R2 * K
    an, af = dt / ton, dt / toff
    ve = np.empty(n); y = 0.0
    for i in range(n):
        d = vt[i] - y
        y += d * (an if d > 0 else af); ve[i] = y
    return data, bits, tb, dt, ve

def uart_decode(ve, vth, tb, dt, nbytes):
    rx = (ve < vth).astype(np.int8)         # Q1 conduit → RX bas
    spb = tb / dt; out = []; i = 0; n = len(rx)
    while len(out) < nbytes and i < n - int(10 * spb):
        if rx[i] == 0:                      # front de start
            mid = i + spb / 2
            if rx[int(mid)] != 0: i += 1; continue
            b = [rx[int(mid + k * spb)] for k in range(1, 10)]
            d = b[:7]; par, stop = b[7], b[8]
            val = sum(x << k for k, x in enumerate(d))
            ok = (sum(d) & 1) == par and stop == 1
            out.append(val if ok else -1)
            i = int(mid + 9.5 * spb)        # milieu du bit de stop → attendre le prochain front
        else: i += 1
    return out

def ber(baud, vpk, ctr, K, R2, vths=(1.0, 2.5)):
    data, bits, tb, dt, ve = simulate(baud, vpk, ctr, K, R2)
    r = {}
    for vth in vths:
        got = uart_decode(ve, vth, tb, dt, len(data))
        good = sum(1 for a, b in zip(data, got) if a == b)
        r[vth] = 1 - good / len(data)
    return r, float(ve.max())

if __name__ == "__main__":
    results = []
    print("Taux d'erreur caractère (seuil Q1 1,0 V / 2,5 V = 2N7002 min / max)")
    for baud in (9600, 1200):
        for R2 in (10e3, 4.7e3, 2.2e3):
            for vpk in (1.2, 2.0, 5.0):
                row = []
                for ctr in (0.2, 0.5, 1.0, 3.0):
                    for K in (3e-9, 6e-9, 12e-9):
                        e, vmax = ber(baud, vpk, ctr, K, R2)
                        results.append(dict(baud=baud, R2=R2, vpk=vpk, ctr=ctr, K=K, err_vth1=e[1.0], err_vth25=e[2.5], ve_max=vmax))
                        row.append(max(e.values()))
                print(f"  {baud:5d} bd R2 {R2/1e3:4.1f} k  {vpk:.1f} V crête : " +
                      " | ".join(f"CTR {c:>3.0%}: " + " ".join(f"{x:4.0%}" for x in row[j*3:(j+1)*3]) for j, c in enumerate((0.2, 0.5, 1.0, 3.0))))
    json.dump(results, open('r3.json', 'w'), indent=0)
