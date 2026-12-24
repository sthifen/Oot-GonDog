import re,sys,collections,os
X=os.path.expanduser('~/Apps/Ounce2NX/oot-fork/extract/shaders.tsv'); nm={}
for l in open(X,errors='replace'):
    p=l.rstrip('\n').split('\t'); nm.setdefault(p[0],(p[6] if len(p)>6 else '').split('/')[-1].replace('.Product.110.product.Nin_Ounce_NVN2.bfsha.zs#BNSH','').replace('.Nin_Ounce_NVN2.release.sarc.zs',''))
t=open(sys.argv[1],errors='replace').read(); w=re.split(r'(?=I frame pacing: frames \d+-\d+: )',t)
S=collections.defaultdict(lambda:[0,0,0,0,0,0]); n=0; tot=0
for b in w:
    m=re.match(r'I frame pacing: frames (\d+)-(\d+): ([\d.]+)',b)
    if not m or int(m[1])<1400 or 'GPU time by draw (' not in b: continue
    g=re.search(r'GPU busy ([\d.]+) ms a frame in them',b)
    if not g or float(g[1])<20: continue
    n+=1; tot+=float(g[1]); seen=set()
    for r in re.finditer(r'I frame pacing:   ([^\n]*?)(#\d+)?: (vs|mesh) (\w{16}) ps (\w{16}): ([\d.]+) ms a frame \(\d+%\), ([\d.]+) draws \(([\d.]+) behind a wait: ([\d.]+) ms\), (\d+) vertices, (\d+) pixels',b):
        k=(r[1].strip()[:34].replace('..',' ').split(' ')[0]+(' sombra' if 'depth only' in r[1] else ' '+(r[2] or '')),r[3],r[4],r[5]); s=S[k]
        s[0]+=float(r[6]); s[1]+=int(r[11]); s[2]+=float(r[7]); s[3]=max(s[3],int(r[11])); s[4]=max(s[4],float(r[6])); s[5]+=1
print('tramos',n,'GPU media %.1f'%(tot/n))
for k,s in sorted(S.items(),key=lambda x:-x[1][0])[:int(sys.argv[2])]:
    print('%.2f ms (max %.1f) px %d (max %d) draws %.0f en %d | %s %s %s %s | %s'%(s[0]/n,s[4],s[1]/n,s[3],s[2]/n,s[5],*k,nm.get(k[2],'')[:34]))
print('con <1500 px: %.1f ms'%(sum(s[0] for s in S.values() if s[1]/n<1500)/n), ' listado %.1f'%(sum(s[0] for s in S.values())/n))
