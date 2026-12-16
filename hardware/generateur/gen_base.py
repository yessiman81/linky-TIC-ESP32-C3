# Génère linky-rev2.kicad_pcb (KiCad 8) : placement des composants, nets, zones, contour.
import uuid, math, json
OX, OY = 100.0, 100.0          # origine de la carte dans la feuille
BW, BH = 58.0, 30.0
U = lambda: str(uuid.uuid4())

NETS = ["", "GND", "I1", "I2", "A", "VRECT", "VCAP", "SENSE", "UVLO_EN", "GATE_P", "5V_C3", "3V3",
        "TIC_RX", "ADC_V", "OPTO_IN", "OPTO_E", "REF", "VSW"]
NID = {n: i for i, n in enumerate(NETS)}

# ---------- bibliothèque d'empreintes (géométrie proche des empreintes officielles KiCad) ----------
def smd(num, x, y, w, h, shape="roundrect"): return dict(num=num, kind="smd", shape=shape, x=x, y=y, w=w, h=h)
def tht(num, x, y, d, drill, shape="circle"): return dict(num=num, kind="tht", shape=shape, x=x, y=y, w=d, h=d, drill=drill)
LIB = {
 "Resistor_SMD:R_0603_1608Metric": dict(pads=[smd("1",-0.825,0,0.8,0.95), smd("2",0.825,0,0.8,0.95)], crt=(-1.5,-0.75,1.5,0.75),
     model="Resistor_SMD.3dshapes/R_0603_1608Metric.wrl"),
 "Capacitor_SMD:C_0603_1608Metric": dict(pads=[smd("1",-0.775,0,0.9,0.95), smd("2",0.775,0,0.9,0.95)], crt=(-1.5,-0.75,1.5,0.75),
     model="Capacitor_SMD.3dshapes/C_0603_1608Metric.wrl"),
 "Capacitor_SMD:C_0805_2012Metric": dict(pads=[smd("1",-0.95,0,1.0,1.45), smd("2",0.95,0,1.0,1.45)], crt=(-1.7,-0.98,1.7,0.98),
     model="Capacitor_SMD.3dshapes/C_0805_2012Metric.wrl"),
 "Package_TO_SOT_SMD:SOT-23": dict(pads=[smd("1",-0.9375,-0.95,1.475,0.6), smd("2",-0.9375,0.95,1.475,0.6), smd("3",0.9375,0,1.475,0.6)],
     crt=(-1.92,-1.7,1.92,1.7), model="Package_TO_SOT_SMD.3dshapes/SOT-23.wrl"),
 "Package_TO_SOT_SMD:SOT-23-6": dict(pads=[smd("1",-1.1375,-0.95,1.325,0.6), smd("2",-1.1375,0,1.325,0.6), smd("3",-1.1375,0.95,1.325,0.6),
     smd("4",1.1375,0.95,1.325,0.6), smd("5",1.1375,0,1.325,0.6), smd("6",1.1375,-0.95,1.325,0.6)], crt=(-2.05,-1.7,2.05,1.7),
     model="Package_TO_SOT_SMD.3dshapes/SOT-23-6.wrl"),
 "Package_TO_SOT_SMD:SOT-363_SC-70-6": dict(pads=[smd("1",-0.95,-0.65,0.65,0.4), smd("2",-0.95,0,0.65,0.4), smd("3",-0.95,0.65,0.65,0.4),
     smd("4",0.95,0.65,0.65,0.4), smd("5",0.95,0,0.65,0.4), smd("6",0.95,-0.65,0.65,0.4)], crt=(-1.6,-1.3,1.6,1.3),
     model="Package_TO_SOT_SMD.3dshapes/SOT-363_SC-70-6.wrl"),
 "Package_TO_SOT_SMD:SOT-89-3": dict(pads=[smd("1",-1.8,-1.5,1.5,0.9), smd("2",-1.8,0,1.5,0.9), smd("3",-1.8,1.5,1.5,0.9),
     smd("2",0.9,0,2.4,2.0)], crt=(-2.9,-2.5,2.4,2.5), model="Package_TO_SOT_SMD.3dshapes/SOT-89-3.wrl"),
 "Diode_SMD:D_SMA": dict(pads=[smd("1",-2.0,0,2.5,1.8), smd("2",2.0,0,2.5,1.8)], crt=(-3.5,-1.65,3.5,1.65),
     model="Diode_SMD.3dshapes/D_SMA.wrl"),
 "linky:SMDIP-4_W9.3mm": dict(pads=[smd("1",-4.65,-1.27,1.6,1.3), smd("2",-4.65,1.27,1.6,1.3), smd("3",4.65,1.27,1.6,1.3), smd("4",4.65,-1.27,1.6,1.3)],
     crt=(-5.7,-2.6,5.7,2.6), model="Package_DIP.3dshapes/SMDIP-4_W9.53mm.wrl", body=(-3.25,-2.3,3.25,2.3)),
 "Package_DIP:DIP-4_W7.62mm": dict(pads=[tht("1",0,0,1.6,0.8,"rect"), tht("2",0,2.54,1.6,0.8), tht("3",7.62,2.54,1.6,0.8), tht("4",7.62,0,1.6,0.8)],
     crt=(-1.1,-1.55,8.7,4.1), model="Package_DIP.3dshapes/DIP-4_W7.62mm.wrl"),
 "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-3_1x03_P5.00mm_Horizontal": dict(
     pads=[tht("1",0,0,2.6,1.3,"rect"), tht("2",5,0,2.6,1.3), tht("3",10,0,2.6,1.3)], crt=(-3.0,-4.4,13.0,4.4),
     model="TerminalBlock_Phoenix.3dshapes/TerminalBlock_Phoenix_MKDS-1,5-3_1x03_P5.00mm_Horizontal.wrl"),
 "Connector_PinSocket_2.54mm:PinSocket_1x08_P2.54mm_Vertical": dict(
     pads=[tht("1",0,0,1.7,1.0,"rect")]+[tht(str(i+1),0,2.54*i,1.7,1.0,"oval") for i in range(1,8)], crt=(-1.8,-1.8,1.8,19.6),
     model="Connector_PinSocket_2.54mm.3dshapes/PinSocket_1x08_P2.54mm_Vertical.wrl"),
 "TestPoint:TestPoint_Pad_D1.5mm": dict(pads=[smd("1",0,0,1.5,1.5,"circle")], crt=(-1.25,-1.25,1.25,1.25), model=None),
 "MountingHole:MountingHole_2.2mm_M2": dict(pads=[dict(num="",kind="npth",shape="circle",x=0,y=0,w=2.2,h=2.2,drill=2.2)], crt=(-2.45,-2.45,2.45,2.45), model=None),
 # Supercondensateur 5,5 V 1,5 F (CAP-XX HY25 / CDE DGH) couché sur la face composants, sous la C3 Mini
 "linky:SuperCap_17x8.5x22_P12mm_Couche": dict(pads=[tht("1",0,0,2.2,1.1,"rect"), tht("2",0,12,2.2,1.1)],
     crt=(-1.5,-2.5,24.5,14.5), model=None, body=(2.0,-2.5,24.0,14.5)),
}

# ---------- placement (coordonnées carte : x 0..58, y 0..30, y vers le bas) ----------
P = []   # (ref, lib, x, y, rot, value, {pad: net})
def add(ref, lib, x, y, rot, val, nets): P.append(dict(ref=ref, lib=lib, x=x, y=y, rot=rot, val=val, nets=nets))
add("J1","TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-3_1x03_P5.00mm_Horizontal",4.6,10,270,"TIC I1/I2/A",{"1":"I1","2":"I2","3":"A"})
add("H1","MountingHole:MountingHole_2.2mm_M2",3.0,2.6,0,"M2",{})
add("H2","MountingHole:MountingHole_2.2mm_M2",3.0,27.4,0,"M2",{})
add("D3","Diode_SMD:D_SMA",12.4,27.6,0,"SMAJ20CA",{"1":"A","2":"I1"})
add("D1","Package_TO_SOT_SMD:SOT-23",11.5,3.0,0,"BAT54C",{"1":"A","2":"I1","3":"VRECT"})
add("D2","Package_TO_SOT_SMD:SOT-23",16.0,3.0,0,"BAT54A",{"1":"A","2":"I1","3":"GND"})
add("C1","Capacitor_SMD:C_0603_1608Metric",20.2,2.0,0,"100n 25V",{"1":"VRECT","2":"GND"})
add("C5","Capacitor_SMD:C_0805_2012Metric",20.2,4.2,0,"1u 25V",{"1":"VRECT","2":"GND"})
add("U2","Package_TO_SOT_SMD:SOT-89-3",12.5,8.0,0,"HT7550-1",{"1":"GND","2":"VRECT","3":"VCAP"})
add("C2","Capacitor_SMD:C_0805_2012Metric",17.2,7.0,0,"4u7 10V",{"1":"VCAP","2":"GND"})
add("U5","Package_TO_SOT_SMD:SOT-23-6",11.6,13.4,0,"TLV3012B",{"1":"UVLO_EN","2":"GND","3":"SENSE","4":"REF","5":"REF","6":"VCAP"})
add("R5","Resistor_SMD:R_0603_1608Metric",15.6,11.6,0,"2M 1%",{"1":"VCAP","2":"SENSE"})
add("R6","Resistor_SMD:R_0603_1608Metric",15.6,13.4,0,"1M 1%",{"1":"SENSE","2":"GND"})
add("R7","Resistor_SMD:R_0603_1608Metric",15.6,15.2,0,"10M 1%",{"1":"UVLO_EN","2":"SENSE"})
add("C6","Capacitor_SMD:C_0603_1608Metric",19.0,13.4,0,"10n",{"1":"SENSE","2":"GND"})
add("Q2","Package_TO_SOT_SMD:SOT-23",19.6,9.8,0,"BSS138",{"1":"UVLO_EN","2":"GND","3":"GATE_P"})
add("R8","Resistor_SMD:R_0603_1608Metric",19.0,15.4,0,"1M",{"1":"VCAP","2":"GATE_P"})
add("Q3","Package_TO_SOT_SMD:SOT-23",21.8,25.4,0,"AO3401A",{"1":"GATE_P","2":"VCAP","3":"5V_C3"})
add("U3","Package_DIP:DIP-4_W7.62mm",10.2,18.2,0,"PC814",{"1":"OPTO_IN","2":"I2","3":"OPTO_E","4":"3V3"})
add("R1","Resistor_SMD:R_0603_1608Metric",11.8,23.6,0,"1k2",{"1":"I1","2":"OPTO_IN"})
add("R2","Resistor_SMD:R_0603_1608Metric",16.0,23.6,0,"10k",{"1":"OPTO_E","2":"GND"})
add("Q1","Package_TO_SOT_SMD:SOT-23",21.0,20.0,0,"2N7002 (ou BS170)",{"1":"OPTO_E","2":"GND","3":"TIC_RX"})
add("R3","Resistor_SMD:R_0603_1608Metric",23.2,14.0,90,"10k",{"1":"TIC_RX","2":"3V3"})
add("R9","Resistor_SMD:R_0603_1608Metric",23.4,1.6,0,"1M 1%",{"1":"VCAP","2":"ADC_V"})
add("R10","Resistor_SMD:R_0603_1608Metric",23.4,3.4,0,"470k 1%",{"1":"ADC_V","2":"GND"})
add("C7","Capacitor_SMD:C_0603_1608Metric",23.6,5.2,0,"100n",{"1":"ADC_V","2":"GND"})
add("C_SC","linky:SuperCap_17x8.5x22_P12mm_Couche",25.6,9.0,0,"HY25R58E22V155RN 1,5F 5,5V",{"1":"VCAP","2":"GND"})
# Barrettes de la LOLIN C3 Mini (antenne vers la droite, USB vers la gauche)
add("J2","Connector_PinSocket_2.54mm:PinSocket_1x08_P2.54mm_Vertical",29.3,3.57,90,"C3 Mini (3V3..RST)",
    {"1":"3V3","2":"","3":"","4":"","5":"","6":"","7":"ADC_V","8":""})
add("J3","Connector_PinSocket_2.54mm:PinSocket_1x08_P2.54mm_Vertical",29.3,26.43,90,"C3 Mini (5V..TX)",
    {"1":"5V_C3","2":"GND","3":"","4":"","5":"","6":"","7":"TIC_RX","8":""})
add("TP1","TestPoint:TestPoint_Pad_D1.5mm",17.4,28.6,0,"VCAP",{"1":"VCAP"})
add("TP2","TestPoint:TestPoint_Pad_D1.5mm",19.9,28.6,0,"5V_C3",{"1":"5V_C3"})
add("TP3","TestPoint:TestPoint_Pad_D1.5mm",22.5,28.6,0,"3V3",{"1":"3V3"})
add("TP4","TestPoint:TestPoint_Pad_D1.5mm",25.1,28.6,0,"TIC_RX",{"1":"TIC_RX"})
add("TP5","TestPoint:TestPoint_Pad_D1.5mm",7.6,26.0,0,"GND",{"1":"GND"})

# ---------- géométrie absolue (pour contrôle) ----------
def rot(x, y, a):   # rotation KiCad (axe y vers le bas, angle positif = anti-horaire à l'écran)
    t = math.radians(a); return (x*math.cos(t) + y*math.sin(t), -x*math.sin(t) + y*math.cos(t))
def absbox(p, box):
    pts = [rot(box[i], box[j], p["rot"]) for i, j in ((0,1),(2,1),(0,3),(2,3))]
    xs = [p["x"]+q[0] for q in pts]; ys = [p["y"]+q[1] for q in pts]
    return (min(xs), min(ys), max(xs), max(ys))
def abspads(p):
    out = []
    for pd in LIB[p["lib"]]["pads"]:
        dx, dy = rot(pd["x"], pd["y"], p["rot"])
        w, h = (pd["w"], pd["h"]) if p["rot"] % 180 == 0 else (pd["h"], pd["w"])
        out.append(dict(pd, ax=p["x"]+dx, ay=p["y"]+dy, aw=w, ah=h, net=p["nets"].get(pd["num"], "")))
    return out

# ---------- écriture ----------
def f(v): return ("%.4f" % v).rstrip("0").rstrip(".")
def fp_text(kind, txt, x, y, layer, size=0.8, hide=False):
    return '(property "%s" "%s" (at %s %s 0) (layer "%s") %s(uuid "%s") (effects (font (size %s %s) (thickness %s))))' % (
        kind, txt, f(x), f(y), layer, "(hide yes) " if hide else "", U(), f(size), f(size), f(size*0.15))
def line(x1,y1,x2,y2,layer,w=0.12):
    return '(fp_line (start %s %s) (end %s %s) (stroke (width %s) (type solid)) (layer "%s") (uuid "%s"))' % (f(x1),f(y1),f(x2),f(y2),f(w),layer,U())
def rect(b,layer,w=0.05):
    x1,y1,x2,y2=b; return " ".join([line(x1,y1,x2,y1,layer,w),line(x2,y1,x2,y2,layer,w),line(x2,y2,x1,y2,layer,w),line(x1,y2,x1,y1,layer,w)])

import os
_SK = json.load(open("/home/claude/route/silk.json")) if os.path.exists("/home/claude/route/silk.json") else {}
SILK = _SK.get("labels", {}); SILKDOTS = _SK.get("dots", {})
out = []
for p in P:
    L = LIB[p["lib"]]
    smdonly = all(pd["kind"]=="smd" for pd in L["pads"])
    s = ['(footprint "%s" (layer "F.Cu") (uuid "%s") (at %s %s %s)' % (p["lib"], U(), f(OX+p["x"]), f(OY+p["y"]), f(p["rot"]))]
    c = L["crt"]
    _sk = SILK.get(p["ref"])
    if _sk:   # position calculée par silk.py (sans chevauchement), convertie dans le repère de l'empreinte
        _lx, _ly = rot(_sk[0]-p["x"], _sk[1]-p["y"], -p["rot"]); s.append(fp_text("Reference", p["ref"], _lx, _ly, "F.SilkS", _sk[2]))
    else: s.append(fp_text("Reference", p["ref"], 0, c[1]-0.7, "F.SilkS", 0.7))
    _dt = SILKDOTS.get(p["ref"])
    if _dt:   # repère de broche 1 (point plein)
        _lx, _ly = rot(_dt[0]-p["x"], _dt[1]-p["y"], -p["rot"])
        s.append('(fp_circle (center %s %s) (end %s %s) (stroke (width 0.1) (type solid)) (fill solid) (layer "F.SilkS") (uuid "%s"))' % (f(_lx), f(_ly), f(_lx+_dt[2]), f(_ly), U()))
    s.append(fp_text("Value", p["val"], 0, c[3]+0.7, "F.Fab", 0.6))
    s.append('(attr %s)' % ("smd" if smdonly else "through_hole"))
    s.append(rect(c, "F.CrtYd"))
    if "body" in L: s.append(rect(L["body"], "F.SilkS", 0.12)); s.append(rect(L["body"], "F.Fab", 0.1))
    else: s.append(rect((c[0]+0.25,c[1]+0.25,c[2]-0.25,c[3]-0.25), "F.Fab", 0.1))
    for pd in L["pads"]:
        net = p["nets"].get(pd["num"], "")
        netstr = ' (net %d "%s")' % (NID[net], net) if net else ""
        a = p["rot"]
        if pd["kind"] == "smd":
            extra = " (roundrect_rratio 0.25)" if pd["shape"]=="roundrect" else ""
            s.append('(pad "%s" smd %s (at %s %s %s) (size %s %s) (layers "F.Cu" "F.Paste" "F.Mask")%s%s (uuid "%s"))' % (
                pd["num"], pd["shape"], f(pd["x"]), f(pd["y"]), f(a), f(pd["w"]), f(pd["h"]), extra, netstr, U()))
        elif pd["kind"] == "tht":
            s.append('(pad "%s" thru_hole %s (at %s %s %s) (size %s %s) (drill %s) (layers "*.Cu" "*.Mask")%s (uuid "%s"))' % (
                pd["num"], pd["shape"], f(pd["x"]), f(pd["y"]), f(a), f(pd["w"]), f(pd["h"]), f(pd["drill"]), netstr, U()))
        else:
            s.append('(pad "" np_thru_hole circle (at 0 0) (size %s %s) (drill %s) (layers "*.Cu" "*.Mask") (uuid "%s"))' % (
                f(pd["w"]), f(pd["h"]), f(pd["drill"]), U()))
    if L.get("model"):
        s.append('(model "${KICAD8_3DMODEL_DIR}/%s" (offset (xyz 0 0 0)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0)))' % L["model"])
    s.append(")")
    out.append("\n  ".join(s))

def gr_line(x1,y1,x2,y2,layer,w):
    return '(gr_line (start %s %s) (end %s %s) (stroke (width %s) (type default)) (layer "%s") (uuid "%s"))' % (f(OX+x1),f(OY+y1),f(OX+x2),f(OY+y2),f(w),layer,U())
def gr_text(t,x,y,layer,size=1.0,rot=0,mirror=False):
    j = " (justify mirror)" if mirror else ""
    return '(gr_text "%s" (at %s %s %s) (layer "%s") (uuid "%s") (effects (font (size %s %s) (thickness %s))%s))' % (
        t,f(OX+x),f(OY+y),f(rot),layer,U(),f(size),f(size),f(size*0.15),j)
def poly(pts): return "(pts " + " ".join("(xy %s %s)" % (f(OX+x), f(OY+y)) for x, y in pts) + ")"

g = []
g.append('(gr_rect (start %s %s) (end %s %s) (stroke (width 0.1) (type default)) (fill none) (layer "Edge.Cuts") (uuid "%s"))' % (f(OX),f(OY),f(OX+BW),f(OY+BH),U()))
# Encombrement de la LOLIN C3 Mini (34,3 x 25,4) et de son antenne, sur Dwgs.User
mx0, my0 = 26.0, 2.3
for (a,b,c_,d) in [(mx0,my0,mx0+34.3,my0),(mx0+34.3,my0,mx0+34.3,my0+25.4),(mx0+34.3,my0+25.4,mx0,my0+25.4),(mx0,my0+25.4,mx0,my0)]:
    g.append(gr_line(a,b,c_,d,"Dwgs.User",0.15))
g.append(gr_text("LOLIN C3 Mini (sur barrettes, 11 mm sous le module)", mx0+17, my0+12.7-3.0, "Dwgs.User", 1.0))
g.append(gr_text("USB-C", mx0+3.5, my0+12.7, "Dwgs.User", 1.0, 90))
g.append(gr_text("ANTENNE", 55.0, 15.0, "F.SilkS", 1.2, 90))
g.append(gr_text("TIC: I1 I2 A", 5.4, 5.8, "F.SilkS", 0.8))
g.append(gr_text("+", 25.6, 7.0, "F.SilkS", 1.0))
g.append(gr_text("LINKY TIC rév. 2.3 - 2026", 29.0, 15.0, "B.SilkS", 1.5, 0, True))
g.append(gr_text("YESSIMAN81", 40.0, 19.5, "B.SilkS", 1.4, 0, True))
g.append(gr_text("GITHUB.COM/YESSIMAN81", 40.0, 21.8, "B.SilkS", 0.9, 0, True))
g.append(gr_text("TIC : I1  I2  A", 4.4, 15.0, "B.SilkS", 1.0, 90, True))
g.append(gr_text("Supercondensateur couché sous la C3 Mini, maintenu par colle/adhésif", mx0+17, 25.0, "Cmts.User", 0.8))

zones = []
# Plans de masse (non remplis : appuyer sur B dans KiCad)
for layer in ("F.Cu", "B.Cu"):
    zones.append('(zone (net 1) (net_name "GND") (layer "%s") (uuid "%s") (hatch edge 0.5) (connect_pads (clearance 0.3)) (min_thickness 0.25) (filled_areas_thickness no) (fill (thermal_gap 0.5) (thermal_bridge_width 0.5)) (polygon %s))'
                 % (layer, U(), poly([(0.3,0.3),(BW-0.3,0.3),(BW-0.3,BH-0.3),(0.3,BH-0.3)])))
# Zone interdite sous l'antenne (cuivre, pistes, vias, deux couches)
zones.append('(zone (net 0) (net_name "") (layers "F.Cu" "B.Cu") (uuid "%s") (name "Antenne") (hatch edge 0.5) (connect_pads (clearance 0)) (min_thickness 0.25) (filled_areas_thickness no) (keepout (tracks not_allowed) (vias not_allowed) (pads not_allowed) (copperpour not_allowed) (footprints allowed)) (fill (thermal_gap 0.5) (thermal_bridge_width 0.5)) (polygon %s))'
             % (U(), poly([(51.0,0),(BW,0),(BW,BH),(51.0,BH)])))

layers = '''(layers
    (0 "F.Cu" signal) (31 "B.Cu" signal) (32 "B.Adhes" user "B.Adhesive") (33 "F.Adhes" user "F.Adhesive")
    (34 "B.Paste" user) (35 "F.Paste" user) (36 "B.SilkS" user "B.Silkscreen") (37 "F.SilkS" user "F.Silkscreen")
    (38 "B.Mask" user) (39 "F.Mask" user) (40 "Dwgs.User" user "User.Drawings") (41 "Cmts.User" user "User.Comments")
    (42 "Eco1.User" user "User.Eco1") (43 "Eco2.User" user "User.Eco2") (44 "Edge.Cuts" user) (45 "Margin" user)
    (46 "B.CrtYd" user "B.Courtyard") (47 "F.CrtYd" user "F.Courtyard") (48 "B.Fab" user) (49 "F.Fab" user)
  )'''
txt = '(kicad_pcb (version 20240108) (generator "pcbnew") (generator_version "8.0")\n  (general (thickness 1.6) (legacy_teardrops no))\n  (paper "A4")\n  %s\n  (setup (pad_to_mask_clearance 0) (allow_soldermask_bridges_in_footprints no))\n' % layers
txt += "".join('  (net %d "%s")\n' % (i, n) for i, n in enumerate(NETS))
txt += "  " + "\n  ".join(out) + "\n  " + "\n  ".join(g) + "\n  " + "\n  ".join(zones) + "\n)\n"
open("/home/claude/kicad/linky-rev2/linky-rev2.kicad_pcb", "w").write(txt)
json.dump(dict(P=P, pads={p["ref"]: abspads(p) for p in P}, crt={p["ref"]: absbox(p, LIB[p["lib"]]["crt"]) for p in P}), open("/home/claude/kicad/geom.json","w"))
print("ok", len(P), "empreintes")
