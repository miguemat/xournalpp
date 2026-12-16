#!/usr/bin/env python3
"""
Genera el paquete de figuras de ciencias de la biblioteca (resources/figures/<Categoría>/<Nombre>.xopp).

Cada figura es un archivo .xopp de una página con trazos vectoriales, que Xournal++ inserta con un clic.
Uso: python3 tools/aula/generar_figuras.py   (desde la raíz del repositorio)
"""
import gzip
import math
import os
import shutil

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "resources", "figures")

INK = "#202020ff"
BLUE = "#3a86d4ff"
LIQ = "#4a9be0ff"
RED = "#d62728ff"
ORANGE = "#ff8c1aff"
GREEN = "#2ca02cff"
GRAY = "#808080ff"


class Fig:
    def __init__(self):
        self.items = []

    def line(self, pts, color=INK, width=1.4, fill=None, closed=False):
        if closed:
            pts = list(pts) + [pts[0]]
        f = f' fill="{fill}"' if fill is not None else ""
        coords = " ".join(f"{x:.2f} {y:.2f}" for x, y in pts)
        self.items.append(f'<stroke tool="pen" color="{color}" width="{width}"{f}>{coords}</stroke>')

    def arc(self, cx, cy, r, a0, a1, n=None):
        """Points of an arc, angles in degrees, counterclockwise as on paper (y up)"""
        n = n or max(8, int(abs(a1 - a0) / 5))
        return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
                 cy - r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]

    def circle(self, cx, cy, r, color=INK, width=1.4, fill=None):
        self.line(self.arc(cx, cy, r, 0, 360, 72), color, width, fill)

    def ellipse(self, cx, cy, rx, ry, color=INK, width=1.4, fill=None):
        pts = [(cx + rx * math.cos(2 * math.pi * i / 72), cy + ry * math.sin(2 * math.pi * i / 72)) for i in range(73)]
        self.line(pts, color, width, fill)

    def rect(self, x, y, w, h, color=INK, width=1.4, fill=None):
        self.line([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], color, width, fill, closed=True)

    def arrow(self, a, b, color=INK, width=1.4, head=7):
        self.line([a, b], color, width)
        ang = math.atan2(b[1] - a[1], b[0] - a[0])
        for s in (1, -1):
            self.line([b, (b[0] - head * math.cos(ang + s * 0.42), b[1] - head * math.sin(ang + s * 0.42))], color, width)

    def text(self, x, y, s, size=11, color=INK):
        s = s.replace("&", "&amp;").replace("<", "&lt;")
        self.items.append(f'<text font="Sans" size="{size}" x="{x:.2f}" y="{y:.2f}" color="{color}">{s}</text>')

    def save(self, category, name):
        # page size from the coordinates
        xs, ys = [0], [0]
        import re
        for it in self.items:
            if it.startswith("<stroke"):
                v = list(map(float, re.search(r">([^<]*)<", it).group(1).split()))
                xs += v[0::2]
                ys += v[1::2]
            else:
                m = re.search(r'x="([^"]*)" y="([^"]*)"', it)
                xs += [float(m.group(1)) + 20]
                ys += [float(m.group(2)) + 16]
        w, h = max(xs) + 12, max(ys) + 12
        xml = (f'<?xml version="1.0" standalone="no"?>\n<xournal creator="xournalpp 1.3" fileversion="4">\n'
               f'<title>Xournal++ figure</title>\n<page width="{w:.2f}" height="{h:.2f}">'
               f'<background type="solid" color="#ffffffff" style="plain"/>\n<layer>\n'
               + "\n".join(self.items) + "\n</layer>\n</page>\n</xournal>\n")
        folder = os.path.join(OUT, category)
        os.makedirs(folder, exist_ok=True)
        with gzip.open(os.path.join(folder, name + ".xopp"), "wb") as f:
            f.write(xml.encode("utf-8"))


def graduations(f, x, y0, y1, n, length=6):
    for i in range(1, n):
        y = y0 + (y1 - y0) * i / n
        f.line([(x, y), (x + (length if i % 2 else length * 1.7), y)], GRAY, 0.8)


# ---------------------------------------------------------------- Laboratorio
def lab():
    c = "Laboratorio"
    f = Fig()  # vaso de precipitado
    f.line([(14, 12), (20, 18), (20, 104), (80, 104), (80, 18), (84, 14)])
    f.line([(21, 60), (79, 60), (79, 103), (21, 103)], LIQ, 0.6, fill=110, closed=True)
    graduations(f, 22, 30, 100, 7)
    f.save(c, "Vaso de precipitado")

    f = Fig()  # Erlenmeyer
    f.line([(40, 10), (40, 44), (10, 110), (90, 110), (60, 44), (60, 10)])
    f.line([(36, 10), (64, 10)])
    f.line([(24.5, 80), (75.5, 80), (89, 109), (11, 109)], LIQ, 0.6, fill=110, closed=True)
    f.save(c, "Matraz Erlenmeyer")

    f = Fig()  # tubo de ensayo
    pts = [(20, 10), (20, 100)] + f.arc(30, 100, 10, 180, 360)[1:] + [(40, 10)]
    f.line(pts)
    f.line([(20.5, 70), (39.5, 70)] + f.arc(30, 100, 9.5, 0, -180)[1:], LIQ, 0.6, fill=110, closed=True)
    f.save(c, "Tubo de ensayo")

    f = Fig()  # probeta
    f.line([(26, 10), (30, 14), (30, 120), (50, 120), (50, 14), (54, 10)])
    f.line([(16, 120), (64, 120), (64, 126), (16, 126)], closed=True)
    f.line([(31, 60), (49, 60), (49, 119), (31, 119)], LIQ, 0.6, fill=110, closed=True)
    graduations(f, 31, 20, 118, 10, 5)
    f.save(c, "Probeta")

    f = Fig()  # balón de fondo redondo
    a = math.degrees(math.asin(9 / 32))
    pts = [(41, 10), (41, 50 - 32 * math.cos(math.radians(a)) + 2)]
    pts = [(41, 10), (41, 21)] + f.arc(50, 52, 32, 90 + a, 360 + 90 - a)[1:] + [(59, 10)]
    f.line(pts)
    f.line([(37, 10), (63, 10)])
    f.line(f.arc(50, 52, 31, 200, 340), LIQ, 0.6, fill=110)
    f.save(c, "Balón de fondo redondo")

    f = Fig()  # matraz aforado
    a = math.degrees(math.asin(6 / 28))
    f.line([(44, 10), (44, 70)] + f.arc(50, 96, 28, 90 + a, 360 + 90 - a)[1:] + [(56, 70), (56, 10)])
    f.line([(40, 10), (60, 10)])
    f.line([(43, 40), (57, 40)], RED, 1.0)
    f.line(f.arc(50, 96, 27, 190, 350), LIQ, 0.6, fill=110)
    f.save(c, "Matraz aforado")

    f = Fig()  # mechero Bunsen
    f.line([(20, 120), (80, 120), (74, 110), (26, 110)], closed=True)
    f.rect(44, 50, 12, 60)
    f.line([(44, 90), (36, 90), (36, 96), (44, 96)])
    f.line([(50, 48), (42, 30), (50, 8), (58, 30), (50, 48)], ORANGE, 1.2, fill=90)
    f.line([(50, 46), (46, 34), (50, 22), (54, 34), (50, 46)], BLUE, 1.0, fill=90)
    f.save(c, "Mechero Bunsen")

    f = Fig()  # embudo
    f.line([(10, 10), (46, 60), (46, 110)])
    f.line([(90, 10), (54, 60), (54, 110)])
    f.line([(10, 10), (90, 10)])
    f.save(c, "Embudo")

    f = Fig()  # termómetro
    j = math.degrees(math.acos(6 / 10))
    f.line([(24, 100), (24, 12)] + f.arc(30, 12, 6, 180, 0)[1:] + [(36, 100)] + f.arc(30, 108, 10, j, -180 - j)[1:])
    f.circle(30, 108, 7, RED, 0.6, fill=200)
    f.line([(28, 102), (32, 102), (32, 50), (28, 50)], RED, 0.6, fill=200, closed=True)
    for i in range(9):
        y = 92 - i * 9
        f.line([(37, y), (43 if i % 2 else 46, y)], GRAY, 0.8)
    f.save(c, "Termómetro")

    f = Fig()  # pipeta
    f.line([(28, 10), (28, 40), (22, 52), (22, 82), (28, 94), (28, 126), (30, 132), (32, 126), (32, 94), (38, 82),
            (38, 52), (32, 40), (32, 10)])
    f.line([(27, 26), (33, 26)], RED, 1.0)
    f.save(c, "Pipeta")


# ---------------------------------------------------------------- Circuitos
def circuits():
    c = "Circuitos"
    f = Fig()
    f.line([(10, 30), (35, 30)]); f.rect(35, 22, 40, 16); f.line([(75, 30), (100, 30)])
    f.text(48, 4, "R")
    f.save(c, "Resistencia")

    f = Fig()
    f.line([(10, 40), (46, 40)]); f.line([(46, 22), (46, 58)]); f.line([(56, 31), (56, 49)], width=3)
    f.line([(56, 40), (92, 40)]); f.text(36, 6, "+", 12); f.text(60, 6, "−", 12)
    f.save(c, "Pila")

    f = Fig()
    f.line([(10, 40), (36, 40)])
    for x in (36, 56):
        f.line([(x, 22), (x, 58)]); f.line([(x + 10, 31), (x + 10, 49)], width=3)
    f.line([(46, 40), (56, 40)], width=1.0); f.line([(66, 40), (92, 40)])
    f.save(c, "Batería")

    f = Fig()
    f.line([(10, 40), (36, 40)]); f.circle(50, 40, 14)
    d = 14 / math.sqrt(2)
    f.line([(50 - d, 40 - d), (50 + d, 40 + d)]); f.line([(50 - d, 40 + d), (50 + d, 40 - d)])
    f.line([(64, 40), (90, 40)])
    f.save(c, "Bombilla")

    f = Fig()
    f.line([(10, 40), (36, 40)]); f.circle(38, 40, 2, fill=255); f.line([(38, 40), (68, 24)])
    f.circle(70, 40, 2, fill=255); f.line([(72, 40), (96, 40)])
    f.save(c, "Interruptor")

    for name, letter in (("Amperímetro", "A"), ("Voltímetro", "V"), ("Galvanómetro", "G")):
        f = Fig()
        f.line([(10, 40), (36, 40)]); f.circle(50, 40, 14); f.line([(64, 40), (90, 40)])
        f.text(45, 31, letter, 13)
        f.save(c, name)

    f = Fig()
    f.line([(10, 40), (45, 40)]); f.line([(45, 22), (45, 58)], width=2); f.line([(55, 22), (55, 58)], width=2)
    f.line([(55, 40), (90, 40)])
    f.save(c, "Condensador")

    f = Fig()
    f.line([(40, 10), (40, 40)]); f.line([(22, 40), (58, 40)]); f.line([(28, 48), (52, 48)]); f.line([(34, 56), (46, 56)])
    f.save(c, "Tierra")

    f = Fig()
    f.line([(10, 40), (36, 40)]); f.circle(50, 40, 14); f.line([(64, 40), (90, 40)])
    f.line([(40 + i * 0.5, 40 - 6 * math.sin(i / 20 * 2 * math.pi)) for i in range(41)])
    f.save(c, "Fuente de corriente alterna")

    f = Fig()
    f.line([(10, 40), (40, 40)]); f.line([(40, 26), (40, 54), (62, 40)], closed=True, fill=0); f.line([(62, 26), (62, 54)])
    f.line([(62, 40), (92, 40)])
    f.save(c, "Diodo")

    f = Fig()
    f.line([(10, 40), (36, 40)]); f.circle(50, 40, 14); f.line([(64, 40), (90, 40)])
    f.arrow((50, 50), (50, 30), width=1.2, head=5)
    f.save(c, "Fuente de corriente")


# ---------------------------------------------------------------- Mecánica
def mechanics():
    c = "Mecánica"
    f = Fig()  # plano inclinado con bloque
    f.line([(10, 110), (170, 110), (170, 30)], closed=True)
    ang = math.atan2(80, 160)
    f.line(f.arc(10, 110, 26, 0, math.degrees(ang)), INK, 1.0)
    f.text(40, 94, "θ", 11)
    ux, uy = math.cos(ang), -math.sin(ang)
    nx, ny = -uy, ux
    nx, ny = math.sin(ang), math.cos(ang)
    bx, by = 10 + 80 * ux, 110 + 80 * uy
    p0 = (bx, by)
    p1 = (bx + 34 * ux, by + 34 * uy)
    p2 = (p1[0] - 26 * nx, p1[1] - 26 * ny)
    p3 = (bx - 26 * nx, by - 26 * ny)
    f.line([p0, p1, p2, p3], BLUE, 1.4, fill=60, closed=True)
    for i in range(9):
        x = 14 + i * 18
        f.line([(x, 110), (x - 6, 118)], GRAY, 0.8)
    f.save(c, "Plano inclinado")

    f = Fig()  # polea
    f.rect(10, 10, 80, 8, fill=60)
    f.line([(50, 18), (50, 40)])
    f.circle(50, 52, 18); f.circle(50, 52, 3, fill=255)
    f.line([(32, 52), (32, 110)]); f.line([(68, 52), (68, 90)])
    f.rect(22, 110, 20, 18, BLUE, fill=60); f.rect(58, 90, 20, 18, RED, fill=60)
    f.save(c, "Polea")

    f = Fig()  # resorte
    f.line([(14, 10), (14, 70)], width=2)
    for i in range(6):
        f.line([(14, 16 + i * 10), (6, 24 + i * 10)], GRAY, 0.8)
    pts = [(14, 40), (26, 40)]
    for i in range(10):
        pts.append((30 + i * 8, 30 if i % 2 == 0 else 50))
    pts += [(110, 40), (120, 40)]
    f.line(pts)
    f.rect(120, 26, 28, 28, BLUE, fill=60)
    f.line([(10, 70), (160, 70)])
    f.save(c, "Resorte")

    f = Fig()  # péndulo
    f.rect(20, 10, 80, 6, fill=60)
    ang = math.radians(25)
    L = 90
    bx, by = 60 + L * math.sin(ang), 16 + L * math.cos(ang)
    f.line([(60, 16), (bx, by)])
    f.line([(60, 16), (60, 16 + L + 10)], GRAY, 0.8)
    f.line(f.arc(60, 16, 34, -90, -90 + 25), INK, 0.9)
    f.text(64, 52, "θ", 11)
    f.circle(bx, by, 9, RED, fill=150)
    f.save(c, "Péndulo")

    f = Fig()  # bloque con fuerzas
    f.line([(10, 100), (150, 100)])
    f.rect(55, 70, 50, 30, BLUE, fill=60)
    f.arrow((80, 70), (80, 30), GREEN); f.text(84, 26, "N", 11, GREEN)
    f.arrow((80, 100), (80, 140), RED); f.text(84, 134, "P", 11, RED)
    f.arrow((105, 85), (145, 85), INK); f.text(140, 66, "F", 11)
    f.arrow((55, 95), (20, 95), ORANGE); f.text(14, 76, "f", 11, ORANGE)
    f.save(c, "Bloque con fuerzas")

    f = Fig()  # carro
    f.rect(20, 40, 80, 30, BLUE, fill=60)
    f.circle(38, 78, 9); f.circle(82, 78, 9)
    f.line([(10, 87), (120, 87)])
    f.arrow((100, 30), (130, 30)); f.text(126, 12, "v", 11)
    f.save(c, "Carro")

    f = Fig()  # ejes xyz
    o = (64, 80)
    f.arrow(o, (144, 80)); f.text(146, 70, "y", 12)
    f.arrow(o, (64, 10)); f.text(68, 4, "z", 12)
    f.arrow(o, (26, 116)); f.text(12, 108, "x", 12)
    f.save(c, "Ejes x y z")

    f = Fig()  # sistema de referencia plano
    f.arrow((20, 100), (130, 100)); f.text(132, 92, "x", 12)
    f.arrow((20, 100), (20, 10)); f.text(26, 4, "y", 12)
    f.text(8, 100, "O", 11)
    f.save(c, "Ejes x y")


# ---------------------------------------------------------------- Óptica
def optics():
    c = "Óptica"
    f = Fig()
    f.line([(40, 10), (40, 110)]); f.line([(32, 20), (40, 10), (48, 20)]); f.line([(32, 100), (40, 110), (48, 100)])
    f.line([(4, 60), (120, 60)], GRAY, 0.8)
    f.text(76, 62, "F", 10); f.circle(80, 60, 1.6, fill=255)
    f.save(c, "Lente convergente")

    f = Fig()
    f.line([(40, 10), (40, 110)]); f.line([(32, 2), (40, 10), (48, 2)]); f.line([(32, 118), (40, 110), (48, 118)])
    f.line([(4, 60), (120, 60)], GRAY, 0.8)
    f.save(c, "Lente divergente")

    f = Fig()
    f.line([(40, 10), (40, 110)], width=2.4)
    for i in range(10):
        f.line([(42, 14 + i * 10), (50, 6 + i * 10)], GRAY, 0.8)
    f.arrow((4, 30), (40, 60), RED); f.arrow((40, 60), (4, 90), RED)
    f.line([(40, 60), (110, 60)], GRAY, 0.8)
    f.save(c, "Espejo plano")

    f = Fig()
    f.line([(60, 10), (110, 100), (10, 100)], closed=True, fill=30, color=INK)
    f.arrow((0, 60), (35, 55), INK)
    f.line([(35, 55), (78, 58)], INK, 1.0)
    for i, col in enumerate((RED, ORANGE, "#e8d80cff", GREEN, BLUE, "#7b3fb5ff")):
        f.line([(78, 58), (128, 46 + i * 7)], col, 1.2)
    f.save(c, "Prisma")


# ---------------------------------------------------------------- Química
def chemistry():
    c = "Química"
    f = Fig()
    pts = [(50 + 30 * math.cos(math.radians(90 + 60 * i)), 50 - 30 * math.sin(math.radians(90 + 60 * i))) for i in range(6)]
    f.line(pts, closed=True); f.circle(50, 50, 18)
    f.save(c, "Benceno")

    f = Fig()
    f.circle(70, 70, 8, RED, fill=200)
    f.circle(70, 70, 28, GRAY, 0.8); f.circle(70, 70, 52, GRAY, 0.8)
    for a in (30, 210):
        f.circle(70 + 28 * math.cos(math.radians(a)), 70 - 28 * math.sin(math.radians(a)), 4, BLUE, fill=220)
    for a in (0, 90, 180, 270, 45, 135, 225, 315):
        f.circle(70 + 52 * math.cos(math.radians(a)), 70 - 52 * math.sin(math.radians(a)), 4, BLUE, fill=220)
    f.save(c, "Átomo de Bohr")

    f = Fig()
    f.circle(60, 40, 18, RED, fill=100); f.text(55, 32, "O", 12)
    for a in (-142.25, -37.75):
        x, y = 60 + 38 * math.cos(math.radians(a)), 40 - 38 * math.sin(math.radians(a))
        f.line([(60 + 18 * math.cos(math.radians(a)), 40 - 18 * math.sin(math.radians(a))),
                (x - 11 * math.cos(math.radians(a)), y + 11 * math.sin(math.radians(a)))])
        f.circle(x, y, 11, GRAY, fill=60); f.text(x - 4, y - 8, "H", 11)
    f.text(52, 80, "104,5°", 8)
    f.save(c, "Molécula de agua")

    f = Fig()
    f.line([(10, 30), (90, 30)]); f.line([(80, 24), (90, 30), (80, 36)])
    f.line([(90, 42), (10, 42)]); f.line([(20, 36), (10, 42), (20, 48)])
    f.save(c, "Equilibrio")


# ---------------------------------------------------------------- Matemática
def maths():
    c = "Matemática"
    f = Fig()  # transportador
    f.line(f.arc(80, 90, 70, 0, 180) + [(10, 90), (150, 90)][:1] + [(150, 90)])
    f.line([(10, 90), (150, 90)])
    for d in range(0, 181, 10):
        a = math.radians(d)
        r1 = 60 if d % 30 else 54
        f.line([(80 + 70 * math.cos(a), 90 - 70 * math.sin(a)), (80 + r1 * math.cos(a), 90 - r1 * math.sin(a))], INK, 0.8)
    f.circle(80, 90, 2, fill=255)
    f.save(c, "Transportador")

    f = Fig()
    f.line([(20, 110), (140, 110), (20, 20)], closed=True)
    f.line([(20, 98), (32, 98), (32, 110)], INK, 0.9)
    f.text(4, 56, "b", 11); f.text(74, 112, "a", 11); f.text(84, 50, "c", 11)
    f.save(c, "Triángulo rectángulo")

    f = Fig()
    f.circle(60, 60, 45); f.circle(60, 60, 1.8, fill=255)
    f.line([(60, 60), (60 + 45 * math.cos(math.radians(30)), 60 - 45 * math.sin(math.radians(30)))])
    f.text(78, 34, "r", 11); f.text(46, 60, "O", 10)
    f.save(c, "Circunferencia con radio")

    f = Fig()
    f.arrow((10, 60), (110, 20), BLUE, 1.6, 9); f.text(56, 14, "v⃗", 12, BLUE)
    f.save(c, "Vector")

    f = Fig()  # cubo en perspectiva
    a = [(20, 40), (80, 40), (80, 100), (20, 100)]
    b = [(x + 26, y - 22) for x, y in a]
    f.line(a, closed=True); f.line([b[0], b[1], b[2]]); f.line([b[2], b[3], b[0]], GRAY, 0.9)
    for p, q in zip(a, b):
        f.line([p, q], GRAY if p == a[3] else INK, 0.9 if p == a[3] else 1.4)
    f.save(c, "Cubo")


if __name__ == "__main__":
    shutil.rmtree(OUT, ignore_errors=True)
    lab()
    circuits()
    mechanics()
    optics()
    chemistry()
    maths()
    n = sum(len(fs) for _, _, fs in os.walk(OUT))
    print(f"{n} figuras en {os.path.abspath(OUT)}")
