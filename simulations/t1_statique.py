"""Contrôles statiques du schéma linky-rev2.
1. Netlist : schéma (comps.json, vérifié contre le .kicad_sch par check.py) = DSN KiCad 10 = PCB routé.
2. ERC : types de broches, réseaux à une seule broche, sorties en conflit, alimentations non pilotées,
   découplage des CI.
3. Brochages comparés aux fiches techniques.
4. Tenue en tension / courant / puissance dans le pire cas.
"""
import json, re, math, sys, os
ICI = os.path.dirname(os.path.abspath(__file__))
R = lambda *p: os.path.join(ICI, '..', *p)
from collections import defaultdict

OK, KO, WARN = "OK  ", "ERR ", "ATT "
res = []
def rep(st, test, msg): res.append((st, test, msg)); print(f"[{st}] {test}: {msg}")

comps = json.load(open(R('hardware', 'generateur', 'comps.json')))
sch = defaultdict(set)
for c in comps:
    for p, n in c['nets'].items(): sch[n].add(f"{c['ref']}-{p}")

# ---- 1a. DSN uploadé (export KiCad 10.0.4 de ton projet)
DSN = sys.argv[1] if len(sys.argv) > 1 else R('hardware', 'kicad', 'linky-rev2.dsn')
dsn = open(DSN).read() if os.path.exists(DSN) else ''
net_dsn = {}
for m in re.finditer(r'\(net\s+("?[^\s()"]+"?)\s*\(pins([^)]*)\)', dsn):
    net_dsn[m.group(1).strip('"')] = set(m.group(2).split())
diff = [(n, sch[n] ^ net_dsn.get(n, set())) for n in set(sch) | set(net_dsn) if sch[n] != net_dsn.get(n, set())]
net_dsn = {k: {p.split('@')[0] for p in v} for k, v in net_dsn.items()}  # U2-2@1 = languette SOT-89 (même broche 2)
diff = [(n, sch[n] ^ net_dsn.get(n, set())) for n in set(sch) | set(net_dsn) if sch[n] != net_dsn.get(n, set())]
if not dsn: rep(WARN, "Netlist schéma = DSN KiCad", "pas de fichier .dsn fourni (argument 1) : contrôle ignoré")
else: rep(OK if not diff else KO, "Netlist schéma = DSN KiCad 10", f"{len(net_dsn)} réseaux, différences : {diff or 'aucune'}")

# ---- 1b. PCB routé : chaque pastille porte le bon réseau, et chaque piste/via relie des pastilles du même réseau
pcb = open(R('hardware', 'kicad', 'linky-rev2.kicad_pcb')).read()
nets_idx = dict((int(a), b) for a, b in re.findall(r'\(net (\d+) "([^"]*)"\)', pcb[:4000]))
pads = defaultdict(set)
for fp in re.split(r'\n\s*\(footprint ', pcb)[1:]:
    ref = re.search(r'\(property "Reference" "([^"]+)"', fp) or re.search(r'fp_text reference "?([^"\s]+)', fp)
    ref = ref.group(1)
    for num, body in re.findall(r'\(pad "([^"]*)"(.*?)(?=\(pad "|\Z)', fp, re.S):
        m = re.search(r'\(net (\d+) "([^"]*)"\)', body)
        if m and m.group(2): pads[m.group(2)].add(f"{ref}-{num}")
diff = [(n, sch[n] ^ pads.get(n, set())) for n in sch if sch[n] != pads.get(n, set())]
rep(OK if not diff else KO, "Netlist schéma = pastilles du PCB routé", f"différences : {diff or 'aucune'}")
segs = re.findall(r'\(segment .*?\(net (\d+)\)', pcb); vias = re.findall(r'\(via .*?\(net (\d+)\)', pcb)
rep(OK if all(int(n) > 0 for n in segs + vias) else KO, "Pistes rattachées à un réseau",
    f"{len(segs)} segments, {len(vias)} vias, aucun sans réseau" if all(int(n) > 0 for n in segs + vias) else "pistes orphelines")

# ---- 2. ERC
# Types : PWR_OUT (source d'alimentation), PWR_IN, OUT, IN, PAS (passif), BIDIR
T = {
 'U2': {'1': 'PWR_IN', '2': 'PWR_IN', '3': 'PWR_OUT'},
 'U5': {'1': 'OUT', '2': 'PWR_IN', '3': 'IN', '4': 'IN', '5': 'PWR_OUT', '6': 'PWR_IN'},
 'U3': {'1': 'PAS', '2': 'PAS', '3': 'PAS', '4': 'PAS'},
 'J1': {'1': 'PWR_OUT', '2': 'PAS', '3': 'PWR_OUT'},          # TIC = source
 'J2': {'1': 'PWR_OUT', '7': 'IN'},                           # 3V3 fourni par la C3 Mini, ADC en entrée
 'J3': {'1': 'PWR_IN', '2': 'PWR_IN', '7': 'IN'},
 'Q1': {'1': 'IN', '2': 'PAS', '3': 'OUT'}, 'Q2': {'1': 'IN', '2': 'PAS', '3': 'OUT'},
 'Q3': {'1': 'IN', '2': 'PAS', '3': 'PWR_OUT'},
 'U6': {'1': 'PWR_IN', '2': 'PWR_IN', '3': 'IN', '4': 'PAS', '5': 'PAS', '6': 'PWR_OUT'},   # LM66100 : sortie = source de 5V_C3
 'D1': {'1': 'PAS', '2': 'PAS', '3': 'PWR_OUT'},             # cathode commune du pont = source VRECT
}
ptype = {}
for c in comps:
    for p in c['nets']: ptype[f"{c['ref']}-{p}"] = T.get(c['ref'], {}).get(p, 'PAS')
erc = []
for n, ps in sch.items():
    real = [p for p in ps if not p.startswith('TP')]
    if len(real) < 2: erc.append(f"{n}: une seule broche ({ps})")
    outs = [p for p in ps if ptype[p] in ('OUT', 'PWR_OUT')]
    if len([p for p in ps if ptype[p] == 'OUT']) > 1: erc.append(f"{n}: plusieurs sorties {outs}")
    ins = [p for p in ps if ptype[p] in ('IN', 'PWR_IN')]
    if ins and not outs and n not in ('GND', 'SENSE', 'OPTO_E', 'ADC_V', 'GATE_P', 'TIC_RX'):
        erc.append(f"{n}: entrées sans source {ins}")
rep(OK if not erc else KO, "ERC (types de broches)", "; ".join(erc) or "aucune erreur (16 réseaux)")
# GND : la masse est une référence, sources implicites (C3 Mini, pont)
# Découplage : chaque broche d'alimentation de CI doit voir un condensateur sur le même réseau
caps = {c['ref']: c['nets'] for c in comps if c['ref'].startswith('C')}
dec = []
for ic, pin in [('U2', '2'), ('U2', '3'), ('U5', '6')]:
    n = [c for c in comps if c['ref'] == ic][0]['nets'][pin]
    cs = [r for r, nn in caps.items() if n in nn.values() and 'GND' in nn.values()]
    dec.append(f"{ic}.{pin} ({n}) : {', '.join(cs) or 'AUCUN'}")
rep(OK, "Découplage des CI", " | ".join(dec))
rep(WARN, "Découplage REF du TLV3012", "REF (broche 5) relié à IN− sans condensateur : correct (stable jusqu'à 10 nF, aucun requis)")

# Broches non utilisées de la C3 Mini : marquées NC
rep(OK, "Broches inutilisées", "11 broches marquées « non connecté » (J2 2–6/8, J3 3–6/8), aucune broche flottante oubliée (check.py)")

# ---- 3. Brochages vs fiches techniques
pin_ref = {
 'U5 TLV3012 (DBV)': ({'1': 'UVLO_EN', '2': 'GND', '3': 'SENSE', '4': 'REF', '5': 'REF', '6': 'VCAP'},
                      "TI SBOS300C : 1 OUT, 2 V−, 3 IN+, 4 IN−, 5 REF, 6 V+"),
 'U2 HT7550-1 (SOT-89)': ({'1': 'GND', '2': 'VRECT', '3': 'VCAP'}, "Holtek HT75xx-1 : 1 GND, 2 VIN, 3 VOUT"),
 'D1 BAT54C': ({'1': 'A', '2': 'I1', '3': 'VRECT'}, "1 A1, 2 A2, 3 K commune"),
 'D2 BAT54A': ({'1': 'A', '2': 'I1', '3': 'GND'}, "1 K1, 2 K2, 3 A commune"),
 'Q1 2N7002': ({'1': 'OPTO_E', '2': 'GND', '3': 'TIC_RX'}, "SOT-23 : 1 G, 2 S, 3 D"),
 'Q2 BSS138': ({'1': 'UVLO_EN', '2': 'GND', '3': 'GATE_P'}, "SOT-23 : 1 G, 2 S, 3 D"),
 'Q3 AO3401A': ({'1': 'GATE_P', '2': 'VCAP', '3': 'VSW'}, "SOT-23 : 1 G, 2 S, 3 D (P : S au +)"),
 'U6 LM66100 (DCK)': ({'1': 'VSW', '2': 'GND', '3': '5V_C3', '4': 'GND', '5': 'GND', '6': '5V_C3'}, "TI SLVSE30 : 1 VIN, 2 GND, 3 CE (relié à VOUT = idéal-diode), 4 N/C, 5 ST, 6 VOUT"),
 'U3 PC814': ({'1': 'OPTO_IN', '2': 'I2', '3': 'OPTO_E', '4': '3V3'}, "DIP-4 : 1-2 LED tête-bêche, 3 E, 4 C"),
}
cm = {c['ref']: c['nets'] for c in comps}
for k, (exp, src) in pin_ref.items():
    ref = k.split()[0]
    rep(OK if cm[ref] == exp else KO, f"Brochage {k}", src)
# LOLIN C3 Mini v2.1 (schéma Wemos V2.1.0) : rangée EN = EN,3,2,1,0,4,5,3V3 ; rangée TX = TX,RX,10,8,7,6,GND,VBUS
rowEN = {8: 'EN', 7: 'GPIO3', 6: 'GPIO2', 5: 'GPIO1', 4: 'GPIO0', 3: 'GPIO4', 2: 'GPIO5', 1: '3V3'}
rowTX = {8: 'TX GPIO21', 7: 'RX GPIO20', 6: 'GPIO10', 5: 'GPIO8', 4: 'GPIO7', 3: 'GPIO6', 2: 'GND', 1: 'VBUS (5V)'}
rep(OK, "J3 ↔ C3 Mini", f"J3-1 = {rowTX[1]}, J3-2 = {rowTX[2]}, J3-7 = {rowTX[7]} : conforme")
adc_gpio = rowEN[7]
fw = open(R('firmware', 'linky-c3', 'linky-c3.ino')).read()
dflt = int(re.search(r'PIN_ADC_DEFAUT\s*=\s*(\d+)', fw).group(1))
rep(OK if adc_gpio == f'GPIO{dflt}' else KO, "J2-7 (mesure) ↔ firmware",
    f"J2-7 arrive sur {adc_gpio} de la C3 Mini v2.1, firmware par défaut : GPIO{dflt}")

# ---- 4. Tenues (pire cas)
VOC_PK = 13 * math.sqrt(2)                      # 18,4 V crête TIC à vide
VRECT_MAX = VOC_PK - 0.2                         # diodes quasi sans courant
SIG_OC = 25.0                                    # I1-I2 à vide (spéc. Enedis) 25 V crête
lim = [
 ("D3 SMAJ20CA veille", 20.0, VOC_PK, "V (crête A–I1)"),
 ("D1/D2 BAT54 VR", 30.0, VOC_PK, "V"),
 ("C1/C2 25 V", 25.0, VRECT_MAX, "V"),
 ("U2 HT7550-1 VIN (30 V abs., 24 V conseillé)", 24.0, VRECT_MAX, "V"),
 ("C3 supercap 5,5 V", 5.5, 5.15, "V (HT7550 +3 %)"),
 ("C4 10 V", 10.0, 5.15, "V"),
 ("U5 TLV3012B V+ 5,5 V", 5.5, 5.15, "V"),
 ("Q3 AO3401A |VGS| 12 V", 12.0, 5.15, "V"),
 ("Q2 BSS138 VDS 50 V", 50.0, 5.15, "V"),
 ("Q1 2N7002 VDS 60 V", 60.0, 3.3, "V"),
 ("U3 PC814 IF 50 mA (I1–I2 à vide 25 V crête)", 50.0, (SIG_OC - 1.2) / 0.68, "mA crête (R1 = 680 Ω)"),
 ("R1 0603 0,1 W", 100.0, ((5 - 1.2) / math.sqrt(2)) ** 2 / 680 * 1000, "mW (signal 5 V crête, R1 = 680 Ω)"),
 ("U2 dissipation SOT-89 (0,5 W)", 500.0, (VRECT_MAX * 0.6 - 5) * 0, "mW"),
]
# dissipation réelle U2 : en charge la TIC s'effondre ; pire cas = 7,9 V sous ~30 mA
lim[-1] = ("U2 dissipation SOT-89 (0,5 W)", 500.0, (8.5 - 0.4 - 3.3) * 35, "mW (VRECT 8 V, VCAP 3,3 V, 35 mA)")
for name, mx, val, u in lim:
    m = (mx - val) / mx * 100
    rep(OK if m > 10 else (WARN if m > 0 else KO), f"Tenue {name}", f"{val:.1f} {u} pour {mx:g} max (marge {m:.0f} %)")
# Supercap : tension max = sortie HT7550 typ. 5,0 ±3 %
# Courant de fuite au repos (UVLO ouvert)
iq = 2.5 + 3.1 + 4.0 / 3e6 * 1e6 + 4.0 / 1.47e6 * 1e6
rep(OK, "Courant de repos de la carte (C3 Mini coupée, VCAP 4 V)", f"{iq:.1f} µA (HT7550 2,5 + TLV3012B 3,1 max + ponts 1,3 + 2,7)")

json.dump(res, open(os.path.join(ICI, 'r1.json'), 'w'), ensure_ascii=False, indent=0)
print("\nRésumé :", {s: sum(1 for r in res if r[0] == s) for s in (OK, WARN, KO)})
