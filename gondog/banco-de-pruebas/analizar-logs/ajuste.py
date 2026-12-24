# ajusta ms de GPU por pasada a dibujos, vertices, pixeles y cambios de shader
import re,sys,numpy as np
R=[];N=[];tot=[]
for p in sys.argv[1:]:
    t=open(p,errors='replace').read()
    for b in re.split(r'(?=I frame pacing: frames \d+-\d+: )',t):
        m=re.match(r'I frame pacing: frames (\d+)-',b)
        if not m or int(m[1])<1400: continue
        s=re.search(r'mesh steps of (\d+) mesh draws in batches.*?; (\d+) us in all',b)
        fr=re.match(r'I frame pacing: frames (\d+)-(\d+)',b); nf=int(fr[2])-int(fr[1])+1
        for a,c,d,sp,v,px in re.findall(r'I frame pacing:   ([^\n:]*): ([\d.]+) ms a frame \(\d+%\), ([\d.]+) draws with (\d+) shader pairs, vertex (\d+)k, pixel (\d+)k',b):
            R.append([1,float(d),float(sp),float(v),float(px),float(c)]); N.append(a)
            tot.append((m[1],a,c,d,sp,v,px))
R=np.array(R); big=np.array(['427x240' in n and ('#3' in n or '#9' in n or '#10' in n) for n in N])
for nm,s in (('427x240 #3/#9/#10',big),('sombras',np.array(['depth only' in n for n in N]))):
    X,y=R[s][:,:5],R[s][:,5]; 
    from itertools import product
    # minimos cuadrados no negativos sencillos
    act=list(range(5))
    while True:
        c,*_=np.linalg.lstsq(X[:,act],y,rcond=None)
        if (c>=-1e-9).all(): break
        act.pop(int(np.argmin(c)))
    co=np.zeros(5); co[act]=c; pr=X@co
    print(nm,'n',len(y),'media %.2f ms R2 %.2f'%(y.mean(),1-((y-pr)**2).sum()/((y-y.mean())**2).sum()))
    for k,l in enumerate(('fijo','por dibujo','por par de shaders','por mil vertices','por mil pixeles')): print('   %-20s %.4f ms -> %.2f ms medios'%(l,co[k],co[k]*X[:,k].mean()))
