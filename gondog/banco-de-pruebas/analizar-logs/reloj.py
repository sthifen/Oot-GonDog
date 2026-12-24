import re,sys,collections
for p in sys.argv[1:]:
    t=open(p,errors='replace').read(); S=collections.OrderedDict(); sh=collections.defaultdict(lambda:[0,0,0,0]); ck='?'
    for b in re.split(r'(?=I frame pacing: frames \d+-\d+: )',t):
        c=re.search(r'clocks now: CPU (\d+) MHz, GPU (\d+)',b)
        m=re.match(r'I frame pacing: frames (\d+)-(\d+): ([\d.]+)',b); g=re.search(r'GPU busy ([\d.]+) ms a frame \(',b)
        if not m or not g or int(m[1])<1400 or float(g[1])<15: continue
        ck='%s/%s'%(c[1],c[2]) if c else ck; k=int(m[2])-int(m[1])+1; s=S.setdefault(ck,[0,0,0,[]]); s[0]+=k;s[1]+=k*float(m[3]);s[2]+=k*float(g[1]);s[3].append(m[1])
        for a,ms,d,v in re.findall(r'I frame pacing:   (1000x1000)[^\n:]*#\d: ([\d.]+) ms a frame \(\d+%\), ([\d.]+) draws with \d+ shader pairs, vertex (\d+)k',b):
            q=sh[ck];q[0]+=float(ms);q[1]+=float(d);q[2]+=int(v)
        sh[ck][3]+='GPU time by pass' in b
    for k,s in S.items():
        q=sh[k];n=max(q[3],1); print(p.split('/')[-2],'CPU/GPU',k,'%d cuadros %.1f ms = %.1f FPS, GPU %.1f | sombras 1000: %.2f ms %.0f dibujos %.0fk vert'%(s[0],s[1]/s[0],1000*s[0]/s[1],s[2]/s[0],q[0]/n,q[1]/n,q[2]/n), s[3][0],'..',s[3][-1])
