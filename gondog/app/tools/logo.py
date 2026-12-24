# Dibuja el logo (una Z cuya diagonal es una espada): icon.jpg y source/logo.inc
import math, io
from PIL import Image, ImageDraw, ImageFilter
S = 1024
def bg():
    im = Image.new('RGB', (S, S)); d = ImageDraw.Draw(im)
    for y in range(S):
        t = y / S; d.line([(0, y), (S, y)], fill=(int(10 - 4*t), int(104 - 60*t), int(78 - 42*t)))
    return im
def grad(poly_mask, top, bot):
    g = Image.new('RGBA', (S, S)); d = ImageDraw.Draw(g)
    for y in range(S):
        t = min(1, max(0, (y - 150) / 724)); d.line([(0, y), (S, y)], fill=tuple(int(a + (b - a)*t) for a, b in zip(top, bot)) + (255,))
    g.putalpha(poly_mask); return g
def logo():
    out = Image.new('RGBA', (S, S))
    m = Image.new('L', (S, S)); d = ImageDraw.Draw(m)
    d.polygon([(170, 232), (800, 232), (738, 356), (300, 356), (214, 452), (170, 452)], fill=255)   # barra de arriba
    d.polygon([(224, 800), (854, 800), (854, 580), (810, 580), (724, 676), (286, 676)], fill=255)   # barra de abajo
    out.alpha_composite(grad(m, (255, 226, 130), (224, 150, 24)))
    # Espada: de la empuñadura (arriba a la derecha) a la punta (abajo a la izquierda)
    a, b = (884, 118), (132, 912)
    L = math.hypot(b[0]-a[0], b[1]-a[1]); ux, uy = (b[0]-a[0])/L, (b[1]-a[1])/L; nx, ny = -uy, ux
    P = lambda s, w: (a[0] + ux*s + nx*w, a[1] + uy*s + ny*w)
    halo = Image.new('L', (S, S)); h = ImageDraw.Draw(halo)
    h.polygon([P(250, -66), P(L-105, -66), P(L+34, 0), P(L-105, 66), P(250, 66)], fill=255)
    out.putalpha(Image.composite(Image.new('L', (S, S), 0), out.getchannel('A'), halo))              # aire entre hoja y barras
    d = ImageDraw.Draw(out)
    d.polygon([P(255, 0), P(255, -44), P(L-95, -44), P(L, 0)], fill=(250, 252, 255, 255))
    d.polygon([P(255, 0), P(255, 44), P(L-95, 44), P(L, 0)], fill=(176, 196, 206, 255))
    d.line([P(60, 0), P(230, 0)], fill=(52, 211, 153, 255), width=52)                                # puño
    for s in (95, 135, 175): d.line([P(s, -26), P(s+16, 26)], fill=(4, 120, 87, 255), width=12)
    d.polygon([P(214, -150), P(262, -118), P(272, 0), P(262, 118), P(214, 150), P(226, 0)], fill=(251, 191, 36, 255))  # guarda
    c = P(34, 0); d.ellipse([c[0]-46, c[1]-46, c[0]+46, c[1]+46], fill=(251, 191, 36, 255))
    d.ellipse([c[0]-20, c[1]-20, c[0]+20, c[1]+20], fill=(16, 185, 129, 255))
    return out
l = logo()
im = bg().convert('RGBA'); k = l.resize((860, 860), Image.LANCZOS)
sh = Image.new('RGBA', (S, S)); sh.paste((0, 0, 0, 120), (82, 98), k.getchannel('A')); im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(16)))
im.alpha_composite(k, (82, 82)); im.convert('RGB').resize((256, 256), Image.LANCZOS).save('icon.jpg', quality=93, progressive=False)
b = io.BytesIO(); Image.open('icon.jpg').resize((144, 144), Image.LANCZOS).save(b, 'PNG'); b = b.getvalue()
open('source/logo.inc', 'w').write('static const unsigned char kLogo[] = {' + ','.join(map(str, b)) + '};\n')
Image.open('icon.jpg').save('/tmp/claude-1000/s/286344348540/scratchpad/logo.png')
