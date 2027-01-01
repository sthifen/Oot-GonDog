"""Ounce2NX: what only the end of a pixel shader needs is computed after its light loop, not before.

Some 50 values of Zelda's pixel shaders are worked out, then sit in registers through the whole light loop, and are read
only after it. Which of them to compute later is a minimum cut (a value that crosses costs a register, one computed
again costs its instructions, a texture read twice is never worth it).

sink(glsl, dup) -> (glsl, what moved) or (glsl, 0); same(a, b): an independent proof that the loop, the outputs and the
discards of both texts read the same values. Always check with it.
"""
import collections
import hashlib
import re

ID = re.compile(r'\btemp_\d+\b')
INF = 10**9
def bloque(L,i):
    """linea i = '{' : devuelve la de su cierre, por sangria"""
    s=L[i][:len(L[i])-1]; j=i+1
    while L[j]!=s+'}': j+=1
    return j
def unid(L,a,e):
    U=[]; i=a
    while i<e:
        s=L[i].strip()
        if not s or s.startswith('//'): i+=1; continue
        if L[i+1].strip()=='{':
            j=bloque(L,i+1)
            while j+1<e and L[j+1].strip().startswith('else') and L[j+2].strip()=='{': j=bloque(L,j+2)
            if s=='do': j+=1
            U.append((i,j+1)); i=j+1
        else: U.append((i,i+1)); i+=1
    return U
def dinic(n,E,s,t):
    G=[[] for _ in range(n)]
    for a,b,c in E: G[a].append([b,c,len(G[b])]); G[b].append([a,0,len(G[a])-1])
    while True:
        N=[-1]*n; N[s]=0; Q=[s]
        for a in Q:
            for b,c,_ in G[a]:
                if c>0 and N[b]<0: N[b]=N[a]+1; Q.append(b)
        if N[t]<0: return {i for i in range(n) if N[i]>=0}
        it=[0]*n
        while True:   # un camino por vez, sin recursion
            P=[]; a=s
            while a!=t:
                while it[a]<len(G[a]):
                    b,c,r=G[a][it[a]]
                    if c>0 and N[b]==N[a]+1: break
                    it[a]+=1
                if it[a]==len(G[a]):
                    if not P: break
                    a,k=P.pop(); it[a]+=1; continue
                P.append((a,it[a])); a=G[a][it[a]][0]
            if a!=t: break
            f=min(G[x][k][1] for x,k in P)
            for x,k in P: g=G[x][k]; g[1]-=f; G[g[0]][g[2]][1]+=f
def sink(t,dup=6,tex=300,fijo=2):
    L=t.split('\n'); m0=next(i for i,l in enumerate(L) if l=='void main()'); a=m0+2
    while re.match(r'    (precise |int |bool |uint |float |[iub]?vec)',L[a]) or not L[a].strip(): a+=1
    e=max(i for i,l in enumerate(L) if l=='}'); U=unid(L,a,e)
    TX=['\n'.join(L[x:y]) for x,y in U]; lu=[n for n,x in enumerate(TX) if re.search(r'& 1\) != 0',x) and re.search(r'\n\s*do\n|^\s*do\n',x)]
    if len(lu)!=1: return t,0
    q=lu[0]; ty=dict((b,a_) for a_,b in re.findall(r'^    (?:precise )?(\w+) (temp_\d+);$',t,re.M)); an={'vec2':2,'vec3':3,'vec4':4,'ivec2':2,'ivec3':3,'ivec4':4,'uvec2':2,'uvec4':4}
    DE=[set(re.findall(r'^\s*(temp_\d+) = ',x,re.M)) for x in TX]; US=[set(ID.findall(re.sub(r'(?m)^\s*temp_\d+ = ','',x))) for x in TX]
    # lineas que no son 'temp = ...' ni estructura: con efecto
    EF=[any(not re.match(r'\s*(temp_\d+ = |if \(|else|[{}]|$|//)',l) for l in x.split('\n')) for x in TX]
    for n,x in enumerate(TX):
        if re.search(r'\b(imageStore|imageAtomic|atomic|discard|return|local_memory|undef_side|barrier)',x): EF[n]=True
    W=DE[q]|{v for v in ID.findall(TX[q]) if 0}
    defs=collections.defaultdict(list)
    for n in range(q):
        for v in DE[n]: defs[v].append(n)
    # todo lo escrito dentro de un if debe tener valor antes: si una unidad con if escribe v, tambien lee la v anterior
    PARC=[set() if U[n][1]-U[n][0]==1 else DE[n] for n in range(q)]
    malo=[EF[n] or bool((DE[n]|US[n])&W) for n in range(q)]
    # una variable que se lee antes de su ultima escritura: version intermedia
    need=set()
    for n in range(q+1,len(U)): need|={v for v in US[n]|(DE[n] if U[n][1]-U[n][0]>1 else set()) if v in defs}
    need-=W; cruza0={v for v in US[q] if v in defs}|{v for v in W if v in defs}
    # lo que hace falta antes o dentro: para saber que seria trabajo repetido
    viv=set(US[q]|W); usado=[False]*q
    for n in range(q-1,-1,-1):
        if EF[n] or DE[n]&viv: usado[n]=True; viv|=US[n]
    vs=sorted(defs); iv={v:i for i,v in enumerate(vs)}; nv=len(vs); R_=lambda v:2+iv[v]; V_=lambda v:2+nv+iv[v]; X_=lambda n:2+2*nv+n; E=[]
    for v in vs:
        w=0 if v in cruza0 else 100*an.get(ty.get(v,''),1)
        E.append((R_(v),V_(v),w))
        for n in defs[v]: E.append((V_(v),X_(n),INF))
    for v in need: E.append((0,R_(v),INF))
    for n in range(q):
        ins=sum(len(re.findall(r' [*+\-/&|^<>=?]+ |\w+\(',l))+1 for l in TX[n].split('\n')); cuesta=len(re.findall(r'\btexture\w*\(',TX[n]))*tex+len(re.findall(r'fp_s\d+\.data',TX[n]))*tex
        E.append((X_(n),1,INF if malo[n] else (ins*dup+cuesta if usado[n] else fijo)))
        for v in US[n]|PARC[n]:
            if v not in defs: continue
            if v in DE[n] and v not in US[n] and min(defs[v])==n and U[n][1]-U[n][0]>1: 
                continue  # la escribe entera el if (se supone; se comprueba abajo)
            pos=[m for m in defs[v] if m>n or (m==n)]
            E.append((X_(n),V_(v) if pos else R_(v),INF))
    S=dinic(2+2*nv+q,E,0,1); mv=[n for n in range(q) if X_(n) in S]
    if not mv: return t,0
    quita={n for n in mv if not usado[n]}
    # una que no se repite pero algo de arriba que se queda la lee: se queda tambien arriba (repetida)
    viv=set(US[q]|W); sale=set(mv)
    for n in range(q-1,-1,-1):
        if n in quita and not DE[n]&viv: continue
        quita.discard(n); viv|=US[n]
    # las que cruzan y se calculan arriba deben seguir arriba
    cr={v for v in vs if R_(v) in S and V_(v) not in S}
    viv=set(US[q]|W)|cr|{v for n in mv for v in US[n] if v in defs and V_(v) not in S}; arriba=set()
    for n in range(q-1,-1,-1):
        if EF[n] or DE[n]&viv: arriba.add(n); viv|=US[n]|PARC[n]
    out=L[:a]
    for n in range(q):
        if n in arriba or n not in mv: out+=L[U[n][0]:U[n][1]]
    out+=L[U[q][0]:U[q][1]]+['    // Ounce2NX: only the end needs what follows']
    for n in mv: out+=L[U[n][0]:U[n][1]]
    return '\n'.join(out+L[U[q][1]:]),(len(mv),sum(n in arriba for n in mv),len(cr-cruza0))
def firma(t):
    L=t.split('\n'); m0=next(i for i,l in enumerate(L) if l=='void main()'); a=m0+2
    while re.match(r'    (precise |int |bool |uint |float |[iub]?vec)',L[a]) or not L[a].strip(): a+=1
    e=max(i for i,l in enumerate(L) if l=='}'); V={}; F=[]; H=lambda x:hashlib.sha1(repr(x).encode()).hexdigest()
    for x,y in unid(L,a,e):
        tx='\n'.join(L[x:y]); de=sorted(set(re.findall(r'^\s*(temp_\d+) = ',tx,re.M))); us=set(ID.findall(re.sub(r'(?m)^\s*temp_\d+ = ','',tx)))
        if y-x>1: us|=set(de)     # un if puede dejar la version anterior: cuenta como lectura
        h=H((tx,sorted((v,V.get(v,'nada')) for v in us)))
        if any(not re.match(r'\s*(temp_\d+ = |if \(|else|[{}]|$|//)',l) for l in tx.split('\n')): F.append(h)
        for v in de: V[v]=H((h,v))
    return L[:a],F
def same(s,u):
    a,b=firma(s),firma(u); return a[0]==b[0] and a[1]==b[1]
