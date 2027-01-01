"""Ounce2NX: values a loop of a translated shader carries around for nothing.

A light loop of Zelda's pixel shaders carries some 33 values from one light to the next, and 25 of them are read only
where the light does not count, or are written again before they are read: the translation joins every path, so the
compiler has to keep them. They hold a register each through the whole loop, and the registers of a shader say how many
of its threads run at once (128 -> 96 is a fourth more).

clear(glsl) -> (glsl, n): the head of each such loop gets a zero in place of each value it can prove dead. The proof
walks the loop's body path by path, with the value of its flags (the light counts, a branch to come was chosen, a
condition tested again), and marks all that depends on the value carried in: dead is what never reaches a value read
outside, a sum that is kept, or a decision. After the loop it goes on to the colour. What it does not understand it
leaves alone: the text comes back as it was.
"""
import collections
import re

def bloque(L,i):
    """linea i = '{' : devuelve la de su cierre, por sangria"""
    s=L[i][:len(L[i])-1]; j=i+1
    while L[j]!=s+'}': j+=1
    return j
ID = re.compile(r'\btemp_\d+\b')
def arbol(L,i,e):
    """lista de ('=',v,expr) / ('if',cond,[..],[..]) / ('do',..) ; None si aparece otra cosa"""
    out=[]
    while i<e:
        l=L[i].strip()
        if not l or l.startswith('//'): i+=1; continue
        m=re.fullmatch(r'(temp_\d+) = (.+);',l)
        if m: out.append(('=',m[1],m[2],i)); i+=1; continue
        m=re.fullmatch(r'(else )?if \((.+)\)',l)
        if m and not m[1]:
            j=bloque(L,i+1); a=arbol(L,i+2,j); b=[]; k=j+1
            if k<e and L[k].strip()=='else': q=bloque(L,k+1); b=arbol(L,k+2,q); k=q+1
            elif k<e and L[k].strip().startswith('else if ('):
                z=L[k].index('else if'); q=bloque(L,k+1); LL=L[:k]+[L[k][:z]+L[k][z+5:]]+L[k+1:]; fin=q
                while fin+1<e and L[fin+1].strip().startswith('else'): fin=bloque(L,fin+2)
                b=arbol(LL,k,fin+1); k=fin+1
            out.append(('if',m[2],a,b,i,k-1)); i=k; continue
        if l=='break;': i+=1; continue
        raise ValueError(l[:60])
    return out
def bucles(t):
    L=t.split('\n'); R_=[]
    for i,l in enumerate(L):
        if l.strip()!='do': continue
        e=bloque(L,i+1); w=L[e+1].strip(); g=re.fullmatch(r'while \((.*)\);',w)
        if g: R_.append((i,e,g[1]))
    return L,R_
ATO_=re.compile(r'(?:floatBitsTo\w+\()?temp_\d+\)? (?:!=|==|<=|>=|<|>) (?:[\w.]+(?:\(temp_\d+\))?)')
def valor(co,d):
    at=[]
    def at_(m): at.append(m[0]); return ' x%d '%(len(at)-1)
    w=ATO_.sub(at_,co)
    def va(m):
        if d.get(m[0],'?')!='?': return ' %s '%('True' if d[m[0]]=='true' else 'False')
        if m[0] not in at: at.append(m[0])
        return ' x%d '%at.index(m[0])
    w=ID.sub(va,w).replace('!',' not ').replace('&&',' and ').replace('||',' or ').replace('false','False').replace('true','True')
    if re.fullmatch(r'(?:\s|\(|\)|not|and|or|True|False|x\d+)*',w) and len(at)<=8:
        r={bool(eval(w.strip(),{'x%d'%a:bool(b>>a&1) for a in range(len(at))})) for b in range(1<<len(at))}
        return r.pop() if len(r)==1 else None
    return None
def arbol2(L,i,e):
    """como arbol, pero cualquier otra cosa que se escriba es una salida ('sal', texto)"""
    LL=list(L)
    for y in range(i,e):
        l=L[y].strip()
        if re.fullmatch(r'(temp_\d+) = (.+);',l) or l in('{','}','else','','break;') or l.startswith(('//','if (','else if (')): continue
        if l=='return;' or l=='discard;': LL[y]=''; continue
        g=re.fullmatch(r'([\w.\[\]]+) = (.+);',l)
        if not g or l.startswith(('do','while','for')): raise ValueError('sale '+l[:40])
        LL[y]=re.match(r'\s*',L[y])[0]+'temp_999999 = %s;'%g[2]
    return arbol(LL,i,e)
def sale(t,L,e,vs):
    """de vs (valores que deja el bucle), los que llegan de verdad al color o a una decision"""
    fin=max(y for y,l in enumerate(L) if l=='}'); y=e+2; T=[]
    while y<fin:
        l=L[y]
        if not l.strip(): y+=1; continue
        if l.strip()=='}': 
            y+=1
            if L[y].strip().startswith('else'): raise ValueError('else')
            continue
        s=len(l)-len(l.lstrip()); z=y
        while z<fin and not (L[z].strip()=='}' and len(L[z])-1<s): z+=1
        T+=arbol2(L,y,z); y=z
    bo=set(re.findall(r'^    bool (temp_\d+);$',t,re.M)); us=collections.Counter(); ul={}
    for y in range(e+2,fin):
        g=re.match(r'\s*(?:else )?if \((.*)\)$',L[y])
        if g:
            for v in set(ID.findall(g[1]))&bo: us[v]+=1; ul[v]=y
    K=sorted(v for v in bo if us[v]>1)
    def llega(v0):
        mal=[0]
        def corre(T,S):
            for a in T:
                N={}
                if a[0]=='=':
                    d_=ID.findall(a[2]); y_=a[3]
                    for z,tn in S.items():
                        u=set(tn); m_=any(v in tn for v in d_)
                        if a[1]=='temp_999999': mal[0]|=m_
                        else: (u.add if m_ else u.discard)(a[1])
                        for w in ([a[2]] if a[2] in('true','false') else ['true','false']) if a[1] in K else [None]:
                            y=z
                            if w: y=list(z); y[K.index(a[1])]=w; y=tuple(y)
                            N[y]=N.get(y,set())|u
                else:
                    _,co,A,B,ln,y_=a; X={}; Y={}
                    for z,tn in S.items():
                        v=valor(co,dict(zip(K,z)))
                        if v is None and any(q in tn for q in ID.findall(co)): mal[0]=1
                        if v is not False: X[z]=X.get(z,set())|tn
                        if v is not True: Y[z]=Y.get(z,set())|tn
                    for M_ in (corre(A,X),corre(B,Y)):
                        for z,tn in M_.items(): N[z]=N.get(z,set())|tn
                S={}
                for z,tn in N.items():
                    z=tuple('?' if ul[K[n]]<=y_ else w for n,w in enumerate(z)); S[z]=S.get(z,set())|tn
                if len(S)>2048 or mal[0]: 
                    if len(S)>2048: raise ValueError('estados')
                    break
            return S
        corre(T,{('?',)*len(K):{v0}}); return mal[0]
    return {v for v in vs if llega(v)}
ULT = ['']      # why the last loop was left alone
DENTRO = [None]  # whether it is inside another loop
def analiza1(t,L,i,e,wc):
    sg=L[i+1][:-1]+'    '; x=e; n=m=q=''
    if wc=='true':
        z=[y.strip() for y in L[e-7:e]]; g=re.fullmatch(r'if \((.*)\)',L[e-8].strip())
        if not g or z[0]!='{' or not re.fullmatch(r'temp_\d+ = true;',z[1]) or z[2]!='if (%s)'%z[1].split()[0] or z[3:]!=['{','break;','}','}']: ULT[0]='fin'; return None
        x=e-8; q=z[1].split()[0]; n=g[1]
    else: n=wc
    if any('break;' in l or 'continue;' in l or 'return;' in l or 'discard' in l for l in L[i:x]): ULT[0]='salta'; return None
    T=arbol(L,i+2,x); post='\n'.join(L[e+2:])
    DENTRO[0]=False
    if any((l.strip() in('do','while (true)') or l.strip().startswith(('for (','while ('))) and y+1<len(L) and L[y+1].strip()=='{' and bloque(L,y+1)>e for y,l in enumerate(L[:i])): DENTRO[0]=True; post='\n'.join(re.sub(r'^\s*temp_\d+ = ','',l) for l in L[:i])+post   # dentro de otro bucle
    H_=[]; c=None
    asi={}
    for y in range(i+2,x):
        g=re.match(r'\s*(temp_\d+) = ',L[y])
        if g: asi.setdefault(g[1],y)
    for a in T:
        c=a[3] if a[0]=='=' else x
        if a[0]!='=': c=a[4]; break
        g=re.fullmatch(r'(?:(?:floatBitsToInt|intBitsToFloat|floatBitsToUint|uintBitsToFloat)\()?(temp_\d+)\)?',a[2])
        if not g or a[1] in {o for _,o,_ in H_}: break
        if g[1] in asi and asi[g[1]]>a[3]: H_.append((a[1],g[1],a[3]))
        elif g[1] in {h for h,_,_ in H_}: break
    if not H_: ULT[0]='cabecera'; return None
    # lo que se lee en el cuerpo sin haberse puesto antes en esta vuelta, por algun camino: arrastrado aparte, siempre vivo
    ARR=set()
    def pone(T,P_):
        for a in T:
            if a[0]=='=':
                ARR.update(v for v in ID.findall(a[2]) if v in asi and v not in P_); P_.add(a[1])
            else:
                ARR.update(v for v in ID.findall(a[1]) if v in asi and v not in P_)
                X=pone(a[2],set(P_)); Y=pone(a[3],set(P_)); P_=X&Y
        return P_
    pone([a for a in T if a[0]=='if' or a[3]>=c],{h for h,_,_ in H_}|{a[1] for a in T if a[0]=='=' and a[3]<c})
    g=re.findall(r'if \((!\(!\(\((temp_\d+) & 1\) != 0\)\)|\(\((temp_\d+) & 1\) != 0\)|\((temp_\d+) & 1\) != 0)\)\n','\n'.join(L[c:x])+'\n')
    if len(g)>1: ULT[0]='guarda %d'%len(g); return None
    guarda=g[0][0] if g else None; bv=(g[0][1] or g[0][2] or g[0][3]) if g else None; src=[z for z in re.findall(r'^\s+%s = (.*);$'%bv,'\n'.join(L[c:x]),re.M)]
    # la bandera y las variables de las que se copia
    cu_='\n'.join(L[c:x]); BA=[bv] if bv else []; z=0
    while z<len(BA):
        for y in re.findall(r'^\s+%s = (.*);$'%BA[z],cu_,re.M):
            if ID.fullmatch(y) and y not in BA: BA.append(y)
        z+=1
    ulb={}
    for y in range(c,x):
        l=L[y]; g=re.match(r'\s*temp_\d+ = ',l)
        for v in set(ID.findall(l[g.end():] if g else l)): ulb[v]=y
    bo_=set(re.findall(r'^    bool (temp_\d+);$',t,re.M)); cu_='\n'.join(L[i:e])
    cte={v for v in bo_ if v!=q and re.search(r'^\s+%s = (?:true|false);$'%v,cu_,re.M)}
    usos=collections.Counter(); ult={}
    for y in range(i,x):
        g=re.match(r'\s*(?:else )?if \((.*)\)$',L[y])
        if g:
            for v in set(ID.findall(g[1]))&bo_: usos[v]+=1; ult[v]=y
    rep={v for v in bo_ if usos[v]>1 and v not in cte and v in asi and asi[v]>=c}
    NB=len(BA); K=BA+sorted(cte)+sorted(rep); NC=NB+len(cte); ult.update({v:ulb.get(v,-1) for v in BA})
    ANTES='\n'.join(L[:i]); INI=tuple(['?']*NB+[(re.findall(r'^    %s = (true|false);$'%v,ANTES,re.M) or ['?'])[-1] if v in cte else '?' for v in K[NB:]])
    ATO=re.compile(r'(?:floatBitsTo\w+\()?temp_\d+\)? (?:!=|==|<=|>=|<|>) (?:[\w.]+(?:\(temp_\d+\))?)')
    MEM={}
    def vale(co,z):
        """verdadero, falso, o None si no se sabe: prueba todos los valores de lo que no es bandera"""
        if co==guarda: return None if z[0]=='?' else z[0]=='1'
        if (co,z) in MEM: return MEM[co,z]
        d=dict(zip(K[NB:],z[NB:])); at=[]
        def at_(m): at.append(m[0]); return ' x%d '%(len(at)-1)
        w=ATO.sub(at_,co)
        def va(m):
            if d.get(m[0],'?')!='?': return ' %s '%('True' if d[m[0]]=='true' else 'False')
            if m[0] not in at: at.append(m[0])
            return ' x%d '%at.index(m[0])
        w=ID.sub(va,w).replace('!',' not ').replace('&&',' and ').replace('||',' or ').replace('false','False').replace('true','True')
        r=None
        if re.fullmatch(r'(?:\s|\(|\)|not|and|or|True|False|x\d+)*',w) and len(at)<=8:
            r={bool(eval(w.strip(),{'x%d'%a:bool(b>>a&1) for a in range(len(at))})) for b in range(1<<len(at))}; r=r.pop() if len(r)==1 else None
        MEM[co,z]=r; return r
    INI_=[INI]
    def prueba(D,solo=None):
        """D: variables arrastradas supuestas muertas. S: {valores de las banderas: conjunto manchado}"""
        ini={h for h,o,_ in H2 if h in (D if solo is None else {solo})}; mal=[]
        def une(N,z,s): N[z]=N.get(z,set())|s
        def corre(T,S):
            for a in T:
                N={}
                if a[0]=='=':
                    d_=ID.findall(a[2])
                    for z,tn in S.items():
                        u=set(tn); (u.add if any(v in tn for v in d_) else u.discard)(a[1]); y=z
                        if a[1] in K:
                            g_=K.index(a[1])
                            for w in ([a[2]] if a[2] in ('0','1','true','false') else [z[K.index(a[2])]] if a[2] in K else ['?'] if g_<NB else ['true','false']):
                                y=list(z); y[g_]=w; une(N,tuple(y),set(u))
                        else: une(N,y,u)
                else:
                    _,co,A,B,ln,_f=a; X={}; Y={}
                    for z,tn in S.items():
                        v=vale(co,z)
                        if v is None and any(q in tn for q in ID.findall(co)): mal.append(co[:60])
                        if v is not False: une(X,z,set(tn))
                        if v is not True: une(Y,z,set(tn))
                    for M in (corre(A,X),corre(B,Y)):
                        for z,tn in M.items(): une(N,z,tn)
                y_=a[3] if a[0]=='=' else a[5]
                if True:
                    M2={}
                    for z,tn in N.items(): une(M2,tuple('?' if not NB<=n_<NC and ult.get(K[n_],-1)<=y_ else w for n_,w in enumerate(z)),tn)
                    N=M2
                if len(N)>4096: raise ValueError('estados')
                S=N
            return S
        kc=[a for a in T if a[0]=='if' or a[3]>=c]
        S=corre(kc,{INI_[0]:set(ini)}); man=set().union(*S.values())
        # las banderas tienen que volver a la cabecera como entraron
        mal_=[n_ for n_ in range(NB,NC) if INI_[0][n_]!='?' and any(z[n_]!=INI_[0][n_] for z in S)]
        if mal_:   # no vuelve como entro: al entrar no se sabe
            INI_[0]=tuple('?' if n_ in mal_ else w for n_,w in enumerate(INI_[0])); return prueba(D,solo)
        if any(z[n_]!=INI_[0][n_] for z in S for n_ in range(NB,NC) if INI_[0][n_]!='?'): return False,['banderas %s'%[z for z in S]][:1],set(),man
        vivos={o for h,o,_ in H2 if h not in D}|SALE|set(ID.findall(n))
        return not mal and not (man&vivos),mal[:2],man&vivos,man
    SALE=set(ID.findall(post))&set(asi)
    if DENTRO[0] is False:
        try: SALE=sale(t,L,e,SALE)
        except (ValueError,IndexError) as x_: ULT[0]='sale '+repr(x_)[:60]
    SEU=[(v,v,-1) for v in sorted(ARR-cte)]; H2=H_+SEU   # lo que podria leerse de la vuelta anterior sin pasar por la cabecera
    D={h for h,o,_ in H2}
    while D:
        malas={h for h in D if not prueba(D,h)[0]}
        if not malas: break
        D-=malas
    if D and not prueba(D)[0]: return None
    return {h for h,_,_ in H_ if h in D},H_,L
def clear(t):
    """todos los bucles que se puedan, uno a uno"""
    n=0; vis=set()
    tip=dict((b,a) for a,b in re.findall(r'^    (?:precise )?(int|bool|uint|float) (temp_\d+);$',t,re.M))
    L,R_=bucles(t)
    for i,e,wc in R_:
        try: r=analiza1('\n'.join(L),L,i,e,wc)
        except (ValueError,IndexError): continue
        if not r: continue
        for h,o,y in r[1]:
            if h in r[0]: L[y]=re.match(r'\s*',L[y])[0]+'%s = %s;'%(h,{'int':'0','uint':'0u','float':'0.0','bool':'false'}[tip[h]]); n+=1
    return '\n'.join(L),n
