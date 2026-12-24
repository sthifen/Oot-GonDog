import re,sys,collections,os
X=os.path.expanduser('~/Apps/Ounce2NX/oot-fork/extract/shaders.tsv'); nm={}
for l in open(X,errors='replace'):
    p=l.rstrip('\n').split('\t'); nm.setdefault(p[0],(p[6] if len(p)>6 else '')[-70:])
t=open(sys.argv[1],errors='replace').read()
W=collections.Counter();P=collections.Counter();R=collections.Counter();solo=collections.defaultdict(list);n=0
for b in re.split(r'(?=I frame pacing: frames \d+-\d+: )',t):
    m=re.match(r'I frame pacing: frames (\d+)-(\d+): ([\d.]+)',b)
    if not m or int(m[1])<1400: continue
    g=re.search(r'GPU busy ([\d.]+) ms a frame \(',b)
    if not g or float(g[1])<20: continue
    n+=1; nf=int(m[2])-int(m[1])+1
    s=re.search(r'mesh steps of (\d+) mesh draws in batches, GPU us a draw: [\d.]+ \(tasks ([\d.]+), mesh ([\d.]+), checks ([\d.]+), primitives ([\d.]+)\); (\d+) us in all',b)
    v=[int(s[1])/nf*float(s[i])/1000 for i in (2,3,4,5)] if s else [0]*4
    gr=re.search(r'mesh workgroups of \d+ mesh draws in batches: (\d+) launched',b)
    q=re.search(r'recorded|replay of the game.s submits a frame: frames shown [\d.]+ submits, ([\d.]+) ms',b)
    ps=re.findall(r'I frame pacing:   ([^\n:]*): ([\d.]+) ms a frame \(\d+%\), ([\d.]+) draws with',b)
    print(m[1],'cuadro %s GPU %s CPU-replay %s | mesh: tarea %.1f malla %.1f rev %.1f prim %.1f grupos %d |'%(m[3],g[1],q and q[1],*v,int(gr[1])/nf if gr else 0),' '.join(a.split(' ')[0]+(a[a.rfind('#'):] if '#' in a else '')+'='+c for a,c,d in ps[:7]))
    for k,c in re.findall(r'(\w{16}) (\d+) in \d+',b): W[k]+=int(c)
    for k,a,c,u,gg in re.findall(r'mesh step of (\w{16}) alone in its batch: (\d+) us a frame, (\d+) draws of (\d+) us and (\d+) mesh',b): solo[k].append((int(c),int(u),int(gg)))
    for a,c,d in ps: P[a]+=float(c)
print('grupos/cuadro por shader'); 
for k,c in W.most_common(22):
    s=solo.get(k,[]); d=sum(x[0] for x in s); print('  %5.0f %s %s %s'%(c/n,k,'%.1f us/grupo'%(sum(x[0]*x[1] for x in s)/max(1,sum(x[0]*x[2] for x in s))) if d else '',nm.get(k,'')))
print('pasadas'); 
for k,c in P.most_common(14): print('  %.2f ms'%(c/n),k)
