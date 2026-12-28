"""Pergamino en 9 partes que se repite sin costura: el ruido es periodico en el centro."""
import numpy as np
from PIL import Image, ImageFilter
from scipy.ndimage import distance_transform_edt
P, C = 880, 70          # periodo (centro) y esquina
N = P + 2*C
R = np.random.default_rng(1998)
fx = np.fft.fftfreq(P)[None]; fy = np.fft.fftfreq(P)[:, None]
def ruido(sx, sy=None):
    sy = sy or sx
    z = np.fft.ifft2(np.fft.fft2(R.standard_normal((P, P))) * np.exp(-2*np.pi**2*((fx*sx)**2+(fy*sy)**2))).real
    return z/z.std()
def fractal(s, o=4):
    return sum(ruido(max(.6, s/2**k))*.5**k for k in range(o))/1.33
i = (np.arange(N)-C) % P
ex = lambda z: z[np.ix_(i, i)]
y, x = np.mgrid[0:N, 0:N]
b = np.minimum.reduce([x, y, N-1-x, N-1-y]).astype(float)
b += ex(fractal(20, 5))*5.5 + ex(ruido(2))*1.2
dentro = b > 15; dentro[:2] = dentro[-2:] = False; dentro[:, :2] = dentro[:, -2:] = False
d = distance_transform_edt(dentro)
luz = 1 + ex(fractal(75, 3))*.028 + ex(ruido(1.2))*.012 + ex(ruido(9, .6))*.012
img = np.array([224, 197, 144.])*luz[..., None]
m = np.clip(ex(fractal(48, 3))-1.0, 0, 1)[..., None]*.30
img = img*(1-m) + np.array([164, 118, 66])*m
q = np.exp(-d/15)[..., None]*.60 + np.exp(-d/3.2)[..., None]*.33
img = img*(1-q) + np.array([74, 40, 16])*q
a = Image.fromarray(np.clip(img, 0, 255).astype('uint8')).convert('RGBA')
a.putalpha(Image.fromarray((dentro*255).astype('uint8')).filter(ImageFilter.GaussianBlur(.8)))
a.save('hoja.webp', quality=82, method=6); a.save('hoja.png')
# madera: vetas a lo ancho, periodica
v = ruido(120, 2.2)*.5 + ruido(60, 1)*.3 + ruido(200, 14)*.6 + ruido(1.0)*.12
tabla = np.zeros((P, P)); 
w = np.array([44, 29, 17.])*(1+v*.17)[..., None]
for k in range(4):
    c = k*P//4; w[c:c+2] *= .35; w[c+2:c+4] *= 1.35; w[c:c+P//4] *= 1+(.05, -.06, .02, -.03)[k]
Image.fromarray(np.clip(w, 0, 255).astype('uint8')).save('madera.webp', quality=72, method=6)
