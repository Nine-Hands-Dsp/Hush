"""Hush v2 (NINE HANDS | DSP) - calques du plugin d'apres Hush_Mockup_Design_v001.svg.

Image 1235 x 1800 (y = y de la maquette - 1,59), pedale plein cadre, fond transparent.
Lumiere : coin haut gauche, azimut 45 deg, elevation 45 deg : L = (-0,5, -0,5, 0,7071) (x droite, y bas, z vers l'ecran).
Les objets ont une ombre portee (vers le bas a droite) et de l'occlusion, sauf les jacks exterieurs.
Les textes, graduations et logos sont dessines en vectoriel par l'editeur (rien dans le fond).

Usage : python3 tools/make_art.py            -> assets/*.png + tools/layout.json
"""
import os, json, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageChops
from scipy.ndimage import distance_transform_edt, gaussian_filter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KIT = os.path.join(ROOT, "assets", "kit2")
OUT = os.path.join(ROOT, "assets")
S = 2                           # sur-echantillonnage du rendu
W, H = 1235, 1800
CW, CH = W * S, H * S
LX, LY, LZ = -0.5, -0.5, 0.7071  # lumiere (repere ecran)
DY = 1.59                       # decalage vertical maquette -> image

# ------------------------------------------------------------------ reperes (px image, d'apres la maquette)
L = dict(
    body=(25.0, 0.0, 1210.0, 1800.0), body_r=58.5, bevel=28.0,
    jack_y=1014.89 - DY, jack_len=175.0, jack_w=25.0, jack_scale=1.2,   # jacks +20 % (23 nov. 2026)
    knob_x=[277.5, 617.5, 957.5], knob_y=364.89 - DY, knob_r=117.5,
    screen=(307.25, 980.89 - DY, 927.75, 1048.89 - DY), screen_r=34.0,
    led_x=617.5, led_y=1199.89 - DY, led_r=29.0,
    learn_x=990.0, learn_y=1263.49 - DY, learn_r=62.5,
    slot=(212.25, 1198.84 - DY, 277.75, 1325.33 - DY), slot_r=32.75,
    fs_x=617.54, fs_y=1478.24 - DY, fs_hex_w=330.41 * 0.7, fs_r=108.5 * 0.7,   # footswitch -30 % (23 nov. 2026)
)
CUT = 3.0   # largeur des decoupes (000000) autour de l'ecran, de la LED et du switch

def load(n):
    return Image.open(os.path.join(KIT, n)).convert("RGBA")

def jack_src():
    return Image.open(os.path.join(ROOT, "assets", "kit", "jack_photo.png")).convert("RGBA")

def rrect_mask(box, r, grow=0.0, size=(CW, CH)):
    m = Image.new("L", size, 0)
    x0, y0, x1, y1 = box
    ImageDraw.Draw(m).rounded_rectangle([(x0 - grow) * S, (y0 - grow) * S, (x1 + grow) * S - 1, (y1 + grow) * S - 1],
                                        (r + grow) * S, fill=255)
    return m

def circle_mask(cx, cy, r, size=(CW, CH)):
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S - 1, (cy + r) * S - 1], fill=255)
    return m

def to_np(m):
    return np.array(m).astype(np.float32) / 255.0

# ------------------------------------------------------------------ boitier gris poudre + bevel rond de 28 px
def enclosure():
    x0, y0, x1, y1 = L["body"]
    outer = rrect_mask(L["body"], L["body_r"])
    om = to_np(outer)
    pd = 8 * S                                                     # marge : le haut et le bas touchent le bord de l'image
    d = distance_transform_edt(np.pad(om > 0.5, pd))[pd:-pd, pd:-pd] / S   # distance au bord (px image)
    t = np.clip(d / L["bevel"], 0, 1)
    # profil quart de rond : h = sqrt(1 - (1 - t)^2) * hauteur
    hgt = L["bevel"] * 0.95
    hprof = np.sqrt(np.clip(1 - (1 - t) ** 2, 0, 1)) * hgt
    gy, gx = np.gradient(gaussian_filter(hprof, 0.8 * S))
    gx *= S; gy *= S                                               # pente par px image
    gx = np.clip(gx, -3, 3); gy = np.clip(gy, -3, 3)
    nx, ny, nz = -gx, -gy, np.ones_like(gx)
    nn = np.sqrt(nx * nx + ny * ny + nz * nz)
    shade = (nx * LX + ny * LY + nz * LZ) / nn / LZ                 # 1 = face plane
    # reflet speculaire doux sur le bevel (gris poudre satine)
    hx, hy, hz = LX, LY, LZ + 1.0
    hn = math.sqrt(hx * hx + hy * hy + hz * hz)
    spec = np.clip((nx * hx + ny * hy + nz * hz) / nn / hn, 0, 1) ** 30 * 55.0
    spec *= (t < 0.999)

    yy, xx = np.mgrid[0:CH, 0:CW].astype(np.float32) / S
    base = np.array([46, 48, 51], np.float32)
    tt = ((xx - x0) / (x1 - x0) + yy / H) / 2.0                     # lumiere de facade a 45 deg (haut gauche)
    gain = 1.10 - 0.24 * np.clip(tt, 0, 1)
    band = 12.0 * np.exp(-(((xx - x0) / (x1 - x0) + yy / H - 0.62) / 0.22) ** 2)
    img = base[None, None, :] * (gain * np.clip(shade, 0.15, 2.3))[..., None] + band[..., None] + spec[..., None]
    img += powder_relief()[..., None]
    img = np.clip(img, 0, 255)
    out = np.dstack([img, om * 255]).astype(np.uint8)
    return Image.fromarray(out, "RGBA"), outer

def powder_relief(amp=6.0):
    """Peinture poudree : relief fin eclaire du haut a gauche, plus quelques paillettes."""
    rng = np.random.default_rng(11)
    n = rng.normal(0, 1, (CH, CW)).astype(np.float32)
    h = gaussian_filter(n, 1.1 * S) + gaussian_filter(n, 2.6 * S) * 1.6 + gaussian_filter(n, 0.5 * S) * 0.3
    h /= h.std()
    gy, gx = np.gradient(h)
    k = 1.3
    nx, ny, nz = -gx * k, -gy * k, np.ones_like(h)
    nn = np.sqrt(nx * nx + ny * ny + nz * nz)
    dot = (nx * LX + ny * LY + nz * LZ) / nn
    shade = (dot - LZ) * amp * 3.0
    sp = rng.random((CH, CW)).astype(np.float32)
    shade += np.where(sp > 0.9985, 14.0, 0.0) * np.clip(dot, 0, 1)
    return shade

# ------------------------------------------------------------------ decoupes (trous en profondeur)
def recess(canvas, hole, floor=(10, 10, 11)):
    """Trou dans la tole : fond sombre, parois eclairees selon la lumiere, levre claire en bas a droite."""
    hm = to_np(hole)
    d = distance_transform_edt(hm > 0.5) / S
    gy, gx = np.gradient(gaussian_filter(d, 0.7 * S))
    gl = np.sqrt(gx * gx + gy * gy) + 1e-6
    gx /= gl; gy /= gl                                              # vers l'interieur du trou
    wall = np.clip(1 - d / CUT, 0, 1) * (hm > 0.5)
    nwx, nwy, nwz = gx, gy, 0.55                                    # paroi : normale vers le centre du trou
    nn = np.sqrt(nwx ** 2 + nwy ** 2 + nwz ** 2)
    lit = np.clip((nwx * LX + nwy * LY + nwz * LZ) / nn, 0, 1)
    arr = np.array(canvas).astype(np.float32)
    col = np.array(floor, np.float32)
    wallc = 18 + 70 * lit
    inner = (hm > 0.5).astype(np.float32)
    rgb = col[None, None, :] * (1 - wall[..., None]) + wallc[..., None] * wall[..., None]
    arr[..., :3] = arr[..., :3] * (1 - inner[..., None]) + rgb * inner[..., None]
    # levre : arete du trou, claire cote lumiere (bas droite), sombre en haut a gauche
    lip = np.clip(1 - np.abs(d - 0.4) / 1.1, 0, 1) * (hm > 0.5)
    lipd = gx * LX + gy * LY                                        # > 0 en bas a droite
    arr[..., :3] += (np.clip(lipd, 0, 1) * 95 * lip)[..., None]
    arr[..., :3] -= (np.clip(-lipd, 0, 1) * 25 * lip)[..., None]
    # occlusion autour du trou sur la facade
    ao = gaussian_filter(hm, 3.0 * S) * (1 - hm)
    arr[..., :3] *= (1 - 0.35 * ao)[..., None]
    arr = np.clip(arr, 0, 255)
    return Image.fromarray(arr.astype(np.uint8), "RGBA")

def lip_shadow(hole, off=5.0, blur=3.0, op=0.75):
    """Ombre portee par l'arete haut gauche du trou sur ce qui est dedans (a poser au-dessus des pieces)."""
    hm = hole
    shifted = ImageChops.offset(hm, int(off * S), int(off * S))
    sh = ImageChops.subtract(hm, shifted).filter(ImageFilter.GaussianBlur(blur * S))
    sh = ImageChops.multiply(sh, hm)
    lay = Image.new("RGBA", (CW, CH), (0, 0, 0, 0))
    lay.putalpha(sh.point(lambda v: int(v * op)))
    return lay

# ------------------------------------------------------------------ ombres des pieces posees sur la facade
def place(canvas, piece, cx, cy, shadow=True, off=8.0, blur=11.0, op=0.72, ao=0.55, contact=0.7):
    """Pose une piece centree en (cx, cy) (px image) avec ombre portee a 45 deg vers le bas a droite + occlusion."""
    pad = int((blur * 3 + off + 8) * S + piece.width * 0.12)
    big = Image.new("RGBA", (piece.width + 2 * pad, piece.height + 2 * pad), (0, 0, 0, 0))
    big.alpha_composite(piece, (pad, pad))
    X = int(round(cx * S - big.width / 2)); Y = int(round(cy * S - big.height / 2))
    if shadow:
        a = big.getchannel("A")
        def lay(radius, opacity, dx):
            l = Image.new("RGBA", big.size, (0, 0, 0, 0))
            l.putalpha(a.filter(ImageFilter.GaussianBlur(radius)).point(lambda v: int(v * opacity)))
            canvas.alpha_composite(l, (X + int(dx), Y + int(dx)))
        lay(piece.width * 0.07, ao, 0)                              # occlusion
        lay(max(2, blur * 0.22 * S), contact, off * 0.2 * S)        # ombre de contact
        lay(blur * S, op, off * S)                                  # ombre portee
    canvas.alpha_composite(big, (X, Y))

def fit(img, width_px):
    """Recadre sur l'alpha puis reduit (jamais d'agrandissement) a width_px (px image) x S."""
    img = img.crop(img.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox())
    w = int(round(width_px * S))
    if w > img.width:
        print("  attention : agrandissement evite pour", img.size, "->", w)
        w = img.width
    return img.resize((w, int(round(img.height * w / img.width))), Image.LANCZOS)

# ------------------------------------------------------------------ ecran plastique noir (roughness 0,25)
def screen(canvas):
    x0, y0, x1, y1 = L["screen"]
    m = to_np(rrect_mask(L["screen"], L["screen_r"]))
    yy, xx = np.mgrid[0:CH, 0:CW].astype(np.float32) / S
    u = (xx - x0) / (x1 - x0); v = (yy - y0) / (y1 - y0)
    base = 14.0 + 6.0 * (1 - v)                                     # plastique noir
    # reflet large (rugosite 0,25) cote lumiere, en haut a gauche de l'ecran
    lobe = np.exp(-(((u - 0.22) / 0.30) ** 2 + ((v - 0.18) / 0.55) ** 2)) * 30.0
    # arete superieure / gauche qui accroche la lumiere
    d = distance_transform_edt(m > 0.5) / S
    gy, gx = np.gradient(gaussian_filter(d, 0.7 * S)); gl = np.sqrt(gx * gx + gy * gy) + 1e-6
    edge = np.clip(1 - d / 2.2, 0, 1) * np.clip((gx / gl) * -LX + (gy / gl) * -LY, 0, 1) * 70.0
    val = base + lobe + edge
    arr = np.array(canvas).astype(np.float32)
    for i, c in enumerate((1.0, 1.0, 1.06)):
        arr[..., i] = arr[..., i] * (1 - m) + np.clip(val * c, 0, 255) * m
    return Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), "RGBA")

# ------------------------------------------------------------------ LED / LEARN eclairees
PALE_BLUE = (140, 190, 255)

def led_lit(img):
    a = np.array(img).astype(np.float32)
    lum = a[..., :3].mean(2, keepdims=True) / 255.0
    n = a.shape[0]
    yy, xx = np.mgrid[0:n, 0:n]
    r = np.hypot(xx - n / 2, yy - n / 2) / (n / 2)
    core = np.clip(1 - r / 0.5, 0, 1)[..., None]
    col = np.array(PALE_BLUE, np.float32)[None, None, :]
    a[..., :3] = np.clip(col * (0.55 + 0.6 * lum) + 255 * core * 0.7, 0, 255)
    return Image.fromarray(a.astype(np.uint8), "RGBA")

def learn_lit():
    """Poussoir allume a la maniere de Bouton_noir_a_anneau_LED_blanc : lumiere de l'anneau teintee bleu pale."""
    off = np.array(load("Bouton_noir_a_diffuseur_gris_neutre.png")).astype(np.float32)
    on = np.array(load("Bouton_noir_a_anneau_LED_blanc.png")).astype(np.float32)
    light = np.clip(on[..., :3].mean(2) - off[..., :3].mean(2), 0, 255) / 255.0
    light = gaussian_filter(light, 1.0)
    tint = np.array(PALE_BLUE, np.float32) / 255.0
    out = off.copy()
    white = np.clip((light - 0.55) / 0.45, 0, 1)[..., None]       # coeur tres lumineux -> presque blanc
    add = light[..., None] * 255.0 * (tint[None, None, :] * (1 - white) + white)
    out[..., :3] = np.clip(off[..., :3] + add * 1.05, 0, 255)
    out[..., 3] = np.maximum(off[..., 3], on[..., 3])
    return Image.fromarray(out.astype(np.uint8), "RGBA")

def facade_glow(cx, cy, size, strength, mask, hole_r=0.0):
    """Lumiere recue par la facade : deux gaussiennes (tache + diffusion) qui retombent a zero
    bien avant le bord du calque (fenetre lissee), alpha tramee pour eviter les paliers."""
    yy, xx = np.mgrid[0:CH, 0:CW].astype(np.float32) / S
    r = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
    core = np.exp(-0.5 * (r / (size * 0.32)) ** 2)
    wide = np.exp(-0.5 * (r / (size * 0.95)) ** 2)
    ill = 0.62 * core + 0.38 * wide
    rmax = size * 2.6
    w = np.clip(1 - r / rmax, 0, 1)
    ill *= w * w * (3 - 2 * w)                                       # retombee douce jusqu'a zero
    ill *= strength * to_np(mask)
    if hole_r > 0:                                                   # pas de lumiere dans le logement / sur le chapeau
        t = np.clip((r - hole_r) / 6.0, 0, 1)
        ill *= t * t * (3 - 2 * t)
    rng = np.random.default_rng(5)
    a = np.clip(ill * 255 + rng.uniform(-0.5, 0.5, ill.shape), 0, 255)   # tramage
    g = np.zeros((CH, CW, 4), np.float32)
    g[..., 0], g[..., 1], g[..., 2] = PALE_BLUE
    g[..., 3] = a
    return Image.fromarray(g.astype(np.uint8), "RGBA")

# ------------------------------------------------------------------ composition
def half(im):
    return im.resize((im.width // S, im.height // S), Image.LANCZOS)

def crop_units(im, box):
    """Recadre une image du canevas (x S) sur une boite en px image ; renvoie l'image 1x... gardee a 2x."""
    x0, y0, x1, y1 = [int(round(v * S)) for v in box]
    return im.crop((x0, y0, x1, y1))

def main():
    os.makedirs(OUT, exist_ok=True)
    canvas, outer = enclosure()

    # decoupes : ecran, LED, switch
    hole_screen = rrect_mask(L["screen"], L["screen_r"], grow=CUT)
    hole_led = circle_mask(L["led_x"], L["led_y"], L["led_r"] + CUT)
    hole_slot = rrect_mask(L["slot"], L["slot_r"], grow=CUT)
    for h in (hole_screen, hole_led, hole_slot):
        canvas = recess(canvas, h)

    canvas = screen(canvas)
    canvas.alpha_composite(lip_shadow(hole_screen, off=4, blur=2.5, op=0.6))

    # LED eteinte dans son logement
    led = fit(load("Diode_Blanche_Custom_1.png"), L["led_r"] * 2)
    canvas.alpha_composite(led, (int(L["led_x"] * S - led.width / 2), int(L["led_y"] * S - led.height / 2)))
    canvas.alpha_composite(lip_shadow(hole_led, off=4, blur=2.5, op=0.7))

    # ombres + occlusion des potards (calques ronds : l'ombre ne depend pas de l'angle)
    crown = load("0_couronne.png")
    kscale = (L["knob_r"] * 2) / 793.0                              # diametre utile de la couronne = 793 px
    ksz = int(round(800 * kscale * S))
    kmask = crown.resize((ksz, ksz), Image.LANCZOS)
    kshadow = Image.new("RGBA", kmask.size, (0, 0, 0, 0)); kshadow.putalpha(kmask.getchannel("A"))
    for x in L["knob_x"]:
        place(canvas, kshadow, x, L["knob_y"], off=10, blur=13, op=0.78, ao=0.6, contact=0.75)
        # le disque d'ombre lui-meme est recouvert par le potard dans le plugin : on retire sa teinte noire
    # (le potard est dessine par le plugin par-dessus)

    # poussoir LEARN eteint
    btn = fit(load("Bouton_noir_a_diffuseur_gris_neutre.png"), L["learn_r"] * 2)
    place(canvas, btn, L["learn_x"], L["learn_y"], off=8, blur=10, op=0.72, ao=0.55, contact=0.7)

    # footswitch
    fs = fit(load("Bouton_poussoir_hexagonal_en_metal_brosse.png"), L["fs_hex_w"])
    place(canvas, fs, L["fs_x"], L["fs_y"], off=11, blur=14, op=0.75, ao=0.6, contact=0.75)

    # jacks exterieurs (60001B) : sans ombre ni occlusion ; agrandis de 20 % (30 px d'epaisseur),
    # la face coupee passe sous l'arete du boitier (5 px caches) pour garder 25 px de saillie visible
    j = jack_src()
    j = j.crop(j.getchannel("A").point(lambda v: 255 if v > 128 else 0).getbbox())
    jt = L["jack_w"] * L["jack_scale"]
    jh = int(round(jt * S)); jw = int(round(j.width * jh / j.height))
    j = j.resize((jw, jh), Image.LANCZOS)
    jr = j.rotate(-90, expand=True); jl = j.rotate(90, expand=True)   # face coupee contre le boitier, jamais de miroir
    under = Image.new("RGBA", (CW, CH), (0, 0, 0, 0))
    for im, x in ((jr, CW - jr.width), (jl, 0)):
        a = np.array(im).astype(np.float32)
        a[..., :3] *= np.linspace(1.08, 0.86, a.shape[0])[:, None, None]
        under.alpha_composite(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA"),
                              (int(x), int(L["jack_y"] * S - im.height / 2)))
    under.alpha_composite(canvas)
    canvas = under

    # ---- export du fond
    bg = half(canvas)
    bg.save(os.path.join(OUT, "background.png"), optimize=True)

    lay = {}
    # ---- switch : 2 images (haut = AUTO, bas = HOLD) dans le logement, avec l'ombre de la levre
    sx0, sy0, sx1, sy1 = L["slot"]
    pad = 8
    box = (sx0 - CUT - pad, sy0 - CUT - pad, sx1 + CUT + pad, sy1 + CUT + pad)
    frames = []
    for name in ("Switch_pos1.png", "Switch_pos2.png"):
        sw = load(name)
        sw = sw.crop(sw.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox())
        hh = int(round((sy1 - sy0 - 1.5) * S)); ww = int(round(sw.width * hh / sw.height))
        sw = sw.resize((ww, hh), Image.LANCZOS)
        c = Image.new("RGBA", (CW, CH), (0, 0, 0, 0))
        c.alpha_composite(sw, (int((sx0 + sx1) / 2 * S - ww / 2), int((sy0 + sy1) / 2 * S - hh / 2)))
        c.alpha_composite(lip_shadow(hole_slot, off=5, blur=3, op=0.7))
        frames.append(crop_units(c, box))
    fw, fh = frames[0].size
    strip = Image.new("RGBA", (fw, fh * 2), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        strip.alpha_composite(f, (0, i * fh))
    strip.save(os.path.join(OUT, "switch_strip.png"), optimize=True)
    lay["switch_box"] = [v / 2 for v in box]

    # ---- LED allumee (lentille, 2x) + lumiere recue par la facade
    lit = led_lit(led)
    lsz = int(L["led_r"] * 2 * S * 1.2)
    on = Image.new("RGBA", (lsz, lsz), (0, 0, 0, 0)); on.alpha_composite(lit, ((lsz - lit.width) // 2, (lsz - lit.height) // 2))
    on.save(os.path.join(OUT, "led_on.png"))
    lay["led_on_size"] = lsz / S / 2

    def glow_export(cx, cy, size, strength, name, hole_r):
        g = half(facade_glow(cx, cy, size, strength, outer, hole_r))
        bb = g.getchannel("A").getbbox()
        g.crop(bb).save(os.path.join(OUT, name), optimize=True)
        return [bb[0] / 2, bb[1] / 2, (bb[2] - bb[0]) / 2, (bb[3] - bb[1]) / 2]
    lay["led_glow_box"] = glow_export(L["led_x"], L["led_y"], 70, 0.55 * 0.75, "led_glow.png", L["led_r"] + CUT)   # glow -25 %
    lay["learn_glow_box"] = glow_export(L["learn_x"], L["learn_y"], 95, 0.45, "learn_glow.png", L["learn_r"] * 0.86)

    # ---- poussoir LEARN allume (sans ombre : pose exactement sur le poussoir du fond)
    ll = fit(learn_lit(), L["learn_r"] * 2)
    ll.save(os.path.join(OUT, "learn_on.png"))
    lay["learn_on_size"] = [ll.width / S / 2, ll.height / S / 2]

    # ---- potard : calques Knobsmith copies tels quels (800 x 800, pivot au centre)
    for n in ("0_couronne.png", "1_centre.png", "2_reflet.png", "3_indicateur.png"):
        load(n).save(os.path.join(OUT, "knob_" + n.split("_", 1)[1]))
    lay["knob_box"] = 800 * kscale / 2                              # cote du carre du potard (unites)

    u = lambda v: v / 2
    lay.update(dict(width=617.5, height=900.0,
                    knob_x=[u(x) for x in L["knob_x"]], knob_y=u(L["knob_y"]), knob_r=u(L["knob_r"]),
                    screen=[u(v) for v in L["screen"]], led=[u(L["led_x"]), u(L["led_y"])],
                    learn=[u(L["learn_x"]), u(L["learn_y"]), u(L["learn_r"])],
                    fs=[u(L["fs_x"]), u(L["fs_y"]), u(L["fs_r"])], jack_y=u(L["jack_y"])))
    with open(os.path.join(ROOT, "tools", "layout.json"), "w") as f:
        json.dump(lay, f, indent=1)
    print(json.dumps(lay, indent=1))

if __name__ == "__main__":
    main()
