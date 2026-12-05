"""Port Python du récepteur logiciel de Bastien1307 (soft_rx.c, calibration du retard)
appliqué aux signaux simulés de notre chaîne PC814 → 2N7002 (t3_signal.py)."""
import numpy as np
from t3_signal import simulate, uart_decode
BIT = 1e6/9600

def runs_from(rx, dt):
    idx = np.flatnonzero(np.diff(rx)) + 1
    b = np.concatenate([[0], idx, [len(rx)]])
    runs=[(int(rx[b[i]]), (b[i+1]-b[i])*dt*1e6) for i in range(len(b)-1)]
    # filtre anti-parasites de soft_rx.c : palier < 12 µs fusionné avec ses voisins
    out=[]
    for lvl,d in runs:
        if out and d<12 and len(out)>=1:
            out[-1]=(out[-1][0], out[-1][1]+d); continue
        if out and out[-1][0]==lvl: out[-1]=(lvl,out[-1][1]+d)
        else: out.append((lvl,d))
    return out

def decode(runs, skew):
    out=[]; bi=-1; cur=0; ones=0; perr=0
    def feed(b):
        nonlocal bi,cur,ones,perr
        if bi<0:
            if b==0: bi=0; cur=0; ones=0
            return
        if bi<7: cur|=b<<bi; ones+=b; bi+=1; return
        if bi==7:
            if (ones+b)&1: perr+=1
            bi+=1; return
        if b==1: out.append(cur)
        bi=-1
    for lvl,d in runs:
        if d>3000 and lvl==1:
            for _ in range(12): feed(1)
            continue
        d += skew if lvl else -skew
        n = max(1, min(12, int((d + BIT/2)//BIT)))
        for _ in range(n): feed(lvl)
    return out, perr

def calibrate(runs, smax):
    sc=[]
    for c in range(smax+1):
        ok=tot=0
        for lvl,d in runs[:600]:
            if d>700: continue
            dd = d + (c if lvl else -c); n=round(dd/BIT); tot+=1
            if n>=1 and abs(dd-n*BIT)<=BIT/4: ok+=1
        sc.append(ok/tot if tot else 0)
    best=max(sc); pl=[c for c,s in enumerate(sc) if s+0.005>=best]
    return (pl[0]+pl[-1])//2, best

res={}
print("9600 bauds, R1 1,2 k / R2 10 k (montage actuel), signal 3 et 5 V crête")
print("K(ns) seuil CTR  | UART matériel | logiciel 0–60 µs (retard trouvé) | logiciel 0–100 µs")
tot={'uart':[], 's60':[], 's100':[]}
for vpk in (3.0,5.0):
  for K in (3e-9,6e-9,12e-9):
    for ctr in (0.5,1.0,3.0):
      data,bits,tb,dt,ve = simulate(9600,vpk,ctr,K,10e3,R1=1200,nbytes=150)
      for vth in (1.0,2.5):
        rx=(ve<vth).astype(np.int8)
        hw=uart_decode(ve,vth,tb,dt,len(data))
        ok_hw = sum(a==b for a,b in zip(data,hw))/len(data)
        runs=runs_from(rx,dt)
        r=[]
        for smax in (60,100):
            sk,sc=calibrate(runs,smax); got,_=decode(runs,sk)
            # alignement : on cherche la séquence attendue dans la sortie
            ok=sum(a==b for a,b in zip(data,got))/len(data) if len(got)>=len(data) else sum(a==b for a,b in zip(data,got))/len(data)
            r.append((ok,sk))
        tot['uart'].append(ok_hw); tot['s60'].append(r[0][0]); tot['s100'].append(r[1][0])
        print(f"{vpk:.0f} V {K*1e9:4.0f} {vth:.1f} {ctr:4.0%} |     {ok_hw:5.0%}     |      {r[0][0]:5.0%} ({r[0][1]:3d} µs)       |   {r[1][0]:5.0%} ({r[1][1]:3d} µs)")
for k,v in tot.items(): print(k, f"caractères justes en moyenne {np.mean(v):.1%}, cas parfaits {np.mean([x==1 for x in v]):.0%}")
