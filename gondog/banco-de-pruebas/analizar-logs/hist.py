import re,sys
for p in sys.argv[1:]:
    t=open(p,errors='replace').read(); C=[0]*7; n=0;ms=0
    for a,b,m,r in re.findall(r'frame pacing: frames (\d+)-(\d+): ([\d.]+) ms between presents on average; ([^\n]*)',t):
        if int(a)<1400: continue
        c=[int(x) for x in re.findall(r' (\d+)(?:,|$|;)',' '+r)]
        c=[int(x) for x in re.match(r'under 20 ms (\d+), 20-34 (\d+), 34-50 (\d+), 50-67 (\d+), 67-100 (\d+), 100-200 (\d+), 200 or more (\d+)',r).groups()]
        C=[x+y for x,y in zip(C,c)]; k=int(b)-int(a)+1; n+=k; ms+=k*float(m)
    print(p.split('/')[-2],t[34:60].split('\n')[0],'cuadros',n,'media %.1f ms = %.1f FPS |'%(ms/max(n,1),1000*n/max(ms,1)),' '.join('%s %.1f%%'%(l,100*x/max(sum(C),1)) for l,x in zip(('<20','20-34','34-50','50-67','67-100','100-200','200+'),C)))
