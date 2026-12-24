import sys,re
def load(p):
    d={};s=''
    for l in open(p,encoding='utf-8',errors='replace'):
        l=l.strip()
        if not l or l[0] in '#;': continue
        if l[0]=='[': s=l;continue
        k,_,v=l.partition('=')
        d.setdefault((s,k.strip()),[]).append(re.sub(r'\s+[#;].*','',v).strip())
    return d
a,b=load(sys.argv[1]),load(sys.argv[2])
for k in sorted(set(a)|set(b)):
    if a.get(k)!=b.get(k): print(k[0],k[1][:110],'| NUESTRO:',str(a.get(k))[:170],'| OTRO:',str(b.get(k))[:170])
