import re, json, sys
def parse(t):
    toks=re.findall(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()]+',t); i=0
    def rd():
        nonlocal i
        tk=toks[i]; i+=1
        if tk=='(':
            l=[]
            while toks[i]!=')': l.append(rd())
            i+=1; return l
        return tk
    r=rd(); assert i==len(toks),(i,len(toks)); return r
for fn in ['linky-rev2/linky-rev2.kicad_sch','linky-rev2/linky-rev2.kicad_pcb']:
    tree=parse(open(fn).read()); print(fn,'OK',tree[0],len(tree))
sch=parse(open('linky-rev2/linky-rev2.kicad_sch').read())
# netlist depuis le schéma : extrémités de fils + labels + broches
libs={x[1].strip('"'):x for x in sch if isinstance(x,list) and x[0]=='lib_symbols' for x in x[1:]}
def find(l,key): return [x for x in l if isinstance(x,list) and x and x[0]==key]
pins={}
for s in find(sch,'symbol'):
    lid=find(s,'lib_id')[0][1].strip('"'); at=find(s,'at')[0]; X,Y=float(at[1]),float(at[2])
    ref=[p[2].strip('"') for p in find(s,'property') if p[1]=='"Reference"'][0]
    L=libs[lid]
    for sub in find(L,'symbol'):
        for p in find(sub,'pin'):
            a=find(p,'at')[0]; num=find(p,'number')[0][1].strip('"')
            pins[(round(X+float(a[1]),3),round(Y-float(a[2]),3))]=(ref,num)
wires=[(tuple(round(float(v),3) for v in w[1][1][1:3]),tuple(round(float(v),3) for v in w[1][2][1:3])) for w in find(sch,'wire')]
labels={(round(float(l[2][1]),3),round(float(l[2][2]),3)):l[1].strip('"') for l in find(sch,'label')}
nc={(round(float(n[1][1]),3),round(float(n[1][2]),3)) for n in find(sch,'no_connect')}
net={}
for a,b in wires:
    pa,lb=(a,b) if a in pins else (b,a)
    assert pa in pins and lb in labels,(a,b)
    net[pins[pa]]=labels[lb]
comps=json.load(open('comps.json'))
err=0
for c in comps:
    for num,n in c['nets'].items():
        if net.get((c['ref'],num))!=n: print('MISMATCH',c['ref'],num,n,net.get((c['ref'],num))); err+=1
print('pins total',len(pins),'connectés',len(net),'NC',len(nc),'erreurs',err)
unconn=[v for k,v in pins.items() if k not in nc and v not in net]
print('broches sans connexion ni NC:',unconn)
# chevauchement de positions de broches
print('positions broches uniques', len(pins))
