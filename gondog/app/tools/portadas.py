#!/usr/bin/env python3
"""Dibuja las portadas de GonDog (romfs/portadas). Son dibujos propios: nada sale del juego.
Necesita rsvg-convert y magick. Uso: python3 tools/portadas.py"""
import math, os, random, subprocess, tempfile
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
OUT = "romfs/portadas"
os.makedirs(OUT, exist_ok=True)

def grad(id, stops, kind="linear", **k):
    a = " ".join('%s="%s"' % i for i in k.items()) or 'x1="0" y1="0" x2="0" y2="1"'
    return '<%sGradient id="%s" %s>%s</%sGradient>' % (kind, id, a, "".join(
        '<stop offset="%s" stop-color="%s" stop-opacity="%s"/>' % (s + (1,))[:3] for s in stops), kind)
DEFS = ('<filter id="b2"><feGaussianBlur stdDeviation="2"/></filter><filter id="b6" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="6"/></filter>'
        '<filter id="b14" x="-80%" y="-80%" width="260%" height="260%"><feGaussianBlur stdDeviation="14"/></filter>')
GOLD = grad("oro", [(0, "#fff3b8"), (.45, "#f2c14a"), (1, "#a8691a")])
def tri(x, y, s, fill, extra=""):  # punta arriba en x,y; lado s
    h = s * math.sqrt(3) / 2
    return '<path d="M%.1f %.1f l%.1f %.1f h%.1f z" fill="%s" %s/>' % (x, y, s / 2, h, -s, fill, extra)
def force(x, y, s, fill="url(#oro)", extra=""):
    h = s * math.sqrt(3) / 2
    return "".join(tri(a, b, s, fill, extra) for a, b in ((x, y), (x - s / 2, y + h), (x + s / 2, y + h)))
def spark(x, y, r, c="#fff", o=1):
    k = r * .16
    return '<path d="M%f %f L%f %f L%f %f L%f %f L%f %f L%f %f L%f %f L%f %f Z" fill="%s" opacity="%s"/>' % (
        x, y - r, x + k, y - k, x + r, y, x + k, y + k, x, y + r, x - k, y + k, x - r, y, x - k, y - k, c, o)
def fairy(x, y, c="#bfe9ff", s=1):
    return ('<circle cx="%f" cy="%f" r="%f" fill="%s" opacity=".55" filter="url(#b14)"/>' % (x, y, 34 * s, c) +
            '<g transform="translate(%f %f) scale(%f)" fill="#fff"><path d="M0 0C-10 -26 -34 -34 -38 -22C-40 -10 -18 0 0 0Z" opacity=".75"/><path d="M0 0C10 -26 34 -34 38 -22C40 -10 18 0 0 0Z" opacity=".75"/>'
            '<path d="M0 0C-8 8 -24 18 -24 8C-24 0 -8 -2 0 0Z" opacity=".5"/><path d="M0 0C8 8 24 18 24 8C24 0 8 -2 0 0Z" opacity=".5"/><circle r="9"/></g>' % (x, y, s))
def ridge(seed, base, amp, step=16):
    r = random.Random(seed)
    p, x = ["M-10 520 L-10 %f" % base], -10
    while x < 522:
        x += step
        p.append("L%f %f" % (x, base - r.random() * amp))
    return " ".join(p) + " L522 520 Z"
def hills(base, amp, phase):
    return "M-10 520 L-10 %f " % base + " ".join("L%d %f" % (x, base - amp * (math.sin(x / 90 + phase) + .5 * math.sin(x / 41 + phase * 2))) for x in range(-10, 530, 8)) + " L522 520 Z"
def pine(x, y, h, c):
    w = h * .42
    s = '<path d="M%f %f h%f v%f h%f Z" fill="%s"/>' % (x - h * .03, y - h * .15, h * .06, h * .15, -h * .06, c)
    for i, k in enumerate((0, .24, .48)):
        t, b, ww = y - h + h * k, y - h + h * (k + .42), w * (.45 + .28 * i)
        s += '<path d="M%f %f Q%f %f %f %f Q%f %f %f %f Q%f %f %f %f Z" fill="%s"/>' % (x, t, x + ww * .3, (t + b) / 2, x + ww, b, x, b - h * .05, x - ww, b, x - ww * .3, (t + b) / 2, x, t, c)
    return s
def stars(seed, n, ymax, c="#fff"):
    r = random.Random(seed)
    return "".join('<circle cx="%f" cy="%f" r="%f" fill="%s" opacity="%f"/>' % (r.random() * 512, r.random() * ymax, .7 + r.random() * 1.7, c, .3 + r.random() * .7) for _ in range(n))
def castle(x, y, s, c, light):
    g = '<g transform="translate(%f %f) scale(%f)"><g fill="%s">' % (x, y, s, c)
    for bx, w, h in ((-60, 120, 46), (-84, 26, 74), (58, 26, 74), (-38, 28, 104), (12, 28, 96), (-14, 30, 142)):
        g += '<rect x="%d" y="%d" width="%d" height="%d"/>' % (bx, -h, w, h)
        if w > 60: g += "".join('<rect x="%d" y="%d" width="8" height="8"/>' % (bx + i, -h - 7) for i in range(4, w - 8, 14))
        else: g += '<path d="M%d %d L%f %f L%d %d Z"/>' % (bx - 5, -h, bx + w / 2, -h - w * 1.35, bx + w + 5, -h)
    g += '</g><g fill="%s">' % light
    for wx, wy in ((-72, -58), (70, -58), (-24, -84), (26, -76), (1, -118), (1, -92), (-30, -24), (0, -28), (30, -24)):
        g += '<path d="M%d %d v-7 a3 3 0 0 1 6 0 v7 Z"/>' % (wx - 3, wy + 7)
    return g + "</g></g>"
def vignette(o=.55):
    return grad("vin", [(.55, "#000", 0), (1, "#000", o)], "radial", cx=".5", cy=".5", r=".75"), '<rect width="512" height="512" fill="url(#vin)"/>'

def trifuerza():
    v = vignette(.7)
    d = GOLD + v[0] + grad("f", [(0, "#2c8a58"), (.6, "#0d4a2e"), (1, "#04231a")], "radial", cx=".5", cy=".52", r=".7")
    rays = "".join('<path d="M256 268 L%f %f L%f %f Z" fill="#fff6c4" opacity=".07"/>' % (256 + 500 * math.cos(a), 268 + 500 * math.sin(a), 256 + 500 * math.cos(a + .13), 268 + 500 * math.sin(a + .13)) for a in [i * math.pi / 12 for i in range(24)])
    edge = 'stroke="#fff3b8" stroke-width="3" stroke-linejoin="round"'
    return d, '<rect width="512" height="512" fill="url(#f)"/>' + rays + '<g filter="url(#b14)" opacity=".75">' + force(256, 118, 160, "#ffd95e") + "</g>" + force(256, 118, 160, extra=edge) + spark(256, 118, 34) + spark(98, 392, 20, o=.8) + spark(404, 384, 24, o=.9) + v[1]
def ocarina():
    v = vignette(.6)
    d = v[0] + grad("f", [(0, "#4a2f86"), (.55, "#241a55"), (1, "#0c0a26")], "radial", cx=".5", cy=".45", r=".75") + grad("c", [(0, "#b7d6ff"), (.35, "#4f7fe0"), (.8, "#2743a6"), (1, "#15246b")], "radial", cx=".36", cy=".26", r=".85") + GOLD
    body = "M92 272 C96 196 176 158 262 164 C300 166 322 176 346 172 C372 166 392 142 420 150 C446 158 440 190 416 204 C444 232 450 282 414 318 C366 366 270 372 194 352 C132 336 88 312 92 272 Z"
    holes = "".join('<ellipse cx="%d" cy="%d" rx="%d" ry="%d" fill="#0d1745"/><ellipse cx="%d" cy="%d" rx="%d" ry="%d" fill="none" stroke="#9cc0ff" stroke-width="2.5" opacity=".6"/>' % (x, y, r, r * .85, x, y + 1, r + 2, r * .85 + 2) for x, y, r in ((190, 262, 17), (244, 244, 17), (212, 312, 14), (272, 300, 15), (330, 262, 12)))
    notes = "".join('<g transform="translate(%d %d) rotate(%d) scale(%f)" fill="#ffe28a" opacity="%f"><ellipse cx="0" cy="0" rx="12" ry="9" transform="rotate(-20)"/><path d="M9 -3 V-52 C24 -44 32 -34 26 -16 C26 -28 18 -34 13 -35 V-3 Z"/></g>' % n for n in ((108, 126, -10, 1.1, .95), (408, 98, 10, 1, .8), (232, 88, 4, .8, .7), (440, 396, 8, .8, .55), (74, 404, -8, .7, .5)))
    return d, '<rect width="512" height="512" fill="url(#f)"/>' + stars(4, 60, 512) + '<path d="%s" fill="#6ea2ff" opacity=".6" filter="url(#b14)"/>' % body + '<path d="%s" fill="url(#c)" stroke="#0f1b55" stroke-width="4"/>' % body + '<path d="M360 178 C376 200 384 222 380 330" fill="none" stroke="url(#oro)" stroke-width="13"/>' + '<path d="M120 250 C140 200 200 180 262 184" fill="none" stroke="#fff" stroke-width="10" stroke-linecap="round" opacity=".5" filter="url(#b2)"/>' + holes + notes + v[1]
def bosque():
    v = vignette(.6)
    d = v[0] + grad("f", [(0, "#d9f7b0"), (.35, "#7fce7a"), (.75, "#1f6f4e"), (1, "#0a3328")], "radial", cx=".55", cy=".38", r=".8") + grad("r", [(0, "#fbffd6", .75), (1, "#fbffd6", 0)])
    s = '<rect width="512" height="512" fill="url(#f)"/>'
    def trunk(x, w, c, o=1):
        return '<path d="M%f -10 C%f 200 %f 330 %f 520 H%f C%f 330 %f 200 %f -10 Z" fill="%s" opacity="%s"/>' % (x - w * .5, x - w * .42, x - w * .45, x - w * 1.1, x + w * 1.1, x + w * .45, x + w * .42, x + w * .5, c, o)
    for x, w in ((190, 16), (250, 12), (340, 18), (392, 13), (140, 14)): s += trunk(x, w, "#3f8f62", .55)
    s += "".join('<path d="M%d -20 L%d 520 H%d L%d -20 Z" fill="url(#r)" opacity=".5"/>' % (a, a - 150, a - 60, a + 46) for a in (240, 330, 430))
    for x, w in ((104, 34), (420, 38)): s += trunk(x, w, "#17543d")
    s += '<path d="M236 520 C250 440 290 420 284 372 C280 344 296 336 304 330 C312 338 320 350 316 376 C312 424 372 450 400 520 Z" fill="#e6d79a" opacity=".75"/>'
    s += '<path d="%s" fill="#0f4532"/>' % ("M-10 520 L-10 430 C60 410 160 440 250 470 L236 520 Z") + '<path d="M522 520 V424 C450 408 380 440 322 456 L400 520 Z" fill="#0f4532"/>'
    for x, w in ((14, 60), (502, 58)): s += trunk(x, w, "#08271e")
    r = random.Random(8)
    for i in range(46):
        x = r.random() * 560 - 24; y = -14 + 86 * abs(x / 256 - 1) ** 1.6 + r.random() * 26
        s += '<ellipse cx="%f" cy="%f" rx="%f" ry="%f" fill="%s" transform="rotate(%f %f %f)"/>' % (x, y, 34 + r.random() * 22, 16 + r.random() * 10, r.choice(("#0b3527", "#0f4532", "#17543d")), r.random() * 50 - 25, x, y)
    for i in range(34): s += '<circle cx="%f" cy="%f" r="%f" fill="#f6ffc2" opacity="%f"/>' % (60 + r.random() * 400, 120 + r.random() * 350, 1.5 + r.random() * 3, .35 + r.random() * .6)
    return d, s + fairy(292, 236, "#c9f4ff", 1.35) + v[1]
def llanura():
    v = vignette(.45)
    d = v[0] + grad("f", [(0, "#2b2a6b"), (.3, "#8b3f86"), (.55, "#ef7a4c"), (.72, "#ffd27a"), (1, "#ffe9b0")]) + grad("h1", [(0, "#8a4a2f"), (1, "#3b1f25")]) + grad("h2", [(0, "#4b2b2c"), (1, "#150c16")])
    s = '<rect width="512" height="512" fill="url(#f)"/>' + stars(9, 40, 150) + '<circle cx="330" cy="318" r="120" fill="#fff0b0" opacity=".55" filter="url(#b14)"/><circle cx="330" cy="318" r="58" fill="#fff6d2"/>'
    s += "".join('<path d="M%d %d q60 -16 120 0 t120 0 q-60 14 -120 8 t-120 -8Z" fill="#ffd9a0" opacity="%f"/>' % c for c in ((30, 190, .55), (270, 150, .4), (190, 236, .5)))
    s += '<path d="%s" fill="#a2574f"/>' % ridge(3, 350, 74, 30) + castle(150, 366, 1.05, "#5a2f3c", "#ffdf8a") + '<path d="%s" fill="url(#h1)"/>' % hills(382, 12, .5) + '<path d="%s" fill="url(#h2)"/>' % hills(440, 15, 2.6)
    s += '<path d="M330 520 C300 470 372 440 330 408 C318 398 316 392 322 384" fill="none" stroke="#e9a866" stroke-width="11" opacity=".55" stroke-linecap="round"/>'
    s += "".join('<path d="M%d %d q8 -9 16 0 q8 -9 16 0" fill="none" stroke="#3b1f35" stroke-width="3.5" stroke-linecap="round"/>' % b for b in ((232, 118), (274, 98), (292, 132)))
    return d, s + v[1]
def espada():
    v = vignette(.7)
    d = v[0] + grad("f", [(0, "#cfe6f2"), (.4, "#5f8fa6"), (1, "#10222e")], "radial", cx=".5", cy=".3", r=".85") + grad("hoja", [(0, "#8fa9bb"), (.48, "#f4fbff"), (.52, "#b9cfdd"), (1, "#5d7688")], x1="0", y1="0", x2="1", y2="0") + grad("m", [(0, "#8f86ff"), (.5, "#4a3cc0"), (1, "#251c70")]) + GOLD + grad("p", [(0, "#8f9ca2"), (1, "#39464d")]) + grad("r", [(0, "#fff", .7), (1, "#fff", 0)])
    s = '<rect width="512" height="512" fill="url(#f)"/>' + "".join('<path d="M%d -10 h%d L%d 520 h%d Z" fill="url(#r)" opacity=".55"/>' % c for c in ((226, 60, 370, -228), (150, 30, 90, -80), (336, 30, 470, -80)))
    s += '<path d="M60 520 L120 440 H392 L452 520 Z" fill="#26343b"/><path d="M120 440 H392 L360 404 H152 Z" fill="url(#p)"/>' + force(256, 452, 28, extra='opacity=".9"')
    s += '<g filter="url(#b14)" opacity=".7"><path d="M236 214 h40 v210 h-40Z" fill="#dff4ff"/></g><path d="M234 206 H278 V416 L256 420 L234 416 Z" fill="url(#hoja)"/><path d="M256 214 V416" stroke="#6b8597" stroke-width="3"/>'
    s += '<path d="M256 178 C216 178 196 158 146 170 C162 176 160 188 142 198 C186 210 206 222 256 222 C306 222 326 210 370 198 C352 188 350 176 366 170 C316 158 296 178 256 178 Z" fill="url(#m)" stroke="#181150" stroke-width="4" stroke-linejoin="round"/>'
    s += '<path d="M256 184 l13 15 l-13 17 l-13 -17 Z" fill="url(#oro)" stroke="#7a4a10" stroke-width="2"/><rect x="243" y="94" width="26" height="88" rx="8" fill="#372b9c" stroke="#181150" stroke-width="4"/>' + "".join('<path d="M244 %d l24 -9" stroke="#a59dff" stroke-width="4"/>' % y for y in (116, 132, 148, 164))
    s += '<path d="M256 62 L278 82 L268 102 H244 L234 82 Z" fill="url(#m)" stroke="#181150" stroke-width="4" stroke-linejoin="round"/>'
    return d, s + spark(300, 250, 26) + spark(222, 352, 16, o=.8) + v[1]
def lago():
    v = vignette(.5)
    d = v[0] + grad("f", [(0, "#1f6fb5"), (.6, "#8fd7ee"), (1, "#e6fbff")]) + grad("a", [(0, "#a6ecf2"), (.3, "#2f9fc4"), (1, "#0a3a6b")])
    s = '<rect width="512" height="330" fill="url(#f)"/>' + "".join('<g fill="#fff" opacity="%f" transform="translate(%d %d) scale(%f)"><circle r="30"/><circle cx="34" cy="8" r="24"/><circle cx="-34" cy="10" r="22"/><rect x="-56" y="8" width="114" height="24" rx="12"/></g>' % c for c in ((.92, 118, 92, 1), (.75, 392, 66, .8), (.6, 296, 142, .6)))
    s += '<path d="%s" fill="#6fa9b8"/>' % ridge(12, 318, 96, 34) + '<path d="%s" fill="#3d7f75"/>' % ridge(5, 322, 34, 22) + '<rect y="316" width="512" height="200" fill="url(#a)"/>'
    s += '<ellipse cx="270" cy="366" rx="126" ry="22" fill="#0c4767" opacity=".5"/><path d="M160 360 C190 326 240 316 278 318 C330 318 372 338 384 360 C330 376 210 376 160 360 Z" fill="#4f9a4c"/><path d="M160 360 C210 376 330 376 384 360 C372 384 188 386 160 360Z" fill="#8a6b45"/>'
    s += '<path d="M262 330 C268 280 256 256 236 236 L246 230 C260 240 266 248 270 258 C274 240 286 226 300 218 L308 226 C290 242 282 270 288 330 Z" fill="#5b3b25"/>' + "".join('<circle cx="%d" cy="%d" r="%d" fill="%s"/>' % c for c in ((224, 214, 38, "#2f7a3f"), (318, 208, 40, "#2f7a3f"), (270, 180, 52, "#3b9150"), (236, 194, 26, "#56ae60"), (290, 168, 28, "#56ae60")))
    r = random.Random(2)
    s += "".join('<rect x="%f" y="%f" width="%f" height="3" rx="1.5" fill="#fff" opacity="%f"/>' % (r.random() * 480, 390 + r.random() * 116, 20 + r.random() * 70, .15 + r.random() * .4) for _ in range(34))
    return d, s + spark(424, 420, 20) + spark(92, 446, 16, o=.8) + v[1]
def volcan():
    v = vignette(.6)
    d = v[0] + grad("f", [(0, "#1a0b1f"), (.5, "#7a1d1f"), (.85, "#ff7a2a"), (1, "#ffc45c")]) + grad("m", [(0, "#5a2a2b"), (1, "#140a10")]) + grad("l", [(0, "#fff0a0"), (.3, "#ffab2e"), (1, "#e23c12")])
    s = '<rect width="512" height="512" fill="url(#f)"/>' + stars(3, 30, 160) + '<circle cx="256" cy="170" r="104" fill="#ff8a30" opacity=".65" filter="url(#b14)"/>'
    s += '<g opacity=".85">' + "".join('<circle cx="%d" cy="%d" r="%d" fill="%s"/>' % c for c in ((256, 116, 40, "#4a2430"), (296, 86, 46, "#5a2c36"), (222, 70, 42, "#3d1d2b"), (270, 40, 52, "#4a2430"), (338, 50, 38, "#3d1d2b"), (188, 28, 36, "#2c1523"))) + '</g><ellipse cx="256" cy="62" rx="122" ry="17" fill="none" stroke="#ffb45a" stroke-width="7" opacity=".55"/>'
    s += '<path d="M-10 470 L92 352 L150 300 L206 190 L226 176 L240 184 L262 176 L286 184 L306 192 L352 288 L420 350 L522 460 V520 H-10 Z" fill="url(#m)"/>'
    s += '<path d="M226 176 L240 184 L262 176 L286 184 L276 236 L292 286 L272 340 L300 402 L282 470 L250 470 L262 404 L238 346 L256 288 L240 236 Z" fill="url(#l)"/><path d="M306 192 L316 250 L350 316 L346 372 L382 440 L364 446 L328 380 L332 322 L300 254 Z" fill="url(#l)" opacity=".8"/>'
    s += '<path d="%s" fill="#0d060b"/>' % ridge(21, 462, 40, 26)
    r = random.Random(6)
    s += "".join('<circle cx="%f" cy="%f" r="%f" fill="#ffd36b" opacity="%f"/>' % (110 + r.random() * 300, 60 + r.random() * 340, 1.2 + r.random() * 3.4, .4 + r.random() * .6) for _ in range(46))
    return d, s + v[1]
def luna():
    v = vignette(.5)
    d = v[0] + grad("f", [(0, "#070b26"), (.55, "#1d3372"), (1, "#6d86c9")]) + grad("l", [(0, "#fffef0"), (.7, "#efe6b8"), (1, "#cdbf86")], "radial", cx=".4", cy=".4", r=".65")
    s = '<rect width="512" height="512" fill="url(#f)"/>' + stars(17, 130, 380) + '<circle cx="256" cy="200" r="150" fill="#dfe8ff" opacity=".35" filter="url(#b14)"/><circle cx="256" cy="200" r="118" fill="url(#l)"/>' + "".join('<circle cx="%d" cy="%d" r="%d" fill="#c9bb84" opacity=".45"/>' % c for c in ((214, 160, 20), (292, 230, 26), (236, 254, 13), (306, 152, 12), (188, 216, 11)))
    s += castle(256, 392, 1.25, "#0b1233", "#ffd977") + '<path d="%s" fill="#0a1030"/>' % hills(402, 9, 1.4)
    for x, y, h in ((30, 470, 150), (84, 486, 110), (446, 478, 140), (494, 492, 170), (398, 494, 90), (128, 500, 76)): s += pine(x, y, h, "#04081c")
    return d, s + '<path d="%s" fill="#04081c"/>' % hills(478, 7, 3) + fairy(368, 318, "#9fd6ff", .55) + v[1]

for f in (trifuerza, ocarina, bosque, llanura, espada, lago, volcan, luna):
    d, body = f()
    with tempfile.TemporaryDirectory() as t:
        svg, png = t + "/a.svg", t + "/a.png"
        open(svg, "w").write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512"><defs>' + DEFS + d + "</defs>" + body + "</svg>")
        subprocess.run(["rsvg-convert", svg, "-w", "1024", "-o", png], check=True)
        subprocess.run(["magick", png, "-resize", "256x256", "-strip", "-interlace", "none", "-sampling-factor", "4:4:4", "-quality", "93", "%s/%s.jpg" % (OUT, f.__name__)], check=True)
