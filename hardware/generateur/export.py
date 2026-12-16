import json, math, uuid, csv, re, os, zipfile
G=json.load(open('/home/claude/kicad2/geom.json')); R=json.load(open('/home/claude/route/result.json'))
OUT='/home/claude/route/out'; BW,BH=58.0,30.0
NETS=["", "GND", "I1", "I2", "A", "VRECT", "VCAP", "SENSE", "UVLO_EN", "GATE_P", "5V_C3", "3V3","TIC_RX", "ADC_V", "OPTO_IN", "OPTO_E", "REF", "VSW"]
NID={n:i for i,n in enumerate(NETS)}; U=lambda: str(uuid.uuid4())
f=lambda v:("%.4f"%v).rstrip("0").rstrip(".")
# ---------- 1. PCB KiCad routé ----------
pcb=open('/home/claude/kicad2/linky-rev2/linky-rev2.kicad_pcb').read().rstrip()
assert pcb.endswith(')'); pcb=pcb[:-1]
add=[]
for t in R['tracks']:
    add.append('(segment (start %s %s) (end %s %s) (width %s) (layer "%s") (net %d) (uuid "%s"))'%(f(100+t['x1']),f(100+t['y1']),f(100+t['x2']),f(100+t['y2']),f(t['w']),"F.Cu" if t['layer']==0 else "B.Cu",NID[t['net']],U()))
for v in R['vias']:
    add.append('(via (at %s %s) (size 0.6) (drill 0.3) (layers "F.Cu" "B.Cu") (net %d) (uuid "%s"))'%(f(100+v['x']),f(100+v['y']),NID[v['net']],U()))
open(OUT+'/linky-rev2.kicad_pcb','w').write(pcb+"\n  "+"\n  ".join(add)+"\n)\n")
# ---------- 2. Session Specctra (.ses) pour import dans un projet KiCad existant ----------
S=lambda mm:int(round(mm*10000))   # résolution um 10 -> 0,1 µm
nets={}
for t in R['tracks']: nets.setdefault(t['net'],[]).append('(wire (path %s %d %d %d %d %d))'%("F.Cu" if t['layer']==0 else "B.Cu",S(t['w']),S(100+t['x1']),-S(100+t['y1']),S(100+t['x2']),-S(100+t['y2'])))
for v in R['vias']: nets.setdefault(v['net'],[]).append('(via "Via[0-1]_600:300_um" %d %d)'%(S(100+v['x']),-S(100+v['y'])))
ses=['(session linky-rev2.ses','  (base_design linky-rev2.dsn)','  (routes','    (resolution um 10)','    (parser (host_cad "KiCad\'s Pcbnew") (host_version "10.0.4"))',
     '    (library_out','      (padstack "Via[0-1]_600:300_um" (shape (circle F.Cu 6000 0 0)) (shape (circle B.Cu 6000 0 0)) (attach off))','    )','    (network_out']
for n,items in nets.items():
    ses.append('      (net %s'%n); ses+=['        '+i for i in items]; ses.append('      )')
ses+=['    )','  )',')']
open(OUT+'/linky-rev2.ses','w').write("\n".join(ses)+"\n")
# ---------- 3. Gerbers ----------
FONT={ # traits sur grille 4 x 6 (y vers le haut)
'A':[[(0,0),(0,4),(2,6),(4,4),(4,0)],[(0,3),(4,3)]],'B':[[(0,0),(0,6),(3,6),(4,5),(3,3),(0,3)],[(3,3),(4,2),(4,1),(3,0),(0,0)]],
'C':[[(4,1),(3,0),(1,0),(0,1),(0,5),(1,6),(3,6),(4,5)]],'D':[[(0,0),(0,6),(3,6),(4,5),(4,1),(3,0),(0,0)]],
'E':[[(4,0),(0,0),(0,6),(4,6)],[(0,3),(3,3)]],'G':[[(4,5),(3,6),(1,6),(0,5),(0,1),(1,0),(3,0),(4,1),(4,3),(2,3)]],
'H':[[(0,0),(0,6)],[(4,0),(4,6)],[(0,3),(4,3)]],'I':[[(1,0),(3,0)],[(2,0),(2,6)],[(1,6),(3,6)]],'J':[[(0,1),(1,0),(3,0),(4,1),(4,6)]],
'K':[[(0,0),(0,6)],[(4,6),(0,2)],[(1,3),(4,0)]],'L':[[(0,6),(0,0),(4,0)]],'M':[[(0,0),(0,6),(2,3),(4,6),(4,0)]],'N':[[(0,0),(0,6),(4,0),(4,6)]],
'O':[[(1,0),(0,1),(0,5),(1,6),(3,6),(4,5),(4,1),(3,0),(1,0)]],'P':[[(0,0),(0,6),(3,6),(4,5),(4,4),(3,3),(0,3)]],
'Q':[[(1,0),(0,1),(0,5),(1,6),(3,6),(4,5),(4,1),(3,0),(1,0)],[(2,2),(4,0)]],'R':[[(0,0),(0,6),(3,6),(4,5),(4,4),(3,3),(0,3)],[(2,3),(4,0)]],
'S':[[(4,5),(3,6),(1,6),(0,5),(0,4),(1,3),(3,3),(4,2),(4,1),(3,0),(1,0),(0,1)]],'T':[[(0,6),(4,6)],[(2,6),(2,0)]],
'U':[[(0,6),(0,1),(1,0),(3,0),(4,1),(4,6)]],'V':[[(0,6),(2,0),(4,6)]],'W':[[(0,6),(1,0),(2,3),(3,0),(4,6)]],'X':[[(0,0),(4,6)],[(0,6),(4,0)]],'Y':[[(0,6),(2,3),(4,6)],[(2,3),(2,0)]],
'0':[[(1,0),(0,1),(0,5),(1,6),(3,6),(4,5),(4,1),(3,0),(1,0)],[(0,1),(4,5)]],'1':[[(1,5),(2,6),(2,0)],[(1,0),(3,0)]],
'2':[[(0,5),(1,6),(3,6),(4,5),(4,4),(0,0),(4,0)]],'3':[[(0,5),(1,6),(3,6),(4,5),(4,4),(3,3),(4,2),(4,1),(3,0),(1,0),(0,1)],[(1,3),(3,3)]],
'4':[[(3,0),(3,6),(0,2),(4,2)]],'5':[[(4,6),(0,6),(0,3),(3,3),(4,2),(4,1),(3,0),(0,0)]],'6':[[(4,5),(3,6),(1,6),(0,5),(0,1),(1,0),(3,0),(4,1),(4,2),(3,3),(0,3)]],
'7':[[(0,6),(4,6),(1,0)]],'8':[[(1,3),(0,4),(0,5),(1,6),(3,6),(4,5),(4,4),(3,3),(1,3),(0,2),(0,1),(1,0),(3,0),(4,1),(4,2),(3,3)]],
'9':[[(0,1),(1,0),(3,0),(4,1),(4,5),(3,6),(1,6),(0,5),(0,4),(1,3),(4,3)]],'+':[[(0,3),(4,3)],[(2,1),(2,5)]],'-':[[(1,3),(3,3)]],
'.':[[(2,0),(2,0.3)]],':':[[(2,1),(2,1.3)],[(2,4),(2,4.3)]],'/':[[(0,0),(4,6)]],'_':[[(0,0),(4,0)]],' ':[]}
def text_strokes(s,x,y,h,center=True,rot=0):
    s=s.upper().replace('É','E').replace('È','E'); k=h/6; adv=5*k; L=len(s)*adv-k
    x0=x-L/2 if center else x; out=[]
    for n,ch in enumerate(s):
        for pl in FONT.get(ch,[]):
            pts=[]
            for (px,py) in pl:
                lx,ly=x0+n*adv+px*k-x, py*k-h/2      # repère glyphe : y vers le haut
                if rot==90: lx,ly=-ly,lx
                pts.append((x+lx,y-ly))              # carte : y vers le bas
            out.append(pts)
    return out
gy=lambda y:BH-y   # y carte (vers le bas) -> y Gerber (vers le haut)
class Gbr:
    def __init__(s,name,func): s.name=name; s.func=func; s.ap={}; s.body=[]
    def apt(s,key,defn):
        if key not in s.ap: s.ap[key]=(10+len(s.ap),defn)
        return s.ap[key][0]
    c=staticmethod(lambda v:"%d"%round(v*1e6))
    def flash_rect(s,x,y,w,h): d=s.apt(('R',round(w,4),round(h,4)),"R,%.4fX%.4f"%(w,h)); s.body.append("D%d*X%sY%sD03*"%(d,s.c(x),s.c(gy(y))))
    def flash_circ(s,x,y,dia): d=s.apt(('C',round(dia,4)),"C,%.4f"%dia); s.body.append("D%d*X%sY%sD03*"%(d,s.c(x),s.c(gy(y))))
    def line(s,pts,w,flip=True):
        d=s.apt(('C',round(w,4)),"C,%.4f"%w); s.body.append("D%d*"%d)
        for k,(x,y) in enumerate(pts): s.body.append("X%sY%sD0%d*"%(s.c(x),s.c(gy(y) if flip else y),2 if k==0 else 1))
    def save(s):
        hdr=["%%TF.GenerationSoftware,linky-rev2,generateur maison,1.0*%","%%TF.FileFunction,%s*%%"%s.func,"%FSLAX46Y46*%","%MOMM*%","%LPD*%"]
        hdr+=["%%ADD%d%s*%%"%(n,defn) for n,defn in s.ap.values()]
        open(OUT+'/gerbers/'+s.name,'w').write("\n".join(hdr+["G01*"]+s.body+["M02*"])+"\n")
L={k:Gbr(*v) for k,v in dict(FCu=("linky-rev2-F_Cu.gtl","Copper,L1,Top"),BCu=("linky-rev2-B_Cu.gbl","Copper,L2,Bot"),
   FM=("linky-rev2-F_Mask.gts","Soldermask,Top"),BM=("linky-rev2-B_Mask.gbs","Soldermask,Bot"),FP=("linky-rev2-F_Paste.gtp","Paste,Top"),
   FS=("linky-rev2-F_Silkscreen.gto","Legend,Top"),BS=("linky-rev2-B_Silkscreen.gbo","Legend,Bot"),E=("linky-rev2-Edge_Cuts.gm1","Profile,NP")).items()}
drills={}
for r,pl in G['pads'].items():
    for p in pl:
        x,y,w,h=p['ax'],p['ay'],p['aw'],p['ah']
        if p['kind']=='npth': drills.setdefault(('NPTH',p['drill']),[]).append((x,y)); continue
        layers=['F','B'] if p['kind']=='tht' else ['F']
        circ=p['shape'] in('circle','oval')
        for side in layers:
            cu,mk=L[side+'Cu'],L[side+'M']
            if circ: cu.flash_circ(x,y,w); mk.flash_circ(x,y,w+0.1)
            else: cu.flash_rect(x,y,w,h); mk.flash_rect(x,y,w+0.1,h+0.1)
        if p['kind']=='smd': (L['FP'].flash_circ(x,y,w) if circ else L['FP'].flash_rect(x,y,w,h))
        if p['kind']=='tht': drills.setdefault(('PTH',p['drill']),[]).append((x,y))
for t in R['tracks']: L['FCu' if t['layer']==0 else 'BCu'].line([(t['x1'],t['y1']),(t['x2'],t['y2'])],t['w'])
for v in R['vias']:
    L['FCu'].flash_circ(v['x'],v['y'],0.6); L['BCu'].flash_circ(v['x'],v['y'],0.6); drills.setdefault(('PTH',0.3),[]).append((v['x'],v['y']))
# sérigraphie : contours et repères placés sans chevauchement par silk.py
SK=json.load(open('/home/claude/route/silk.json'))
for r,b in SK['boxes'].items():
    if b: L['FS'].line([(b[0],b[1]),(b[2],b[1]),(b[2],b[3]),(b[0],b[3]),(b[0],b[1])],0.12)
for r,(x,y,h) in SK['labels'].items():
    for st in text_strokes(r,x,y,h): L['FS'].line(st,0.12 if h>=0.7 else 0.1)
# repères de broche 1 : point plein (cercle de rayon r/2 tracé avec un trait de largeur r)
import math as _m
for r,(x,y,rd) in SK.get('dots',{}).items():
    L['FS'].line([(x+rd/2*_m.cos(a*_m.pi/8), y+rd/2*_m.sin(a*_m.pi/8)) for a in range(17)], rd)
for s,x,y,h,rot in [("TIC: I1 I2 A",5.6,5.6,0.9,0),("+",25.6,7.2,1.0,0),("ANTENNE",54.5,15,1.4,90)]:
    for st in text_strokes(s,x,y,h,rot=rot): L['FS'].line(st,0.15)
for s_,x_,y_,h_ in [("LINKY TIC REV 2.3 - 2026",29,15,1.6),("YESSIMAN81",58-40,19.5,1.4),("GITHUB.COM/YESSIMAN81",58-40,21.8,0.9)]:
    for st in text_strokes(s_,x_,y_,h_): L['BS'].line([(58-px,py) for px,py in st],0.18 if h_>1 else 0.13)   # miroir face arrière
L['E'].line([(0,0),(BW,0),(BW,BH),(0,BH),(0,0)],0.1)
for g_ in L.values(): g_.save()
for kind in ('PTH','NPTH'):
    tools=sorted(d for k,d in drills if k==kind)
    lines=["M48","; linky-rev2 %s"%kind,"FMAT,2","METRIC"]+["T%dC%.3f"%(i+1,d) for i,d in enumerate(tools)]+["%","G90","G05"]
    for i,d in enumerate(tools):
        lines.append("T%d"%(i+1)); lines+=["X%.3fY%.3f"%(x,BH-y) for x,y in drills[(kind,d)]]
    lines.append("M30"); open(OUT+'/gerbers/linky-rev2-%s.drl'%kind,'w').write("\n".join(lines)+"\n")
zf=zipfile.ZipFile(OUT+'/linky-rev2-gerbers.zip','w',zipfile.ZIP_DEFLATED)
for fn in sorted(os.listdir(OUT+'/gerbers')): zf.write(OUT+'/gerbers/'+fn,fn)
zf.close()
# ---------- 4. CPL + BOM au format JLCPCB ----------
P=json.load(open('/home/claude/kicad2/geom.json'))['P']
bom=list(csv.reader(open('/home/claude/kicad2/linky-rev2/BOM_linky-rev2.csv',encoding='utf-8-sig'),delimiter=';'))
smd_refs=[]
# Rotations corrigées d'après l'aperçu 3D de JLCPCB (15/12/2026) : les modèles LCSC
# n'ont pas la même orientation de référence que les empreintes KiCad.
JLC_ROT={'U3':270,'D1':270,'D2':270,'Q1':180,'Q2':180,'Q3':180,'U2':180,'U5':270,'U6':180}
with open(OUT+'/CPL_linky-rev2_JLCPCB.csv','w',newline='') as fh:
    w=csv.writer(fh); w.writerow(["Designator","Mid X","Mid Y","Layer","Rotation"])
    for p in P:
        if not all(pd['kind']=='smd' for pd in G['pads'][p['ref']]) or p['ref'].startswith('TP'): continue
        pads=G['pads'][p['ref']]; mx=sum(q['ax'] for q in pads)/len(pads); my=sum(q['ay'] for q in pads)/len(pads)
        if p['ref'].startswith(('R','C')): mx,my=p['x'],p['y']
        else: mx,my=p['x'],p['y']
        w.writerow([p['ref'],"%.3fmm"%mx,"%.3fmm"%(BH-my),"Top","%d"%JLC_ROT.get(p['ref'],p['rot']%360)]); smd_refs.append(p['ref'])
# Références LCSC vérifiées (décembre 2026)
LCSC={'C1':'C14663','C2':'C28323','C4':'C1779','C5':'C57112','C6':'C14663','D1':'C22466350','D2':'C7502690','D3':'C19077540','Q1':'C8545','Q2':'C7420339','Q3':'C15127','R1':'C23228','R2':'C23162','R3':'C25804','R5':'C22976','R6, R9':'C22935','R6,R9':'C22935','R7':'C7250','R8':'C22935','R10':'C23178','U2':'C16106','U3':'C108051','U5':'C20345924','U6':'C2869734'}
MPN={'C1':'Yageo CC0603KRX7R9BB104 (50 V)','C6':'Yageo CC0603KRX7R9BB104 (50 V)','C2':'Samsung CL21B105KBFNNNE (50 V)','C4':'Samsung CL21A475KAQNNNE (25 V)','C5':'FH 0603B103K500NT','R1':'UNI-ROYAL 0603WAF6800T5E','R2':'UNI-ROYAL 0603WAF4701T5E','R3':'UNI-ROYAL 0603WAF1002T5E','R5':'UNI-ROYAL 0603WAF2004T5E (1 %)','R6,R9':'UNI-ROYAL 0603WAF1004T5E (1 %)','R7':'UNI-ROYAL 0603WAF1005T5E (1 %)','R8':'UNI-ROYAL 0603WAF1004T5E','R10':'UNI-ROYAL 0603WAF4703T5E (1 %)','U3':'Lite-On LTV-814S-TA1-A','U5':'Texas Instruments TLV3012BIDBVR'}
with open(OUT+'/BOM_linky-rev2_JLCPCB.csv','w',newline='') as fh:
    w=csv.writer(fh); w.writerow(["Comment","Designator","Footprint","LCSC Part #","Fabricant / MPN"])
    for row in bom[1:]:
        if not row or row[0].startswith('(hors'): continue
        refs=[r.strip() for r in row[0].split(',') if r.strip() in smd_refs]
        if refs: w.writerow([row[2],",".join(refs),row[3],LCSC.get(",".join(refs),""),MPN.get(",".join(refs),(row[4]+" "+row[5]).strip())])
print("OK", len(R['tracks']),"pistes", len(R['vias']),"vias", "SMD placés:",len(smd_refs))
