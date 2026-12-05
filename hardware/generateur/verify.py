import json, math, itertools, sys
sys.argv=['x']; exec(open('router.py').read().split("order = sys.argv")[0])
R=json.load(open('result.json')); tracks[:]=R['tracks']; vias[:]=R['vias']
objs=[dict(p,t='pad') for p in pads]+[dict(t,t='seg',layers=(t['layer'],)) for t in tracks]+[dict(v,t='via',layers=(0,1)) for v in vias]
def segd(p,a,b):
    vx,vy=b[0]-a[0],b[1]-a[1]; L2=vx*vx+vy*vy
    t=0 if L2==0 else max(0,min(1,((p[0]-a[0])*vx+(p[1]-a[1])*vy)/L2))
    return math.hypot(p[0]-a[0]-t*vx,p[1]-a[1]-t*vy)
def segseg(a,b,c,d):
    return min(segd(a,c,d),segd(b,c,d),segd(c,a,b),segd(d,a,b))
def core(o):  # (type, geometry, radius)
    if o['t']=='seg': return ('s',((o['x1'],o['y1']),(o['x2'],o['y2'])),o['w']/2)
    if o['t']=='via': return ('s',((o['x'],o['y']),(o['x'],o['y'])),VIA_D/2)
    if o['circ']: return ('s',((o['x'],o['y']),(o['x'],o['y'])),o['r'])
    return ('r',o,0)
import numpy as np
def dist(o1,o2):
    c1,c2=core(o1),core(o2)
    if c1[0]=='r' and c2[0]=='r':
        dx=max(abs(o1['x']-o2['x'])-(o1['w']+o2['w'])/2,0); dy=max(abs(o1['y']-o2['y'])-(o1['h']+o2['h'])/2,0); return math.hypot(dx,dy)
    if c1[0]=='r': c1,c2,o1,o2=c2,c1,o2,o1
    if c2[0]=='r':
        # distance segment-rectangle par échantillonnage du segment
        (a,b),r=c1[1],c1[2]; best=9
        for k in range(41):
            t=k/40; x=a[0]+(b[0]-a[0])*t; y=a[1]+(b[1]-a[1])*t
            dx=max(abs(x-o2['x'])-o2['w']/2,0); dy=max(abs(y-o2['y'])-o2['h']/2,0); best=min(best,math.hypot(dx,dy))
        return best-r
    return segseg(*c1[1],*c2[1])-c1[2]-c2[2]
viol=[]
for o1,o2 in itertools.combinations(objs,2):
    if not set(o1['layers'])&set(o2['layers']): continue
    if o1.get('net') and o1.get('net')==o2.get('net'): continue
    if o1['t']=='pad' and o2['t']=='pad': continue   # pads entre eux : géométrie des empreintes
    d=dist(o1,o2)
    if d<CLR-0.01: viol.append((round(d,3),o1.get('ref',o1.get('net')),o2.get('ref',o2.get('net')),o1['t'],o2['t']))
print('violations isolement:',len(viol)); [print(v) for v in viol[:20]]
# connectivité
parent=list(range(len(objs)))
def find(a):
    while parent[a]!=a: parent[a]=parent[parent[a]]; a=parent[a]
    return a
for i,j in itertools.combinations(range(len(objs)),2):
    a,b=objs[i],objs[j]
    if not a.get('net') or a.get('net')!=b.get('net') or not set(a['layers'])&set(b['layers']): continue
    if dist(a,b)<=0.001: parent[find(i)]=find(j)
bad=[]
for n in sorted({p['net'] for p in pads if p['net']}):
    roots={find(i) for i,o in enumerate(objs) if o['t']=='pad' and o['net']==n}
    if len(roots)>1: bad.append((n,len(roots)))
print('nets non connexes:',bad)
# bords / zone antenne
for t in tracks:
    for x,y in ((t['x1'],t['y1']),(t['x2'],t['y2'])):
        if x>KEEP_X or x<EDGE or y<EDGE or x>BW-EDGE or y>BH-EDGE: print('bord',t)
print('longueur totale %.0f mm'%sum(math.hypot(t['x2']-t['x1'],t['y2']-t['y1']) for t in tracks))
