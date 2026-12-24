import re,sys
rows=[];cur=None;free=clk=pk=''
for l in open(sys.argv[1],errors='replace'):
    m=re.search(r'frames (\d+)-(\d+): ([\d.]+) ms between',l)
    if m: cur=dict(a=m[1],b=m[2],ms=float(m[3]),free=free,clk=clk,gpu='',sd='',pack=pk);rows.append(cur)
    m=re.search(r'memory reclaim: (\d+) MiB free,',l); free=m[1] if m else free
    m=re.search(r'CPU (\d+) MHz, GPU (\d+)',l); clk=m[1]+'/'+m[2] if m else clk
    m=re.search(r'memory packing: (\d+) MiB packed now',l); pk=m[1] if m else pk
    if cur:
        m=re.search(r'GPU busy ([\d.]+) ms a frame \(',l)
        if m and not cur['gpu']: cur['gpu']=m[1]
        m=re.search(r'card reads ([\d.]+) \(',l)
        if m and not cur['sd']: cur['sd']=m[1]
for r in rows: print('%6s-%-6s %5.1f FPS  GPU %5s  SD %5s  libre %4s  comp %5s  %s'%(r['a'],r['b'],1000/r['ms'],r['gpu'],r['sd'],r['free'],r['pack'],r['clk']))
