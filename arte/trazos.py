"""Marco, separador y rosa de los vientos (SVG). Se corre desde esta carpeta."""
import math
T, J = '#3e2412', '#802216'
def esp(cx, cy, r, vueltas, giro, s, n=48):
    p = []
    for i in range(n+1):
        t = i/n; a = giro+s*vueltas*2*math.pi*t; q = r*(1-t*.88)
        p.append(f'{cx+q*math.cos(a):.1f},{cy+q*math.sin(a):.1f}')
    return 'M'+' '.join(p)
A = -math.pi/2
esq = (f'<g id="e"><path d="M100 3H44{esp(44,16,13,1.3,A,-1).replace("M"," L",1)}" stroke-width="2.2"/><path d="M3 100V44{esp(16,44,13,1.3,math.pi,1).replace("M"," L",1)}" stroke-width="2.2"/>'
       f'<path d="M100 9H46M9 100V46" stroke-width="1"/><path d="M13 5l8 8-8 8-8-8z" fill="{J}" stroke="none"/></g>')
marco = f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="200" height="200" fill="none" stroke="{T}">{esq}' + ''.join(f'<use xlink:href="#e" transform="{t}"/>' for t in ('matrix(-1 0 0 1 200 0)', 'matrix(1 0 0 -1 0 200)', 'matrix(-1 0 0 -1 200 200)')) + '</svg>'
open('../img/marco.svg', 'w').write(marco)
for n, t, j in (('', T, J), ('-claro', '#c79a4b', '#f3ca5c')):
    g = f'<g id="m"><path d="M187 12H312{esp(312,7,5,1.1,math.pi/2,-1).replace("M"," L",1)}"/><path d="{esp(179,12,7,1.2,0,-1)}"/></g>'
    open(f'../img/adorno{n}.svg', 'w').write(f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="320" height="24" viewBox="0 0 320 24" fill="none" stroke="{t}" stroke-width="1.5">{g}<use xlink:href="#m" transform="matrix(-1 0 0 1 320 0)"/><path d="M160 5l7 7-7 7-7-7z" fill="{j}" stroke="none"/></svg>')
p = ''
for k in range(16):
    a = k*math.pi/8; r = 108 if k%4==0 else 78 if k%2==0 else 50
    p += f'<path d="M0 0L{r*math.cos(a):.1f} {r*math.sin(a):.1f}L{13*math.cos(a+.39):.1f} {13*math.sin(a+.39):.1f}z"/>'
open('../img/rosa.svg', 'w').write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-120 -120 240 240" fill="{T}" fill-opacity=".13" stroke="{T}" stroke-opacity=".2">{p}<g fill="none"><circle r="118"/><circle r="112"/><circle r="70"/></g></svg>')
# paisaje propio para el dibujo de la consola
open('../img/campo.svg', 'w').write('''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1280 720" preserveAspectRatio="xMidYMid slice"><defs><linearGradient id="s" x2="0" y2="1"><stop stop-color="#5f9fb5"/><stop offset="1" stop-color="#f6dca0"/></linearGradient><linearGradient id="p" x2="0" y2="1"><stop stop-color="#8aa84a"/><stop offset="1" stop-color="#3f6a33"/></linearGradient></defs>
<path fill="url(#s)" d="M0 0h1280v450H0z"/><circle cx="985" cy="205" r="52" fill="#fff0c0"/><path fill="#a9b7a0" d="M0 380 130 250l70 60 120-150 60 70 60-40 170 190 120-90 140 100 130-80 280 110v60H0z"/><path fill="#93a48c" d="M320 160l60 70 60-40 170 190H420l-60-90 10-40z"/>
<path fill="#7f9c5a" d="M0 400q220-90 480-20t470-30 330 30v120H0z"/><path fill="url(#p)" d="M0 470q300-80 640-20t640-10v280H0z"/><path fill="#d8bd7c" d="M560 720q60-120 130-160t30-104q30 50 0 110t70 154z"/>
<g fill="#35572c"><circle cx="150" cy="420" r="62"/><circle cx="205" cy="440" r="48"/><circle cx="98" cy="445" r="44"/><circle cx="1120" cy="408" r="54"/><circle cx="1165" cy="430" r="42"/></g><g fill="#5a3d22"><path d="M142 470h20l6 60h-32zM1112 452h18l6 52h-30z"/></g><g fill="#4b7440"><circle cx="135" cy="402" r="36"/><circle cx="1106" cy="394" r="30"/></g></svg>''')
