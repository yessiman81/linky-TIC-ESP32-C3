"""Simulation de la chaîne d'alimentation : TIC (50 kHz) → pont BAT54 → C1+C2 → HT7550-1 → supercap 1,5 F
→ UVLO TLV3012B → AO3401A → LOLIN C3 Mini (profil de consommation par cycle).

Deux échelles de temps :
 1. 50 kHz : simulation transitoire du pont à VCAP fixée → courant de charge moyen I(VCAP)
 2. secondes : intégration de VCAP avec I(VCAP), l'UVLO et le profil de l'ESP.
"""
import numpy as np, json, math
rng = np.random.default_rng(1)
out = {}

# ---------- 0. Seuils UVLO, Monte Carlo
def seuils(R5, R6, R7, vref, vos=0.0, hint=0.0):
    p = lambda a, b: a * b / (a + b)
    vt = vref + vos
    von = (vt + hint / 2) * (1 + R5 / p(R6, R7))
    voff = (vt - hint / 2) * (1 + p(R5, R7) / R6)
    return von, voff
von0, voff0 = seuils(2e6, 1e6, 9.53e6, 1.242)
N = 200000
tol = lambda v, t: v * (1 + rng.uniform(-t, t, N))
R5, R6, R7 = tol(2e6, .01), tol(1e6, .01), tol(9.53e6, .01)
vref = 1.242 * (1 + rng.uniform(-.01, .01, N)) * (1 + rng.uniform(-1, 1, N) * 100e-6 * 35)   # 1 % + 100 ppm/°C sur ±35 °C
vos = rng.uniform(-6e-3, 6e-3, N)                         # décalage max
hint = rng.uniform(0, 12e-3, N)                           # hystérésis interne de la version B (≈ 6 mV typ.)
von, voff = seuils(R5, R6, R7, vref, vos, hint)
q = lambda a: (float(np.percentile(a, .1)), float(np.percentile(a, 99.9)))
out['uvlo'] = dict(von_nom=von0, voff_nom=voff0, von_999=q(von), voff_999=q(voff), hyst_min=float((von - voff).min()))
print(f"UVLO nominal : marche {von0:.3f} V, arrêt {voff0:.3f} V")
print(f"UVLO 99,8 % des cartes : marche {q(von)[0]:.3f}–{q(von)[1]:.3f} V, arrêt {q(voff)[0]:.3f}–{q(voff)[1]:.3f} V, hystérésis min {(von-voff).min():.3f} V")

# ---------- 1. Source TIC : recherche du pire cas conforme à la spécification
# Spéc : à vide ≤ 13 Vrms ; ≥ 130 mW dans toute charge résistive 225–335 Ω ; 6 Vrms ±10 % en charge.
def rs_max(voc):
    """Plus grande résistance interne qui donne encore 130 mW et ≥ 5,4 Vrms entre 225 et 335 Ω."""
    lo, hi = 0.0, 2000.0
    for _ in range(60):
        rs = (lo + hi) / 2
        R = np.linspace(225, 335, 50)
        v = voc * R / (rs + R)
        okk = (v ** 2 / R).min() >= 0.130 and v.min() >= 5.4
        lo, hi = (rs, hi) if okk else (lo, rs)
    return lo

# ---------- Modèle du pont à 50 kHz
VT = 0.02585
def diode_i(v, Is=9.7e-8, n=1.34, Rs=2.0):
    """BAT54 (ajusté sur la fiche : 0,32 V à 1 mA, 0,40 V à 10 mA, 0,5 V à 30 mA), résolution de V = Vd + I·Rs."""
    v = np.asarray(v, float); i = np.zeros_like(v); m = v > 0.05
    vd = np.minimum(v[m], 0.6)
    for _ in range(40):
        ii = Is * (np.exp(vd / (n * VT)) - 1)
        f = vd + ii * Rs - v[m]; df = 1 + ii / (n * VT) * Rs
        vd = vd - f / df
    i[m] = Is * (np.exp(vd / (n * VT)) - 1)
    return i

IGR = np.concatenate([[0], np.logspace(-9, -0.5, 400)])
def vd_of_i(i, Is=9.7e-8, n=1.34, Rs=2.0): return n * VT * np.log1p(i / Is) + i * Rs
def make_vtot(rs): return 2 * vd_of_i(IGR) + IGR * rs
VTOT = None
def i_charge(vcap, voc_rms, rs, f=50e3, crect=1.1e-6, iload=0.0, cyc=60):
    """Courant moyen tiré par le régulateur (≈ courant dans VCAP) en régime établi, VCAP imposée.
    HT7550-1 : chute = 0,10 V + 8 Ω·I (≈ 0,35 V à 30 mA), limite 150 mA, régule à 5,0 V."""
    global VTOT
    VTOT = make_vtot(rs)
    vpk = voc_rms * math.sqrt(2); dt = 1 / f / 400; vr = vcap + 0.5; acc = 0; n = 0
    t = 0.0; steps = int(cyc / f / dt)
    for k in range(steps):
        vs = vpk * math.sin(2 * math.pi * f * t)
        vex = abs(vs) - vr
        isrc = float(np.interp(vex, VTOT, IGR)) if vex > 0 else 0.0
        if vcap < 5.0:
            ireg = max(0.0, (vr - vcap - 0.10) / 8.0); ireg = min(ireg, 0.15)
        else:
            ireg = iload
        vr += (isrc - ireg - 2.5e-6) * dt / crect
        if k > steps // 3: acc += ireg; n += 1
        t += dt
    return acc / n

cases = {}
for voc in (13.0, 11.0, 9.0):
    rs = rs_max(voc)
    cases[f"{voc:g} Vrms / {rs:.0f} Ω"] = (voc, rs)
print("\nSources TIC pire cas conformes (résistance interne maximale pour 130 mW dans 225–335 Ω) :")
grid = np.array([0.5, 1.5, 2.5, 3.3, 4.0, 4.5, 4.9])
tab = {}
for name, (voc, rs) in cases.items():
    ic = np.array([i_charge(v, voc, rs) for v in grid])
    tab[name] = ic
    print(f"  {name:22s}: " + "  ".join(f"{v:.1f} V→{i*1e3:5.1f} mA" for v, i in zip(grid, ic)))
out['charge'] = {k: dict(zip(map(float, grid), map(float, v))) for k, v in tab.items()}
worst = min(tab, key=lambda k: np.interp(4.0, grid, tab[k]))
print("  → cas le plus défavorable à 4 V :", worst)

# ---------- 2. Cycle complet
C, ESR, RDS = 1.5, 0.20, 0.09            # HY25 1,5 F (ESR prise pessimiste), AO3401A à VGS −3,3 V
ILEAK = 5e-6                              # fuite supercap
I_REPOS = 9.7e-6                           # carte, C3 Mini coupée
def profil(mode, dhcp, led):
    p = [(0.25, 0.025, 'boot')]
    p += [(1.5 if mode == 'standard' else 3.0, 0.020, 'lecture TIC')]
    p += [(1.5 if dhcp else 0.6, 0.090, 'Wi-Fi'), (0.4, 0.090, 'MQTT')]
    return p, (0.6e-3 if led else 15e-6)
I_PIC = 0.35                               # pics d'émission Wi-Fi

def ldo_c3(vin, i):                       # régulateur 3,3 V de la C3 Mini (type ME6211 : ≈ 0,1 V à 100 mA, 0,3 V à 300 mA)
    return min(3.3, vin - (0.03 + 0.9 * i))

def cycle_sim(source, periode, mode='standard', dhcp=False, led=True, duree=1800, dt=0.01, wifi_ok=True, ic_scale=1.0, fw='corrigé'):
    """Reproduit la logique du firmware : au réveil, mesure ; si V <= 3,50 V → deep sleep 15 à 180 s ;
    sinon lecture TIC, Wi-Fi (échec = 3 + 10 s de tentatives), MQTT, puis sommeil jusqu'à la fin de la période."""
    ic_tab = tab[source] * ic_scale
    p, isleep = profil(mode, dhcp, led)
    if not wifi_ok: p = [p[0], p[1], (13.0, 0.090, 'Wi-Fi en échec')]
    v = 0.0; on = False; t = 0.0; t_start = None; mins = []; v3_min = 9; nb = 0; coupe = 0; tension_basse = 0
    sched = []          # liste (fin, courant) de l'activité en cours
    t_next = 0.0
    while t < duree:
        ich = float(np.interp(v, grid, ic_tab)) if v < 5.0 else 0.0
        if not on:
            iload = I_REPOS
            if v >= von0:
                on = True; t_next = t
                if t_start is None: t_start = t
        else:
            if t >= t_next and not sched:            # réveil
                seuil = 3.60 if fw == 'corrigé' else 3.50
                if v <= seuil:
                    tension_basse += 1
                    ms = np.interp(v, [3.40, seuil], [180, 15]); t_next = t + 0.25 + ms; sched = [(t + 0.25, 0.025)]
                else:
                    nb += 1; acc = t
                    for d, i, nm in p: acc += d; sched.append((acc, i))
                    t_next = max(acc + 1, t + periode)
            iload = isleep
            while sched and t >= sched[0][0]: sched.pop(0)
            if sched: iload = sched[0][1]
            if fw == 'corrigé' and not wifi_ok and sched and len(sched) == 1 and iload >= 0.09 and v < 3.50:
                sched = []; t_next = t + 30          # abandon du Wi-Fi sous 3,50 V, deep sleep 30 s
            if iload >= 0.09:
                vpk = v - I_PIC * (ESR + RDS); v3_min = min(v3_min, ldo_c3(vpk, I_PIC))
            if v <= voff0: on = False; coupe += 1; sched = []
        v = min(v + (ich - iload - ILEAK) * dt / C, 5.0); t += dt
        if t_start is not None and t - t_start > 300: mins.append(v)
    return dict(premier_envoi_s=t_start, envois=nb, coupures=coupe, reveils_tension_basse=tension_basse,
                vcap_min_regime=min(mins) if mins else float('nan'), vcap_max_regime=max(mins) if mins else float('nan'),
                v3v3_min_pic=v3_min)

print("\nCycles (30 min simulées, logique du firmware, régime établi après 5 min) :")
res = []
def run(lbl, **kw):
    r = cycle_sim(**kw); r.update(cas=lbl, **{k: v for k, v in kw.items()}); res.append(r)
    print(f"  {lbl:44s}: 1er envoi {r['premier_envoi_s']:.0f} s, envois {r['envois']:3d}, réveils tension basse {r['reveils_tension_basse']:2d},"
          f" coupures UVLO {r['coupures']}, VCAP {r['vcap_min_regime']:.2f}–{r['vcap_max_regime']:.2f} V, 3V3 min {r['v3v3_min_pic']:.2f} V")
W = worst
for per in (20, 60):
    run(f"spéc. min, {per} s, standard, IP fixe", source=W, periode=per)
    run(f"spéc. min, {per} s, historique, DHCP", source=W, periode=per, mode='historique', dhcp=True)
run("spéc. min, 20 s, box coupée (firmware d'origine)", source=W, periode=20, wifi_ok=False, fw='origine')
run("spéc. min, 20 s, box coupée (firmware corrigé)", source=W, periode=20, wifi_ok=False)
run("TIC à 50 % de la spéc., 20 s, historique DHCP", source=W, periode=20, mode='historique', dhcp=True, ic_scale=0.5)
run("TIC à 30 % de la spéc., 20 s, historique DHCP", source=W, periode=20, mode='historique', dhcp=True, ic_scale=0.3)
run("TIC à 50 % de la spéc., firmware d'origine", source=W, periode=20, mode='historique', dhcp=True, ic_scale=0.5, fw='origine')
run("TIC à 30 % + box coupée, 20 s", source=W, periode=20, wifi_ok=False, ic_scale=0.3)
# Portail de configuration alimenté par la TIC seule (≈ 100 mA en AP+STA)
q = C * (5.0 - 3.40); net = 0.100 - float(np.interp(4.2, grid, tab[W]))
print(f"\nPortail web sur TIC seule : {q:.2f} C utiles de 5,0 à 3,4 V, consommation nette {net*1e3:.0f} mA → ≈ {q/net:.0f} s avant arrêt automatique (seuil 3,40 V)")
out['portail_s'] = q / net
# Arrêt UVLO : la C3 Mini peut-elle fonctionner jusqu'à 3,30 V ?
for vc in (3.99, 3.6, 3.5, 3.3):
    print(f"  VCAP {vc:.2f} V, pic 350 mA → 3V3 ≈ {ldo_c3(vc - I_PIC*(ESR+RDS), I_PIC):.2f} V ; 90 mA → {ldo_c3(vc - 0.09*(ESR+RDS), 0.09):.2f} V")
out['cycles'] = res
json.dump(out, open('r2.json', 'w'), indent=1, ensure_ascii=False, default=float)
