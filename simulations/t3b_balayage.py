from t3_signal import *
import json
out=[]
print("9600 bauds — part des cas décodés sans erreur (K 3/6/12 ns × seuil Q1 1,0/2,5 V)")
print("R1     R2    | crête |  PC814 (CTR 20–300 %) | PC814A (CTR 50–150 %)")
for R1 in (1200, 680):
  for R2 in (10e3, 4.7e3, 3.3e3):
    for vpk in (2.0, 3.0, 5.0):
      ok_all=[]; ok_a=[]
      for ctr in (0.2,0.5,1.0,1.5,3.0):
        for K in (3e-9,6e-9,12e-9):
          data,bits,tb,dt,ve=simulate(9600,vpk,ctr,K,R2,R1=R1,nbytes=40)
          for vth in (1.0,2.5):
            got=uart_decode(ve,vth,tb,dt,len(data)); good=all(a==b for a,b in zip(data,got)) and len(got)==len(data)
            ok_all.append(good)
            if 0.5<=ctr<=1.5: ok_a.append(good)
            out.append(dict(R1=R1,R2=R2,vpk=vpk,ctr=ctr,K=K,vth=vth,ok=good))
      print(f"{R1:4d}  {R2/1e3:4.1f}k |  {vpk:.0f} V  |        {sum(ok_all)/len(ok_all):4.0%}           |      {sum(ok_a)/len(ok_a):4.0%}")
json.dump(out,open('r3b.json','w'))
