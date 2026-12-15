# Génère le projet KiCad 8 complet : schéma, PCB (placement + nets), BOM, fichiers projet.
import uuid, os, csv, re, json
OUT = "/home/claude/kicad2/linky-rev2"
os.makedirs(OUT + "/linky.pretty", exist_ok=True)
U = lambda: str(uuid.uuid4())
PROJECT = "linky-rev2"
ROOT = U()

# ------------------------------------------------------------------------------------------------
# Composants : réf, symbole, valeur, empreinte, fabricant, référence fabricant, description,
#              placement PCB (x, y, rot), position schéma (X, Y), nets par n° de broche
# ------------------------------------------------------------------------------------------------
C = []
def comp(ref, sym, val, fp, mfr, mpn, desc, pcb, sch, nets): C.append(dict(ref=ref, sym=sym, val=val, fp=fp, mfr=mfr, mpn=mpn, desc=desc, pcb=pcb, sch=sch, nets=nets, uuid=U()))
R0603, C0603, C0805 = "Resistor_SMD:R_0603_1608Metric", "Capacitor_SMD:C_0603_1608Metric", "Capacitor_SMD:C_0805_2012Metric"
SOT23 = "Package_TO_SOT_SMD:SOT-23"
comp("J1","SCREW3","Bornier TIC","TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-3_1x03_P5.00mm_Horizontal","Phoenix Contact","MKDS 1,5/ 3 (pas 5,0 mm)","Bornier à vis 3 pôles I1 / I2 / A",(4.6,10,270),(38.1,55.88),{"1":"I1","2":"I2","3":"A"})
comp("D3","TVS","SMAJ20CA","Diode_SMD:D_SMA","Littelfuse","SMAJ20CA","TVS bidirectionnelle 20 V (TIC 13 Vrms à vide = 18,4 V crête)",(12.4,27.6,0),(38.1,86.36),{"1":"A","2":"I1"})
comp("D1","BAT54C","BAT54C",SOT23,"Nexperia","BAT54C,215","Schottky double cathode commune (pont, côté +)",(11.5,3.0,0),(81.28,50.8),{"1":"A","2":"I1","3":"VRECT"})
comp("D2","BAT54A","BAT54A",SOT23,"Nexperia","BAT54A,215","Schottky double anode commune (pont, côté −)",(16.0,3.0,0),(81.28,76.2),{"1":"A","2":"I1","3":"GND"})
comp("C1","C","100n 25V",C0603,"","X7R 25 V","Découplage entrée régulateur",(20.2,2.0,0),(114.3,50.8),{"1":"VRECT","2":"GND"})
comp("C2","C","1u 25V",C0805,"","X7R 25 V","Réservoir entrée régulateur",(20.2,4.2,0),(114.3,66.04),{"1":"VRECT","2":"GND"})
comp("U2","LDO","HT7550-1","Package_TO_SOT_SMD:SOT-89-3","Holtek","HT7550-1 (SOT-89)","Régulateur 5,0 V, entrée 24 V, Iq 2,5 µA",(12.5,8.0,0),(172.72,55.88),{"1":"GND","2":"VRECT","3":"VCAP"})
comp("C4","C","4u7 10V",C0805,"","X5R 10 V","Stabilité sortie régulateur",(17.2,7.0,0),(205.74,50.8),{"1":"VCAP","2":"GND"})
comp("C3","CPOL","1,5F 5,5V","linky:SuperCap_17x8.5x22_P12mm_Couche","CAP-XX","HY25R58E22V155RN","Supercondensateur couché sous la C3 Mini (équiv. CDE DGH155Q5R5)",(25.6,9.0,0),(205.74,68.58),{"1":"VCAP","2":"GND"})
comp("U5","TLV3012","TLV3012B","Package_TO_SOT_SMD:SOT-23-6","Texas Instruments","TLV3012B (DBV)","Comparateur + référence 1,242 V, démarrage auto",(11.6,13.4,0),(175.26,124.46),{"1":"UVLO_EN","2":"GND","3":"SENSE","4":"REF","5":"REF","6":"VCAP"})
comp("R5","R","2M 1%",R0603,"","1 %","UVLO : diviseur haut",(15.6,11.6,0),(213.36,109.22),{"1":"VCAP","2":"SENSE"})
comp("R6","R","1M 1%",R0603,"","1 %","UVLO : diviseur bas",(15.6,13.4,0),(213.36,124.46),{"1":"SENSE","2":"GND"})
comp("R7","R","10M 1%",R0603,"","1 %","UVLO : hystérésis (marche 3,97 V / arrêt 3,31 V)",(15.6,15.2,0),(213.36,139.7),{"1":"UVLO_EN","2":"SENSE"})
comp("C5","C","10n",C0603,"","X7R","Filtrage SENSE",(20.6,13.4,0),(213.36,154.94),{"1":"SENSE","2":"GND"})
comp("Q2","NMOS","BSS138",SOT23,"onsemi","BSS138","Commande du transistor P",(19.6,9.8,0),(251.46,124.46),{"1":"UVLO_EN","2":"GND","3":"GATE_P"})
comp("R8","R","1M",R0603,"","","Rappel grille Q3",(20.6,15.4,0),(251.46,149.86),{"1":"VCAP","2":"GATE_P"})
comp("Q3","PMOS","AO3401A",SOT23,"Alpha & Omega","AO3401A","Interrupteur d'alimentation de la C3 Mini",(21.8,25.4,0),(289.56,124.46),{"1":"GATE_P","2":"VCAP","3":"VSW"})
comp("U6","LM66100","LM66100","Package_TO_SOT_SMD:SOT-363_SC-70-6","Texas Instruments","LM66100DCKR","Idéal-diode 1,5 A : empêche l'USB (VBUS) de recharger le supercondensateur",(25.4,25.4,270),(289.56,160.02),{"1":"VSW","2":"GND","3":"5V_C3","4":"GND","5":"GND","6":"5V_C3"})
comp("U3","PC814","LTV-814S-A","linky:SMDIP-4_W9.3mm","Lite-On","LTV-814S-TA1-A","Optocoupleur entrée AC, rang A (CTR 50–150 %), boîtier DIP-4 CMS (gull-wing) ; équivalent PC814A",(14.6,19.5,0),(76.2,144.78),{"1":"OPTO_IN","2":"I2","3":"OPTO_E","4":"3V3"})
comp("R1","R","680",R0603,"","","Limitation LED optocoupleur (impédance vue par la TIC ≈ 850 Ω)",(11.8,23.6,0),(38.1,139.7),{"1":"I1","2":"OPTO_IN"})
comp("R2","R","4k7",R0603,"","","Charge émetteur (retard du démodulateur réduit)",(16.0,23.6,0),(101.6,165.1),{"1":"OPTO_E","2":"GND"})
comp("Q1","NMOS","2N7002",SOT23,"Nexperia","2N7002","Inverseur du signal TIC (remplace BS170)",(22.1,20.0,0),(127.0,139.7),{"1":"OPTO_E","2":"GND","3":"TIC_RX"})
comp("R3","R","10k",R0603,"","","Rappel TIC_RX au 3,3 V",(23.2,14.0,90),(152.4,165.1),{"1":"TIC_RX","2":"3V3"})
comp("R9","R","1M 1%",R0603,"","1 %","Mesure tension : haut",(23.4,1.6,0),(38.1,210.82),{"1":"VCAP","2":"ADC_V"})
comp("R10","R","470k 1%",R0603,"","1 %","Mesure tension : bas (rapport 3,128)",(23.4,3.4,0),(38.1,226.06),{"1":"ADC_V","2":"GND"})
comp("C6","C","100n",C0603,"","X7R","Filtrage ADC",(23.6,5.2,0),(76.2,226.06),{"1":"ADC_V","2":"GND"})
comp("J2","C3J2","C3 Mini rangée 3V3–RST","Connector_PinSocket_2.54mm:PinSocket_1x08_P2.54mm_Vertical","","Barrette femelle 1x8 2,54 mm, H 8,5 mm (ou 11 mm)","Support LOLIN C3 Mini, rangée 1",(29.3,3.57,90),(355.6,66.04),{"1":"3V3","7":"ADC_V"})
comp("J3","C3J3","C3 Mini rangée 5V–TX","Connector_PinSocket_2.54mm:PinSocket_1x08_P2.54mm_Vertical","","Barrette femelle 1x8 2,54 mm, H 8,5 mm (ou 11 mm)","Support LOLIN C3 Mini, rangée 2",(29.3,26.43,90),(355.6,129.54),{"1":"5V_C3","2":"GND","7":"TIC_RX"})
for i,(n,x,y) in enumerate([("VCAP",17.4,28.8),("5V_C3",19.9,28.8),("3V3",22.5,28.8),("TIC_RX",25.1,28.8),("GND",7.6,26.0)]):
    comp("TP%d"%(i+1),"TP",n,"TestPoint:TestPoint_Pad_D1.5mm","","","Point de test "+n,(x,y,0),(177.8+i*25.4,213.36),{"1":n})
comp("H1","MH","M2","MountingHole:MountingHole_2.2mm_M2","","","Trou de fixation M2",(3.0,2.6,0),(177.8,241.3),{})
comp("H2","MH","M2","MountingHole:MountingHole_2.2mm_M2","","","Trou de fixation M2",(3.0,27.4,0),(203.2,241.3),{})

# ------------------------------------------------------------------------------------------------
# Symboles (boîtes génériques) : broches (n°, nom, côté)
# ------------------------------------------------------------------------------------------------
SYM = {
 "R":     dict(w=5.08, pins=[("1","~","L"),("2","~","R")], hide=True, prefix="R", desc="Résistance"),
 "C":     dict(w=5.08, pins=[("1","~","L"),("2","~","R")], hide=True, prefix="C", desc="Condensateur"),
 "CPOL":  dict(w=5.08, pins=[("1","+","L"),("2","−","R")], hide=False, prefix="C", desc="Supercondensateur polarisé"),
 "TVS":   dict(w=5.08, pins=[("1","A1","L"),("2","A2","R")], hide=True, prefix="D", desc="TVS bidirectionnelle"),
 "BAT54C":dict(w=10.16, pins=[("1","A1","L"),("2","A2","L"),("3","K","R")], prefix="D", desc="Double Schottky cathode commune"),
 "BAT54A":dict(w=10.16, pins=[("1","K1","L"),("2","K2","L"),("3","A","R")], prefix="D", desc="Double Schottky anode commune"),
 "LDO":   dict(w=15.24, pins=[("2","VIN","L"),("3","VOUT","R"),("1","GND","B")], prefix="U", desc="Régulateur linéaire"),
 "TLV3012":dict(w=12.7, pins=[("3","IN+","L"),("4","IN−","L"),("5","REF","L"),("1","OUT","R"),("6","V+","T"),("2","V−","B")], prefix="U", desc="Comparateur avec référence"),
 "NMOS":  dict(w=7.62, pins=[("1","G","L"),("3","D","T"),("2","S","B")], prefix="Q", desc="MOSFET canal N"),
 "PMOS":  dict(w=7.62, pins=[("1","G","L"),("2","S","T"),("3","D","B")], prefix="Q", desc="MOSFET canal P"),
 "LM66100":dict(w=12.7, pins=[("1","VIN","L"),("3","CE","L"),("6","VOUT","R"),("5","ST","R"),("2","GND","B"),("4","N/C","B")], prefix="U", desc="Idéal-diode avec validation (CE actif bas)"),
 "PC814": dict(w=12.7, pins=[("1","AC1","L"),("2","AC2","L"),("4","C","R"),("3","E","R")], prefix="U", desc="Optocoupleur entrée AC"),
 "SCREW3":dict(w=7.62, pins=[("1","I1","R"),("2","I2","R"),("3","A","R")], prefix="J", desc="Bornier 3 pôles"),
 "C3J2":  dict(w=10.16, pins=[(str(i+1),n,"L") for i,n in enumerate(["3V3","D8","D7","D6","D5","D0","A0","RST"])], prefix="J", desc="Barrette C3 Mini"),
 "C3J3":  dict(w=10.16, pins=[(str(i+1),n,"L") for i,n in enumerate(["5V","GND","D4","D3","D2","D1","RX","TX"])], prefix="J", desc="Barrette C3 Mini"),
 "TP":    dict(w=2.54, pins=[("1","~","L")], hide=True, prefix="TP", desc="Point de test"),
 "MH":    dict(w=5.08, pins=[], prefix="H", desc="Trou de fixation", nobom=True),
}
def f(v): return ("%.4f" % v).rstrip("0").rstrip(".")
def geom(s):
    d = SYM[s]; side = lambda k: [p for p in d["pins"] if p[2]==k]
    n = max(len(side("L")), len(side("R")), 1)
    h = 2.54*(n+1); w = d["w"]; L = 2.54; pts = {}
    for k in ("L","R"):
        for i,p in enumerate(side(k)):
            y = h/2 - 2.54*(i+1)
            pts[p[0]] = ((-w/2-L, y, 0) if k=="L" else (w/2+L, y, 180), k, p[1])
    for k in ("T","B"):
        lst = side(k)
        for i,p in enumerate(lst):
            x = (i-(len(lst)-1)/2)*2.54
            pts[p[0]] = ((x, h/2+L, 270) if k=="T" else (x, -h/2-L, 90), k, p[1])
    return w, h, pts
def eff(sz=1.27, hide=False, justify=None):
    j = " (justify %s)" % justify if justify else ""
    return "(effects (font (size %s %s))%s%s)" % (f(sz), f(sz), j, " (hide yes)" if hide else "")
def libsym(s):
    d = SYM[s]; w, h, pts = geom(s); nm = "linky:" + s
    hide = d.get("hide", False)
    o = ['(symbol "%s"%s%s (exclude_from_sim no) (in_bom %s) (on_board yes)' % (nm, " (pin_numbers hide)" if hide else "",
         " (pin_names (offset 0) hide)" if hide else " (pin_names (offset 0.508))", "no" if d.get("nobom") else "yes")]
    o.append('(property "Reference" "%s" (at 0 %s 0) %s)' % (d["prefix"], f(h/2+1.27), eff()))
    o.append('(property "Value" "%s" (at 0 %s 0) %s)' % (s, f(-h/2-1.27), eff()))
    o.append('(property "Footprint" "" (at 0 0 0) %s)' % eff(hide=True))
    o.append('(property "Datasheet" "~" (at 0 0 0) %s)' % eff(hide=True))
    o.append('(property "Description" "%s" (at 0 0 0) %s)' % (d["desc"], eff(hide=True)))
    o.append('(symbol "%s_0_1" (rectangle (start %s %s) (end %s %s) (stroke (width 0.254) (type default)) (fill (type background))))' % (s, f(-w/2), f(h/2), f(w/2), f(-h/2)))
    pl = []
    for num,(pt,k,name) in pts.items():
        pl.append('(pin passive line (at %s %s %d) (length 2.54) (name "%s" %s) (number "%s" %s))' % (f(pt[0]), f(pt[1]), pt[2], name, eff(), num, eff()))
    o.append('(symbol "%s_1_1" %s)' % (s, " ".join(pl)))
    o.append(")")
    return " ".join(o)

# ------------------------------------------------------------------------------------------------
# Schéma
# ------------------------------------------------------------------------------------------------
sch = []
def text(t, x, y, sz=1.27, bold=False):
    b = " (bold yes)" if bold else ""
    sch.append('(text "%s" (exclude_from_sim no) (at %s %s 0) (effects (font (size %s %s)%s) (justify left bottom)) (uuid "%s"))' % (t, f(x), f(y), f(sz), f(sz), b, U()))
for c in C:
    s = c["sym"]; w, h, pts = geom(s); X, Y = c["sch"]
    props = [('Reference', c["ref"], X - w/2, Y - h/2 - 1.27, False, "left bottom"),
             ('Value', c["val"], X - w/2, Y + h/2 + 2.54, False, "left top"),
             ('Footprint', c["fp"], X, Y, True, None), ('Datasheet', "~", X, Y, True, None),
             ('Description', c["desc"], X, Y, True, None), ('Fabricant', c["mfr"], X, Y, True, None),
             ('MPN', c["mpn"], X, Y, True, None)]
    o = ['(symbol (lib_id "linky:%s") (at %s %s 0) (unit 1) (exclude_from_sim no) (in_bom %s) (on_board yes) (dnp no) (uuid "%s")' % (
        s, f(X), f(Y), "no" if SYM[s].get("nobom") else "yes", c["uuid"])]
    for k,v,x,y,hid,j in props:
        o.append('(property "%s" "%s" (at %s %s 0) %s)' % (k, v, f(x), f(y), eff(hide=hid, justify=j)))
    for num in pts: o.append('(pin "%s" (uuid "%s"))' % (num, U()))
    o.append('(instances (project "%s" (path "/%s" (reference "%s") (unit 1))))' % (PROJECT, ROOT, c["ref"]))
    o.append(")")
    sch.append(" ".join(o))
    for num,(pt,k,name) in pts.items():
        px, py = X + pt[0], Y - pt[1]
        net = c["nets"].get(num)
        if not net:
            sch.append('(no_connect (at %s %s) (uuid "%s"))' % (f(px), f(py), U())); continue
        dx, dy, ang, just = {"L":(-2.54,0,180,"right bottom"),"R":(2.54,0,0,"left bottom"),"T":(0,-2.54,90,"left bottom"),"B":(0,2.54,270,"right bottom")}[k]
        ex, ey = px+dx, py+dy
        sch.append('(wire (pts (xy %s %s) (xy %s %s)) (stroke (width 0) (type default)) (uuid "%s"))' % (f(px),f(py),f(ex),f(ey),U()))
        sch.append('(label "%s" (at %s %s %d) (fields_autoplaced yes) %s (uuid "%s"))' % (net, f(ex), f(ey), ang, eff(justify=just), U()))
for t,x,y in [("1. Entrée TIC, protection et redressement",25.4,33.02),("2. Régulation 5 V et stockage",152.4,33.02),
              ("3. Démarrage automatique (UVLO) : marche 3,97 V, arrêt 3,31 V ; U6 = idéal-diode anti-retour USB",152.4,99.06),("4. Réception du signal TIC",25.4,119.38),
              ("5. Mesure de la tension du supercondensateur",25.4,193.04),("6. LOLIN C3 Mini v2.1 (sur barrettes)",330.2,33.02),
              ("7. Points de test et fixations",152.4,193.04)]:
    text(t, x, y, 2.0, True)
notes = ["Notes :",
 "- TIC : 13 Vrms max à vide (≈ 18 V après redressement) : U2 et D3 doivent tenir ≥ 20 V, C1/C2 25 V.",
 "- Brochages à confirmer : HT7550-1 (1 GND, 2 VIN, 3 VOUT), TLV3012B DBV (1 OUT, 2 V−, 3 IN+, 4 IN−, 5 REF, 6 V+).",
 "- J2.7 (position A0) = broche « 3 » de la C3 Mini v2.1 (GPIO3, ADC1_CH3) : valeur par défaut du firmware.",
 "- U6 LM66100 (CE relié à VOUT) : l'USB de la C3 Mini ne recharge plus le supercondensateur par la diode interne de Q3.",
 "- J3.7 = RX (GPIO20) : réception TIC. Programmation par l'USB natif (pas de cavalier).",
 "- C3 couché sous la C3 Mini : jeu ≈ 2,5 mm avec barrettes 8,5 mm (≈ 5 mm avec barrettes 11 mm).",
 "- Firmware : linky-c3.ino (seuils 3,6 / 3,4 V, rapport du pont 3,128, détection de l'alimentation USB)."]
for i,t in enumerate(notes): text(t, 330.2, 200.66 + i*5.08, 1.5, i == 0)

libs = " ".join(libsym(s) for s in SYM)
schtxt = ('(kicad_sch (version 20231120) (generator "eeschema") (generator_version "8.0") (uuid "%s") (paper "A3")\n'
  '(title_block (title "Module Linky TIC vers MQTT - LOLIN C3 Mini") (date "2026-12-02") (rev "2.3") (comment 1 "Alimenté par la TIC (A / I1), supercondensateur 5,5 V, démarrage automatique"))\n'
  '(lib_symbols %s)\n%s\n(sheet_instances (path "/" (page "1")))\n)\n') % (ROOT, libs, "\n".join(sch))
open(OUT + "/%s.kicad_sch" % PROJECT, "w").write(schtxt)

# ------------------------------------------------------------------------------------------------
# PCB : réutilise la bibliothèque d'empreintes et l'écriture de gen_base.py
# ------------------------------------------------------------------------------------------------
base = open("/home/claude/kicad2/gen_base.py").read()
head = base.split("# ---------- placement")[0]
tail = "# ---------- géométrie absolue" + base.split("# ---------- géométrie absolue")[1]
head = head.replace('"VCAP", "SENSE"', '"VCAP", "SENSE"')  # nets inchangés
adds = ["P = []", "def add(ref, lib, x, y, rot, val, nets, uid): P.append(dict(ref=ref, lib=lib, x=x, y=y, rot=rot, val=val, nets=nets, uid=uid))"]
for c in C:
    adds.append("add(%r,%r,%r,%r,%r,%r,%r,%r)" % (c["ref"], c["fp"], c["pcb"][0], c["pcb"][1], c["pcb"][2], c["val"], c["nets"], c["uuid"]))
tail = tail.replace("s.append('(attr %s)' % (\"smd\" if smdonly else \"through_hole\"))",
    "s.append('(attr %s)' % (\"smd\" if smdonly else \"through_hole\")); s.append('(path \"/%s\") (sheetname \"Racine\") (sheetfile \"" + PROJECT + ".kicad_sch\")' % p[\"uid\"])")
tail = tail.replace('"/home/claude/kicad/linky-rev2/linky-rev2.kicad_pcb"', repr(OUT + "/" + PROJECT + ".kicad_pcb"))
tail = tail.replace('open("/home/claude/kicad/geom.json","w")', 'open("/home/claude/kicad2/geom.json","w")')
tail = tail.replace('25.6, 7.0, "F.SilkS", 1.0))', '25.6, 7.0, "F.SilkS", 1.0)); g.append(gr_text("C3", 23.4, 9.0, "F.SilkS", 0.8))')
src = head + "\n".join(adds) + "\n" + tail
assert '(path' in src
open("/home/claude/kicad2/gen_pcb.py", "w").write(src)
exec(compile(src, "gen_pcb", "exec"), {})

# ------------------------------------------------------------------------------------------------
# BOM
# ------------------------------------------------------------------------------------------------
groups = {}
for c in C:
    if SYM[c["sym"]].get("nobom"): continue
    k = (c["val"], c["fp"], c["mfr"], c["mpn"], c["desc"] if c["sym"] not in ("R","C","TP") else "")
    groups.setdefault(k, []).append(c["ref"])
def refkey(r): m = re.match(r"([A-Z]+)(\d+)", r); return (m.group(1), int(m.group(2)))
rows = sorted(groups.items(), key=lambda kv: refkey(sorted(kv[1], key=refkey)[0]))
with open(OUT + "/BOM_%s.csv" % PROJECT, "w", newline="", encoding="utf-8-sig") as fh:
    w = csv.writer(fh, delimiter=";")
    w.writerow(["Références","Quantité","Valeur","Empreinte","Fabricant","Référence fabricant","Description"])
    for (val, fp, mfr, mpn, desc), refs in rows:
        refs = sorted(refs, key=refkey)
        w.writerow([", ".join(refs), len(refs), val, fp.split(":")[1], mfr, mpn, desc])
    w.writerow([])
    w.writerow(["(hors PCB)",1,"LOLIN C3 Mini v2.1","—","Wemos","LOLIN C3 Mini v2.1","Module ESP32-C3, firmware linky-c3.ino"])
    w.writerow(["(hors PCB)",2,"Barrette mâle 1x8","—","","2,54 mm","Fournie avec la C3 Mini, à souder sur le module"])
    w.writerow(["(hors PCB)",1,"Adhésif double face","—","","","Maintien du supercondensateur couché"])
json.dump([dict(ref=c["ref"], nets=c["nets"]) for c in C], open("/home/claude/kicad2/comps.json","w"))
print("OK", len(C), "composants")
