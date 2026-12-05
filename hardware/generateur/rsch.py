import re, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle
exec(open('check.py').read().split("for fn in")[0])
sch=parse(open('linky-rev2/linky-rev2.kicad_sch').read())
def find(l,key): return [x for x in l if isinstance(x,list) and x and x[0]==key]
libs={x[1].strip('"'):x for x in find(sch,'lib_symbols')[0][1:]}
fig,ax=plt.subplots(figsize=(21,15),dpi=100); ax.set_xlim(0,420); ax.set_ylim(297,0); ax.set_aspect('equal'); ax.axis('off')
ax.add_patch(Rectangle((5,5),410,287,fill=False,ec='#900',lw=1))
for s in find(sch,'symbol'):
    lid=find(s,'lib_id')[0][1].strip('"'); at=find(s,'at')[0]; X,Y=float(at[1]),float(at[2]); L=libs[lid]
    for sub in find(L,'symbol'):
        for r in find(sub,'rectangle'):
            x1,y1=float(r[1][1]),float(r[1][2]); x2,y2=float(r[2][1]),float(r[2][2])
            ax.add_patch(Rectangle((X+x1,Y-y1),x2-x1,y1-y2,fc='#fffbe6',ec='#900',lw=1.2))
        hide=any(isinstance(t,list) and t[0]=='pin_names' and 'hide' in t for t in L)
        for p in find(sub,'pin'):
            a=find(p,'at')[0]; px,py,an=float(a[1]),float(a[2]),int(a[3]); nm=find(p,'name')[0][1].strip('"')
            dx,dy={0:(2.54,0),180:(-2.54,0),90:(0,2.54),270:(0,-2.54)}[an]
            ax.plot([X+px,X+px+dx],[Y-py,Y-py-dy],color='#900',lw=1)
            if not hide and nm!='~':
                tx,ty=X+px+dx*1.25,Y-py-dy*1.25
                ax.text(tx,ty,nm,fontsize=6,ha={0:'left',180:'right',90:'center',270:'center'}[an],va='center',color='#036')
    for p in find(s,'property'):
        if any(isinstance(t,list) and t[0]=='effects' and any(isinstance(u,list) and u[0]=='hide' for u in t) for t in p): continue
        a=find(p,'at')[0]; ax.text(float(a[1]),float(a[2]),p[2].strip('"'),fontsize=7,color='#066' if p[1]=='"Reference"' else '#333',va='bottom' if p[1]=='"Reference"' else 'top')
for w in find(sch,'wire'):
    (x1,y1),(x2,y2)=[(float(q[1]),float(q[2])) for q in w[1][1:3]]; ax.plot([x1,x2],[y1,y2],color='#080',lw=1.2)
for l in find(sch,'label'):
    x,y,a=float(l[2][1]),float(l[2][2]),int(l[2][3]); t=l[1].strip('"')
    ax.text(x,y,t,fontsize=6.5,color='#000',rotation={0:0,180:0,90:90,270:90}[a],ha={0:'left',180:'right',90:'center',270:'center'}[a],va={0:'center',180:'center',90:'bottom',270:'top'}[a])
for n in find(sch,'no_connect'):
    x,y=float(n[1][1]),float(n[1][2]); ax.plot([x-1,x+1],[y-1,y+1],'b',lw=1); ax.plot([x-1,x+1],[y+1,y-1],'b',lw=1)
for t in find(sch,'text'):
    a=find(t,'at')[0]; e=find(t,'effects')[0]; sz=float(find(e,'font')[0][1][1]); ax.text(float(a[1]),float(a[2]),t[1].strip('"'),fontsize=sz*4.2,va='bottom',weight='bold' if sz>1.6 else 'normal',color='#036')
fig.tight_layout(); fig.savefig('linky-rev2/linky-rev2-schema-apercu.png')
