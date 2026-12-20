"""Notice de Hush (NINE HANDS | DSP), en francais uniquement.

Usage : python3 tools/manual.py <dossier des captures 1235 x 1800> [sortie.pdf]
Captures attendues (HushTool shots) : shot_main.png, shot_learn.png, shot_status.png.
Couverture « minimale » (modele 6) : gabarit fixe commun a toutes les notices.
"""
import os, sys, re
from PIL import Image, ImageDraw, ImageFilter, ImageFont
import numpy as np
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Image as RLImage,
                                Table, TableStyle, PageBreak, KeepTogether, NextPageTemplate)
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_LEFT, TA_CENTER

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VERSION = re.search(r"project\(Hush VERSION ([0-9.]+)\)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)
SHOTS = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "design", "shots")
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "docs", f"Hush_Notice_FR_v{VERSION}.pdf")
WORK = "/tmp/hush_manual"
os.makedirs(WORK, exist_ok=True)
os.makedirs(os.path.dirname(OUT), exist_ok=True)

ACCENT = (70, 150, 255)
ACCENT_LIGHT = (150, 195, 255)
INK = colors.HexColor("#1b1d21")
GREY = colors.HexColor("#5d636b")

# ---------------------------------------------------------------- polices
FONTS = os.path.join(ROOT, "assets", "fonts")
def find_font(name):
    for d in [FONTS, "/usr/share/fonts/truetype/google-fonts", "/tmp"]:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    return None
pdfmetrics.registerFont(TTFont("Poppins", find_font("Poppins-Regular.ttf") or find_font("Poppins-Medium.ttf")))
pdfmetrics.registerFont(TTFont("Poppins-Medium", find_font("Poppins-Medium.ttf")))
pdfmetrics.registerFont(TTFont("Poppins-Bold", find_font("Poppins-Bold.ttf")))
from reportlab.pdfbase.pdfmetrics import registerFontFamily
registerFontFamily("Poppins", normal="Poppins", bold="Poppins-Bold", italic="Poppins", boldItalic="Poppins-Bold")
registerFontFamily("Poppins-Medium", normal="Poppins-Medium", bold="Poppins-Bold", italic="Poppins-Medium", boldItalic="Poppins-Bold")
# Barlow Condensed ExtraBold (couverture) ; a defaut, Roboto Condensed ExtraBold
barlow = find_font("BarlowCondensed-ExtraBold.ttf")
NAME_FONT_FILE = barlow or "/tmp/RobotoCondensed-ExtraBold.ttf"
if not barlow and not os.path.exists(NAME_FONT_FILE):
    from fontTools.ttLib import TTFont as FT
    from fontTools.varLib import instancer
    f = FT("/usr/share/fonts/truetype/google-fonts/ofl/roboto/Roboto[wdth,wght].ttf")
    instancer.instantiateVariableFont(f, {"wdth": 75, "wght": 800}).save(NAME_FONT_FILE)
pdfmetrics.registerFont(TTFont("NameFont", NAME_FONT_FILE))
print("police du nom :", "Barlow Condensed ExtraBold" if barlow else "Roboto Condensed ExtraBold (Barlow absente)")

# logo officiel (PNG rendu du SVG v003 blanc) s'il est fourni
LOGO_WHITE = os.path.join(ROOT, "assets", "logo", "NineHandsLogoWhite.png")

# ---------------------------------------------------------------- images
def cover_pedal():
    """Pedale detouree (alpha de background.png) + reflet sur sol noir + halo doux de la couleur d'accent."""
    shot = Image.open(os.path.join(SHOTS, "shot_main.png")).convert("RGB")
    alpha = Image.open(os.path.join(ROOT, "assets", "background.png")).getchannel("A")
    ped = shot.copy(); ped.putalpha(alpha)
    W, H = ped.size
    pad_x, top, bot = int(W * 0.9), int(H * 0.25), int(H * 0.45)
    cw, ch = W + 2 * pad_x, H + top + bot
    canvas = Image.new("RGBA", (cw, ch), (0, 0, 0, 255))
    # halo tres doux qui retombe a zero avant les bords
    yy, xx = np.mgrid[0:ch, 0:cw].astype(np.float32)
    cx, cy = cw / 2, top + H * 0.5
    d = np.sqrt(((xx - cx) / (W * 1.25)) ** 2 + ((yy - cy) / (H * 0.9)) ** 2)
    halo = np.clip(1 - d, 0, 1) ** 2.2 * 0.20
    edge = np.minimum.reduce([xx / (cw * 0.12), (cw - xx) / (cw * 0.12), yy / (ch * 0.12), (ch - yy) / (ch * 0.12)])
    halo *= np.clip(edge, 0, 1)
    arr = np.zeros((ch, cw, 4), np.float32)
    for i in range(3):
        arr[..., i] = ACCENT[i] * halo
    arr[..., 3] = 255
    canvas = Image.fromarray(arr.astype(np.uint8), "RGBA")
    # reflet
    ref = ped.transpose(Image.FLIP_TOP_BOTTOM)
    ra = np.array(ref.getchannel("A")).astype(np.float32)
    fade = np.clip(1 - np.linspace(0, 1, H) / 0.38, 0, 1)[:, None] * 0.22
    ref.putalpha(Image.fromarray((ra * fade).astype(np.uint8)))
    ref = ref.filter(ImageFilter.GaussianBlur(2))
    canvas.alpha_composite(ref, (pad_x, top + H + 6))
    # ombre de contact
    sh = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(sh).ellipse([pad_x + W * 0.08, top + H - 14, pad_x + W * 0.92, top + H + 22], fill=170)
    shi = Image.new("RGBA", (cw, ch), (0, 0, 0, 0)); shi.putalpha(sh.filter(ImageFilter.GaussianBlur(18)))
    canvas.alpha_composite(shi)
    canvas.alpha_composite(ped, (pad_x, top))
    p = os.path.join(WORK, "cover_pedal.png")
    canvas.convert("RGB").save(p)
    return p, (cw, ch), (pad_x, top, W, H)

BADGES = [  # numero, position (px de la capture 1235 x 1800)
    (1, 150, 255), (2, 490, 255), (3, 830, 255),
    (4, 335, 1215), (5, 1085, 1190),
    (6, 255, 1013), (7, 690, 1198), (8, 830, 1365), (9, 1135, 1100), (9, 95, 1100),
]

def annotated():
    im = Image.open(os.path.join(SHOTS, "shot_main.png")).convert("RGBA")
    d = ImageDraw.Draw(im)
    f = ImageFont.truetype(find_font("Poppins-Bold.ttf"), 40)
    for n, x, y in BADGES:
        r = 32
        d.ellipse([x - r - 4, y - r - 4, x + r + 4, y + r + 4], fill=(255, 255, 255, 255))
        d.ellipse([x - r, y - r, x + r, y + r], fill=ACCENT + (255,))
        d.text((x, y + 1), str(n), font=f, fill=(255, 255, 255, 255), anchor="mm")
    p = os.path.join(WORK, "annotated.png")
    im.convert("RGB").save(p, quality=95)
    return p

def crop(name, box, out):
    im = Image.open(os.path.join(SHOTS, name)).convert("RGB").crop(box)
    p = os.path.join(WORK, out); im.save(p, quality=95)
    return p, im.size

# ---------------------------------------------------------------- styles
H1 = ParagraphStyle("h1", fontName="Poppins-Bold", fontSize=19, leading=24, textColor=INK, spaceBefore=4, spaceAfter=10)
H2 = ParagraphStyle("h2", fontName="Poppins-Bold", fontSize=12.5, leading=17, textColor=INK, spaceBefore=10, spaceAfter=4)
BODY = ParagraphStyle("b", fontName="Poppins", fontSize=9.6, leading=14.6, textColor=INK, spaceAfter=6)
SMALL = ParagraphStyle("s", parent=BODY, fontSize=8.4, leading=12.4, textColor=GREY)
CELL = ParagraphStyle("c", parent=BODY, fontSize=8.8, leading=12.6, spaceAfter=0)
CELLB = ParagraphStyle("cb", parent=CELL, fontName="Poppins-Medium")
BUL = ParagraphStyle("bul", parent=BODY, leftIndent=12, bulletIndent=2, spaceAfter=3)

def P(t, s=BODY): return Paragraph(t, s)
def B(t): return Paragraph(t, BUL, bulletText="\u2022")

def table(rows, widths, head=True):
    data = [[Paragraph(c, CELLB if (head and i == 0) or j == 0 else CELL) for j, c in enumerate(r)] for i, r in enumerate(rows)]
    t = Table(data, colWidths=widths, hAlign="LEFT")
    st = [("VALIGN", (0, 0), (-1, -1), "TOP"),
          ("LINEBELOW", (0, 0), (-1, -1), 0.4, colors.HexColor("#d9dde2")),
          ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 5),
          ("LEFTPADDING", (0, 0), (-1, -1), 4), ("RIGHTPADDING", (0, 0), (-1, -1), 6)]
    if head:
        st += [("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#eef3fb")),
               ("LINEBELOW", (0, 0), (-1, 0), 1.0, colors.Color(*[c / 255 for c in ACCENT]))]
    t.setStyle(TableStyle(st))
    return t

def heading(t):
    return Paragraph(t, H1)

# ---------------------------------------------------------------- pages
PW, PH = A4

def draw_cover(c, doc):
    c.saveState()
    c.setFillColorRGB(0, 0, 0); c.rect(0, 0, PW, PH, fill=1, stroke=0)
    acc = [v / 255 for v in ACCENT]
    c.setFillColorRGB(*acc); c.rect(0, 0, PW, 3 * mm, fill=1, stroke=0)
    # FRANCAIS : haut du texte a 18 mm
    c.setFillColorRGB(*[v / 255 for v in ACCENT_LIGHT])
    fs = 8.5
    cap = pdfmetrics.getFont("Poppins-Medium").face.ascent / 1000 * fs * 0.72
    c.setFont("Poppins-Medium", fs)
    c.drawCentredString(PW / 2, PH - 18 * mm - cap, "FRANÇAIS")
    # pedale : boitier + jacks 82 mm de haut, haut a 84 mm, centree
    p, (cw, ch), (px, pt, w, h) = COVER
    s = 82 * mm / h
    if w * s > 115 * mm: s = 115 * mm / w
    x0 = PW / 2 - (px + w / 2) * s
    y_top = PH - 84 * mm
    c.drawImage(p, x0, y_top + pt * s - ch * s, cw * s, ch * s)
    # nom : Barlow Condensed ExtraBold 30 pt, approche 15 pt, haut des lettres a 194 mm
    name = "HUSH"
    fs = 30; sp = 15
    face = pdfmetrics.getFont("NameFont").face
    capH = (getattr(face, "capHeight", 0) or face.ascent * 0.7) / 1000 * fs
    wtot = sum(pdfmetrics.stringWidth(ch_, "NameFont", fs) for ch_ in name) + sp * (len(name) - 1)
    t = c.beginText(); t.setFont("NameFont", fs); t.setCharSpace(sp)
    t.setTextOrigin(PW / 2 - wtot / 2, PH - 194 * mm - capH); t.setFillColorRGB(1, 1, 1); t.textOut(name)
    c.drawText(t)
    # mention courte : Poppins Regular 10 pt, approche 1,5 pt, #BDC4B8, haut a 208 mm
    sub = "Débruiteur temps réel"
    fs = 10; sp = 1.5
    capS = 0.70 * fs
    wtot = sum(pdfmetrics.stringWidth(ch_, "Poppins", fs) for ch_ in sub) + sp * (len(sub) - 1)
    t = c.beginText(); t.setFont("Poppins", fs); t.setCharSpace(sp)
    t.setTextOrigin(PW / 2 - wtot / 2, PH - 208 * mm - capS); t.setFillColor(colors.HexColor("#BDC4B8")); t.textOut(sub)
    c.drawText(t)
    # logo blanc 38 mm, bas a 22 mm du bas
    if os.path.exists(LOGO_WHITE):
        lw = 38 * mm; li = Image.open(LOGO_WHITE); lh = lw * li.height / li.width
        c.drawImage(LOGO_WHITE, PW / 2 - lw / 2, 22 * mm, lw, lh, mask="auto")
    else:  # provisoire tant que le SVG officiel n'est pas fourni
        fs = 10.5
        c.setFont("Poppins-Bold", fs); c.setFillColorRGB(1, 1, 1)
        c.drawCentredString(PW / 2, 22 * mm, "NINE HANDS | DSP")
    c.restoreState()

def draw_page(c, doc):
    c.saveState()
    acc = [v / 255 for v in ACCENT]
    c.setFillColorRGB(*acc); c.rect(20 * mm, PH - 14 * mm, 10 * mm, 1.2 * mm, fill=1, stroke=0)
    c.setFont("Poppins-Medium", 7.5); c.setFillColor(GREY)
    c.drawString(32 * mm, PH - 14 * mm, "HUSH  ·  NOTICE")
    c.drawRightString(PW - 20 * mm, 12 * mm, f"{doc.page}")
    c.drawString(20 * mm, 12 * mm, f"NINE HANDS | DSP  ·  Hush v{VERSION}")
    c.restoreState()

# ---------------------------------------------------------------- contenu
def story():
    S = []
    S.append(NextPageTemplate("page")); S.append(PageBreak())

    # 2. Presentation
    S.append(heading("Présentation"))
    S.append(P("<b>Hush</b> retire le bruit de fond de votre guitare en temps réel : le souffle des micros et des étages "
               "de gain, le buzz des micros simple bobinage, le ronflement du secteur à 50 Hz et ses harmoniques. "
               "Hush apprend d'abord l'empreinte de ce bruit, puis la soustrait bande par bande, environ 250 bandes de "
               "fréquence, en continu et même pendant que vous jouez."))
    S.append(P("<b>Ce n'est pas un noise gate.</b> Un noise gate coupe tout le son dès qu'il passe sous un seuil : il "
               "laisse passer le bruit avec les notes et il peut hacher les fins de notes. Hush ne coupe rien. Dans "
               "chaque bande, il garde ce qui dépasse l'empreinte du bruit (votre jeu) et atténue ce qui lui ressemble. "
               "Le bruit disparaît aussi sous les notes, et les queues de notes s'éteignent naturellement."))
    S.append(P("Hush n'est pas la copie d'une pédale existante : c'est un débruiteur spectral de studio, mis au format "
               "pédale pour être piloté au pied et en MIDI, comme les autres pédales NINE HANDS | DSP."))

    S.append(Paragraph("Installation", H1))
    S.append(table([
        ["Système", "Dossier du plugin"],
        ["Windows", "Copiez <b>Hush.vst3</b> (dossier <b>dist</b> après la compilation) dans "
                    "<b>C:\\Program Files\\Common Files\\VST3</b>."],
        ["macOS", "Copiez <b>Hush.vst3</b> dans <b>~/Library/Audio/Plug-Ins/VST3</b> "
                  "(binaire universel Apple Silicon et Intel)."],
    ], [30 * mm, 140 * mm]))
    S.append(Spacer(1, 6))
    S.append(P("Dans Reaper : <b>Options › Preferences › Plug-ins › VST › Re-scan</b>. Hush apparaît sous le nom "
               "<b>Hush (NINE HANDS | DSP)</b>, dans la catégorie Fx / Restoration."))
    S.append(PageBreak())

    # 4. Vue d'ensemble
    S.append(heading("Vue d'ensemble"))
    img = RLImage(ANNOT, width=86 * mm, height=86 * mm * 1800 / 1235)
    legend = [["", "Commande"]] + [[str(n), t] for n, t in [
        (1, "<b>reduction</b> : profondeur de la réduction"),
        (2, "<b>sensitivity</b> : frontière bruit / guitare"),
        (3, "<b>smooth</b> : lissage du traitement"),
        (4, "<b>auto / hold</b> : suivi automatique ou empreinte figée"),
        (5, "<b>learn</b> : apprentissage du bruit (s'allume en bleu pâle)"),
        (6, "Écran : presets et ligne d'état"),
        (7, "LED : effet actif, clignote pendant Learn"),
        (8, "Footswitch : marche / arrêt, appui long = Learn"),
        (9, "Entrée <b>in</b> à droite, sortie <b>out</b> à gauche"),
    ]]
    lt = Table([[Paragraph(f'<font color="#{ACCENT[0]:02x}{ACCENT[1]:02x}{ACCENT[2]:02x}"><b>{r[0]}</b></font>', CELL),
                 Paragraph(r[1], CELL)] for r in legend[1:]], colWidths=[7 * mm, 70 * mm])
    lt.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("BOTTOMPADDING", (0, 0), (-1, -1), 6),
                            ("LINEBELOW", (0, 0), (-1, -1), 0.4, colors.HexColor("#d9dde2"))]))
    S.append(Table([[img, lt]], colWidths=[92 * mm, 78 * mm], style=[("VALIGN", (0, 0), (-1, -1), "MIDDLE")]))
    S.append(PageBreak())

    # 5. Controles
    S.append(heading("Les commandes"))
    S.append(Paragraph("1 · reduction", H2))
    S.append(P("Profondeur maximale de la réduction, de 0 % (aucun effet) à 100 % (jusqu'à −40 dB). C'est un plancher : "
               "Hush n'atténue jamais une bande plus que cette valeur. Autour de 50 à 70 % (−20 à −28 dB), le bruit "
               "disparaît sans que le son paraisse « vide ». Par défaut : 60 %."))
    S.append(Paragraph("2 · sensitivity", H2))
    S.append(P("Règle où passe la frontière entre le bruit et votre jeu, en surestimant plus ou moins l'empreinte "
               "(de ×0,6 à ×4). Plus haut, Hush retire davantage, y compris un bruit qui varie un peu ; trop haut, il "
               "peut grignoter les attaques très douces et les harmoniques faibles. Montez-la jusqu'à ce que le souffle "
               "disparaisse, puis revenez légèrement en arrière. Par défaut : 45 %."))
    S.append(Paragraph("3 · smooth", H2))
    S.append(P("Lissage du traitement dans le temps et en fréquence. Il évite les petits artefacts « gazouillants » "
               "(bruit musical) que laisse un débruitage trop nerveux. Plus haut, le résidu de bruit est plus doux et "
               "plus régulier ; plus bas, Hush réagit plus vite. Le gain s'ouvre toujours immédiatement sur une attaque : "
               "smooth ne ralentit que la retombée. Par défaut : 40 %."))
    S.append(Paragraph("4 · auto / hold", H2))
    S.append(table([
        ["Position", "Fonctionnement"],
        ["auto (haut)", "Hush suit le bruit en continu : il cherche le niveau le plus bas de chaque bande sur les 3 dernières "
                        "secondes. L'empreinte s'adapte toute seule si le bruit change (micros, éclairage de scène). "
                        "Aucun Learn n'est nécessaire, mais il faut quelques secondes pour s'adapter au démarrage."],
        ["hold (bas)", "Hush utilise l'empreinte apprise avec LEARN et ne la change plus. C'est le mode le plus précis et "
                       "le plus stable. Sans empreinte apprise, Hush se comporte comme en auto."],
    ], [30 * mm, 140 * mm]))
    S.append(Spacer(1, 4))
    S.append(P("Cliquez sur la moitié haute du switch pour auto, sur la moitié basse pour hold.", SMALL))
    S.append(PageBreak())

    # LEARN
    S.append(heading("learn : apprendre le bruit"))
    lp, lsz = crop("shot_learn.png", (540, 1110, 1110, 1345), "learn_crop.png")
    S.append(Table([[[
        P("<b>1.</b> Mettez la guitare dans sa position de jeu, branchée comme d'habitude, avec le même micro."),
        P("<b>2.</b> Coupez le son des cordes : volume de la guitare à zéro, ou cordes étouffées de la main. "
          "Ne jouez rien."),
        P("<b>3.</b> Appuyez sur <b>learn</b> (5), ou restez 1 seconde sur le footswitch. Hush écoute le bruit pendant "
          "1,5 seconde : le poussoir s'allume en bleu pâle, la LED clignote et l'écran affiche "
          "<b>LEARNING NOISE</b> avec la progression."),
        P("<b>4.</b> L'écran affiche <b>NOISE PROFILE LEARNED</b> : l'empreinte est prête. Passez en hold pour "
          "l'utiliser telle quelle."),
        P("L'empreinte est enregistrée avec le projet Reaper et rechargée à son ouverture. Refaites un Learn quand vous "
          "changez de guitare, de micro ou de lieu."),
    ], RLImage(lp, width=62 * mm, height=62 * mm * lsz[1] / lsz[0])]], colWidths=[106 * mm, 64 * mm],
        style=[("VALIGN", (0, 0), (-1, -1), "TOP")]))

    S.append(Paragraph("Footswitch et LED", H2))
    S.append(B("<b>Appui court</b> : allume ou coupe Hush, dès l'appui. Le passage se fait en fondu de 20 ms, et le son "
               "coupé est retardé de la même latence que le son traité : aucune coupure ni effet de phase."))
    S.append(B("<b>Appui long (1 s)</b> : lance un Learn, sans changer l'état marche / arrêt. Pratique sur scène, au pied."))
    S.append(B("<b>LED</b> (bleu pâle) : allumée quand Hush est actif, éteinte en bypass, clignote pendant un Learn."))
    S.append(PageBreak())

    # MIDI
    S.append(heading("MIDI et pédale d'expression"))
    S.append(P("Aucun contrôleur MIDI n'est assigné d'usine : tout passe par le <b>MIDI Learn</b>. Clic droit sur une "
               "commande, puis <b>MIDI Learn</b>, puis bougez le contrôle de votre pédalier (M-Vave Chocolate Plus, "
               "pédale d'expression…). La ligne d'état confirme l'assignation (« MIDI CC 20 · Reduction »). "
               "<b>Clear MIDI</b> retire l'assignation. Les assignations sont enregistrées avec le projet."))
    S.append(table([
        ["Commande", "Comportement en MIDI"],
        ["reduction, sensitivity, smooth", "Pédale d'expression. La course de la pédale est apprise toute seule (0 et 100 % "
         "exacts même si elle n'envoie que 2 à 116), avec de petites zones mortes aux butées. Expression inversée par "
         "défaut : décochez <b>Invert pedal direction</b> (clic droit, MIDI) pour revenir au sens normal."],
        ["Footswitch (On)", "<b>Latching</b> (par défaut) : CC 64 ou plus = ON, en dessous = OFF. <b>Momentary</b> : "
         "chaque appui (CC 64 ou plus) bascule l'état. Choix dans le clic droit, menu <b>MIDI</b>."],
        ["auto / hold", "CC 64 ou plus = hold, en dessous = auto."],
        ["learn", "Un CC qui passe à 64 ou plus lance un Learn."],
    ], [48 * mm, 122 * mm]))
    S.append(Spacer(1, 6))
    S.append(P("<b>Clic droit sur la façade</b> : menu général de la pédale, dans le même style que toutes les "
               "pédales NINE HANDS | DSP. <b>Factory presets</b>, <b>Load user preset</b> et <b>Save user preset</b> "
               "(9 emplacements User 1 à 9) ; <b>Settings</b> : <b>Learn noise profile</b> et <b>Clear learned profile</b> ; "
               "<b>MIDI</b> : une ligne <b>Learn</b> par commande avec son CC, <b>Cancel MIDI learn</b>, "
               "<b>Clear all MIDI assignments</b>, le mode du footswitch MIDI et <b>Invert pedal direction</b> ; "
               "<b>Plugin size</b> ; <b>Glow intensity</b>. Clic droit sur une commande : MIDI Learn, Clear MIDI et "
               "Cancel MIDI learn pour cette commande."))
    S.append(P("Toutes les commandes sont aussi automatisables dans Reaper."))

    S.append(Paragraph("Fenêtre et ligne d'état", H1))
    sp, ssz = crop("shot_status.png", (290, 962, 945, 1064), "status_crop.png")
    S.append(RLImage(sp, width=100 * mm, height=100 * mm * ssz[1] / ssz[0]))
    S.append(Spacer(1, 6))
    S.append(B("<b>Ligne d'état</b> : dès qu'un réglage bouge (souris, MIDI, automation), elle prend la place de la barre "
               "de presets et affiche la valeur, puis s'efface au bout de 2,5 s. Un clic la fait disparaître tout de suite."))
    S.append(B("<b>Taille</b> : la fenêtre s'ouvre à <b>60 %</b> et ne peut pas être réduite en dessous. Clic droit, "
               "<b>Plugin size</b> : 60 %, 75 % ou 100 %, enregistré avec le projet ; <b>Default size</b> "
               "choisit la taille des nouvelles fenêtres. Le coin en bas à droite agrandit jusqu'à 150 %."))
    S.append(B("<b>Glow intensity</b> (clic droit) : intensité du halo de la LED et du poussoir learn, 25, 50, 75 ou 100 %, commune à toutes les fenêtres de Hush."))
    S.append(PageBreak())

    # Presets
    S.append(heading("Presets"))
    S.append(P("Cliquez sur le nom du preset pour ouvrir la liste, ou sur les flèches pour passer au précédent ou au "
               "suivant. Un astérisque après le nom signale un preset modifié."))
    S.append(table([
        ["Preset", "Reduction", "Sensitivity", "Smooth", "Mode", "Usage"],
        ["Studio Clean", "60 %", "45 %", "40 %", "hold", "Réglage de départ, propre et naturel, après un Learn."],
        ["Single Coil Hum", "70 %", "55 %", "45 %", "hold", "Micros simple bobinage : buzz et ronflement 50 Hz."],
        ["High Gain Hiss", "80 %", "60 %", "55 %", "auto", "Souffle des distorsions et des préamplis poussés."],
        ["Gentle Touch", "35 %", "35 %", "60 %", "hold", "Juste un peu moins de souffle, sans toucher au son clair."],
        ["Live Auto", "65 %", "50 %", "50 %", "auto", "Scène : s'adapte seul quand le bruit change."],
        ["Maximum Silence", "100 %", "80 %", "70 %", "hold", "Silence total entre les phrases, pour les parties très saturées."],
    ], [29 * mm, 21 * mm, 22 * mm, 17 * mm, 15 * mm, 66 * mm]))
    S.append(Spacer(1, 6))
    S.append(P("<b>Presets personnels</b> : clic droit, <b>Save user preset</b>, puis un emplacement de <b>User 1</b> à "
               "<b>User 9</b>. Les réglages sont enregistrés dans <b>Documents\\Nine Hands DSP\\Hush\\Presets</b> et se "
               "rappellent par <b>Load user preset</b>. L'empreinte apprise n'est pas dans le "
               "preset : elle reste attachée au projet."))

    S.append(Paragraph("Conseils d'utilisation", H1))
    S.append(B("<b>Place dans la chaîne Reaper</b> : en premier, avant les pédales de gain et avant Ampire et Impulse. "
               "Le bruit est retiré avant d'être amplifié par la distorsion, et Hush travaille sur un signal propre et "
               "stable. Pour le souffle produit par l'ampli simulé lui-même, ajoutez une seconde instance après Impulse."))
    S.append(B("<b>Learn dans les vraies conditions</b> : même guitare, même micro, même position face aux écrans et "
               "aux lumières. Le buzz d'un simple bobinage change quand vous tournez sur vous-même."))
    S.append(B("<b>Guitare 7 cordes en G et plus bas</b> : la fondamentale du G grave (49 Hz) tombe juste à côté du "
               "ronflement à 50 Hz. Si une empreinte contient beaucoup de ronflement, gardez sensitivity plutôt basse "
               "(30 à 45 %) pour ne pas amaigrir les notes graves, et vérifiez en jouant la corde à vide."))
    S.append(B("<b>Artefacts « gazouillants »</b> : montez smooth, ou baissez un peu sensitivity."))
    S.append(B("<b>Son étouffé ou sans attaque</b> : baissez sensitivity d'abord, puis reduction."))
    S.append(PageBreak())

    # Caracteristiques
    S.append(heading("Caractéristiques techniques"))
    S.append(table([
        ["", ""],
        ["Format", "VST3, Windows 10 / 11 (64 bits) et macOS 10.13 ou plus (Apple Silicon et Intel)"],
        ["Version", VERSION],
        ["Canaux", "Mono ou stéréo"],
        ["Traitement", "Analyse spectrale STFT, fenêtre racine de Hann, recouvrement 75 %. Gain de Wiener à rapport "
                       "signal / bruit a priori « decision-directed », plancher de réduction, lissage en fréquence et en temps"],
        ["Résolution", "512 points (257 bandes) jusqu'à 48 kHz, 1024 points (513 bandes) au-delà de 66 kHz"],
        ["Latence", "512 échantillons (10,7 ms à 48 kHz, 11,6 ms à 44,1 kHz) ; 1024 au-delà de 66 kHz. Compensée par le DAW"],
        ["Apprentissage", "1,5 s, empreinte moyennée, enregistrée avec le projet"],
        ["Mode auto", "Statistiques de minimum sur une fenêtre glissante de 3 s (12 sous-fenêtres de 0,25 s)"],
        ["Réduction", "0 à −40 dB"],
        ["Bypass", "Fondu de 20 ms, son sec retardé de la latence (sans effet de phase)"],
        ["MIDI", "MIDI Learn sur toutes les commandes, aucun CC par défaut"],
        ["Fenêtre", "60 % par défaut (minimum), 75 %, 100 %, jusqu'à 150 % ; rendu logiciel anti-gel sous Windows"],
    ], [34 * mm, 136 * mm], head=False))
    return S

# ---------------------------------------------------------------- construction
COVER = cover_pedal()
ANNOT = annotated()

doc = BaseDocTemplate(OUT, pagesize=A4, leftMargin=20 * mm, rightMargin=20 * mm, topMargin=22 * mm, bottomMargin=20 * mm,
                      title="Hush - Notice", author="NINE HANDS | DSP", subject="Notice de Hush (débruiteur temps réel)",
                      creator="NINE HANDS | DSP")
frame = Frame(20 * mm, 20 * mm, PW - 40 * mm, PH - 42 * mm, id="f", leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0)
cover_frame = Frame(0, 0, PW, PH, id="c")
doc.addPageTemplates([PageTemplate(id="cover", frames=[cover_frame], onPage=draw_cover),
                      PageTemplate(id="page", frames=[frame], onPage=draw_page)])
doc.build([Spacer(1, 1)] + story())
print("ok", OUT)
