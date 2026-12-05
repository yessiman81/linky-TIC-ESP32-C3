import json, math, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, FancyBboxPatch, Polygon
G=json.load(open('geom.json'))
cols={'GND':'#2b6cb0','VCAP':'#c53030','5V_C3':'#dd6b20','3V3':'#d69e2e','I1':'#6b46c1','I2':'#805ad5','A':'#9f7aea','TIC_RX':'#2f855a','VRECT':'#e53e3e'}
fig,(ax,ax2)=plt.subplots(2,1,figsize=(13,12.5),dpi=120,gridspec_kw=dict(height_ratios=[1.35,1]))
ax.set_aspect('equal'); ax.set_xlim(-1,62); ax.set_ylim(31.5,-1.5); ax.set_facecolor('#1d5c36')
ax.add_patch(Rectangle((0,0),58,30,fc='#2a7a49',ec='#ffd84d',lw=1.5,zorder=0))
ax.add_patch(Rectangle((51,0),7,30,fc='none',ec='#ff5c5c',hatch='///',lw=1,zorder=1))
ax.text(54.5,15,'Zone sans cuivre\n(antenne)',color='#ffbcbc',ha='center',va='center',fontsize=8,rotation=90,zorder=9)
ax.add_patch(Rectangle((27.6,6.5),22,17,fc='#111',ec='#bbb',alpha=.85,lw=1,zorder=2))
ax.text(38.6,15,'Supercondensateur 1,5 F / 5,5 V\ncouché (22 × 17 × 8,5 mm)',color='w',ha='center',va='center',fontsize=9,zorder=9)
ax.add_patch(Rectangle((26,2.3),34.3,25.4,fc='none',ec='#7ec8ff',ls='--',lw=1.6,zorder=6))
ax.text(43,1.2,'LOLIN C3 Mini au-dessus (34,3 × 25,4) — antenne →',color='#7ec8ff',ha='center',fontsize=8.5,zorder=9)
ax.text(27.2,15,'USB-C',color='#7ec8ff',rotation=90,ha='center',va='center',fontsize=8,zorder=9)
for r,b in G['crt'].items():
    if r=='C_SC': continue
    ax.add_patch(Rectangle((b[0],b[1]),b[2]-b[0],b[3]-b[1],fc='none',ec='#e8e8e8',lw=.5,zorder=3,alpha=.6))
    ax.text((b[0]+b[2])/2,b[1]-0.15,r,color='w',fontsize=6.5,ha='center',va='bottom',zorder=9)
pos={}
for r,pads in G['pads'].items():
    for p in pads:
        c=cols.get(p['net'],'#cfcfcf' if p['net'] else '#8a8a8a')
        if p['kind']=='npth': ax.add_patch(Circle((p['ax'],p['ay']),1.1,fc='#0b0b0b',ec='#999',zorder=5)); continue
        if p['shape']=='circle' or p['kind']=='tht' and p['shape']!='rect':
            ax.add_patch(Circle((p['ax'],p['ay']),p['aw']/2,fc=c,ec='#f5d27a' if p['kind']=='tht' else 'none',lw=.8,zorder=5))
        else:
            ax.add_patch(Rectangle((p['ax']-p['aw']/2,p['ay']-p['ah']/2),p['aw'],p['ah'],fc=c,ec='#f5d27a' if p['kind']=='tht' else 'none',lw=.8,zorder=5))
        if p['kind']=='tht': ax.add_patch(Circle((p['ax'],p['ay']),p['drill']/2,fc='#111',zorder=6))
        if p['net']: pos.setdefault(p['net'],[]).append((p['ax'],p['ay']))
# chevelu (arbre couvrant minimal par net, sauf GND)
for n,pts in pos.items():
    if n=='GND' or len(pts)<2: continue
    done=[pts[0]]; rest=pts[1:]
    while rest:
        a,b=min(((a,b) for a in done for b in rest),key=lambda t:(t[0][0]-t[1][0])**2+(t[0][1]-t[1][1])**2)
        ax.plot([a[0],b[0]],[a[1],b[1]],color=cols.get(n,'#ddd'),lw=.9,alpha=.9,zorder=7); done.append(b); rest.remove(b)
lbl={(29.3,3.57):'3V3',(44.54,3.57):'A0→ADC',(47.08,3.57):'RST',(29.3,26.43):'5V',(31.84,26.43):'GND',(44.54,26.43):'RX→TIC',(47.08,26.43):'TX'}
for (x,y),t in lbl.items(): ax.text(x,y+(2.3 if y<15 else -2.0),t,color='#7ec8ff',fontsize=7,ha='center',zorder=9)
ax.set_title('Rév. 2 — vue de dessus (cotes en mm, chevelu des liaisons à router ; masse = plans)',fontsize=11)
ax.set_xticks(range(0,59,5)); ax.set_yticks(range(0,31,5)); ax.tick_params(labelsize=7)
# vue de profil
ax2.set_aspect('equal'); ax2.set_xlim(-1,62); ax2.set_ylim(-3,20); ax2.set_facecolor('white')
ax2.add_patch(Rectangle((0,-1.6),58,1.6,fc='#2a7a49'))
ax2.add_patch(Rectangle((0.2,0),8.6,10,fc='#2f8f6a')); ax2.text(4.5,5,'Bornier\n10 mm',ha='center',va='center',fontsize=8,color='w')
for x0,w,h,n in [(9,9,3.5,'opto 3,5'),(18.5,5,1.5,'')]: ax2.add_patch(Rectangle((x0,0),w,h,fc='#333'))
ax2.text(13.5,4.2,'composants ≤ 3,5 mm',ha='center',fontsize=8)
ax2.add_patch(FancyBboxPatch((27.6,0.05),22,8.4,boxstyle='round,pad=0,rounding_size=3',fc='#111',zorder=2)); ax2.text(38.6,4.2,'Supercondensateur couché 8,5 mm',color='w',ha='center',va='center',fontsize=8.5)
ax2.plot([27.6,26.5,26.5],[4.2,4.2,0],color='#aaa',lw=1.5)
ax2.add_patch(Rectangle((28.0,0),20.9,8.5,fc='#888',alpha=.35,zorder=0)); ax2.add_patch(Rectangle((28.0,8.5),20.9,2.5,fc='#555',alpha=.6,zorder=0))
ax2.text(29.0,-2.6,'barrettes (en arrière-plan) : femelle 8,5 mm + plastique mâle 2,5 mm',fontsize=7.5,ha='left')
ax2.add_patch(Rectangle((26,11),34.3,1.0,fc='#1f3f8a')); ax2.text(43,11.5,'C3 Mini',color='w',ha='center',va='center',fontsize=8)
ax2.add_patch(Rectangle((26,12),7.3,3.2,fc='#aaa')); ax2.text(29.6,13.6,'USB-C',fontsize=7,ha='center',va='center')
ax2.add_patch(Rectangle((55.5,12),3.2,1.2,fc='#eee',ec='#777')); ax2.text(57,14.0,'antenne',fontsize=7,ha='center')
ax2.annotate('',xy=(51.5,8.5),xytext=(51.5,11),arrowprops=dict(arrowstyle='<->',color='#c53030'))
ax2.text(52.2,9.5,'2,5 mm de jeu',color='#c53030',fontsize=8.5)
ax2.annotate('',xy=(61,0),xytext=(61,15.2),arrowprops=dict(arrowstyle='<->'))
ax2.text(61.3,7,'≈ 15 mm\n+ 1,6 PCB',fontsize=8)
ax2.add_patch(Rectangle((-0.5,15.6),27,3.2,fc='#cfe8ff',alpha=.6)); ax2.text(12.5,17.2,'fiche USB-C (≈ 11–16 mm) : passe au-dessus du bornier (10 mm)',fontsize=7.5,ha='center')
ax2.set_title('Vue de profil — supercondensateur sur le dessus, sous la C3 Mini',fontsize=11); ax2.set_yticks([0,5,10,15]); ax2.tick_params(labelsize=7)
fig.tight_layout(); fig.savefig('linky-rev2-apercu.png')
