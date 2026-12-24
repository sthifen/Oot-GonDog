import re,sys,collections
for p in sys.argv[1:]:
    t=open(p,errors='replace').read()
    F=collections.defaultdict(str)
    for l in t.split('\n'):
        m=re.match(r'I frame pacing: frame (\d+)( took|:| ended)',l)
        if m: cur=int(m[1]);F[cur]+=l+'\n'
        elif l.startswith('I frame pacing:   ') and F: F[cur]+=l[17:]+'\n'
    def g(r,s,d=0):
        m=re.search(r,s);return float(m[1]) if m else d
    rows=[]
    for k,s in F.items():
        ms=g(r'took (\d+) ms: GPU',s)
        if not ms or k<1400: continue
        rows.append(dict(f=k,ms=ms,gpu=g(r'GPU busy ([\d.]+) kticks',s)/19.2*0+g(r'GPU busy ([\d.]+) kticks',s),svc=g(r'service thread (\d+) ms',s),most=(re.search(r'most in ([^(]+)\(',s) or [0,'?'])[1].strip(),mostms=g(r'most in [^(]+\((\d+) ms',s),blk=g(r'making \d+ GPU blocks took (\d+)',s),sh=g(r'shader loads took (\d+)',s),rest=g(r'chunks restored \(the game paused (\d+)',s),card=g(r'card reads took (\d+)',s),romfs=g(r'RomFS reads took (\d+)',s),pause=g(r'reclaim pauses (\d+) ms',s),star=g(r'(\d+) starvation',s),urg=g(r'(\d+) urgent',s),head=g(r'GPU maps waited (\d+)',s),n=g(r'waits no service call shows: (\d+)',s)))
    print(p,len(rows),'tirones >=100ms detallados, ms total',sum(r['ms'] for r in rows))
    for k in ('svc','blk','sh','rest','card','romfs','pause','head','star','urg','n'): print('  %-6s total %7d  en %d tirones >30'%(k,sum(r[k] for r in rows),sum(r[k]>30 for r in rows)))
    c=collections.Counter();
    for r in rows:c[r['most']]+=r['mostms']
    print('  servicio:',c.most_common(8))
    for r in sorted(rows,key=lambda r:-r['ms'])[:22]: print('  ',' '.join('%s=%s'%(a,b if isinstance(b,str) else int(b)) for a,b in r.items()))
