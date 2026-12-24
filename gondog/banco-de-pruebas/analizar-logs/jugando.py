# media solo de tramos jugados (GPU >= 20 ms): el menu/pausa queda fuera
import re,sys
for p in sys.argv[1:]:
    t=open(p,errors='replace').read(); n=ms=g0=0; C=[0]*7
    for b in re.split(r'(?=I frame pacing: frames \d+-\d+: )',t):
        m=re.match(r'I frame pacing: frames (\d+)-(\d+): ([\d.]+) ms.*?under 20 ms (\d+), 20-34 (\d+), 34-50 (\d+), 50-67 (\d+), 67-100 (\d+), 100-200 (\d+), 200 or more (\d+)',b)
        g=re.search(r'GPU busy ([\d.]+) ms a frame',b)
        if not m or not g or int(m[1])<1400 or float(g[1])<20: continue
        k=int(m[2])-int(m[1])+1; n+=k; ms+=k*float(m[3]); g0+=k*float(g[1]); C=[x+int(y) for x,y in zip(C,m.groups()[3:])]
    print(p.split('/')[-2],'cuadros',n,'%.1f ms = %.1f FPS, GPU %.1f ms |'%(ms/n,1000*n/ms,g0/n),' '.join('%s %.1f%%'%(l,100*x/sum(C)) for l,x in zip(('<20','20-34','34-50','50-67','67-100','100-200','200+'),C)))
