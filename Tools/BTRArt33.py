"""Offline model export, uses the existing btr80 geometry builder without Blender."""
import math,struct,os
CITY=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','Content','City'))
COLORS = {
    "green":  0x4B553B,   # main armour green
    "green2": 0x39422E,   # darker panels, skirts, mantlet
    "dark":   0x2A2F25,   # grilles, smoke dischargers, details
    "rubber": 0x212320,   # tyres
    "metal":  0x3A3D34,   # hubs, barrel, mounts
    "glass":  0x24343A,   # windscreens, lamp lenses
    "red":    0x6E2A22,   # tail lamps
}
MATS = list(COLORS.keys())

# wheel axles (x, cm) and tyre size: real BTR-80 axle pitch ~1.25 m
AXLES = (270, 132, -92, -230)
WR, WH = 56, 17          # tyre radius / half width
WY = 122                 # wheel centre offset from centreline
BAND_Y = 142             # outer face of the armoured side belt


class Builder:
    """Collects quads/tris into one mesh object (world units: cm)."""

    def __init__(self, name):
        self.name = name
        self.faces = []          # ([verts], mat_name), CCW-outward winding

    # -- primitives
    def box(self, x, y, z, sx, sy, sz, mat):
        hx, hy, hz = sx / 2, sy / 2, sz / 2
        v = [(x-hx, y-hy, z-hz), (x+hx, y-hy, z-hz), (x+hx, y+hy, z-hz), (x-hx, y+hy, z-hz),
             (x-hx, y-hy, z+hz), (x+hx, y-hy, z+hz), (x+hx, y+hy, z+hz), (x-hx, y+hy, z+hz)]
        # faces: (bottom, top, -Y, +Y, -X, +X) with outward CCW winding
        for f in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (3, 7, 6, 2), (0, 4, 7, 3), (1, 2, 6, 5)):
            self.faces.append(([v[i] for i in f], mat))

    def cyl(self, axis, c, r, h, mat, seg=14):
        """Cylinder centred on c, half length h, along axis 'x'/'y'/'z'."""
        u = {"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}[axis]
        # ring basis chosen so a x b == -u, which keeps the winding outward
        a, b = {"x": ((0, 0, 1), (0, 1, 0)), "y": ((1, 0, 0), (0, 0, 1)), "z": ((0, 1, 0), (1, 0, 0))}[axis]

        def P(t, s):
            return (c[0] + u[0]*s*h + (a[0]*math.cos(t) + b[0]*math.sin(t))*r,
                    c[1] + u[1]*s*h + (a[1]*math.cos(t) + b[1]*math.sin(t))*r,
                    c[2] + u[2]*s*h + (a[2]*math.cos(t) + b[2]*math.sin(t))*r)

        ring = [[P(2*math.pi*i/seg, s) for i in range(seg)] for s in (-1, 1)]
        for i in range(seg):
            j = (i + 1) % seg
            self.faces.append(([ring[0][i], ring[1][i], ring[1][j], ring[0][j]], mat))
        cap = (c[0] - u[0]*h, c[1] - u[1]*h, c[2] - u[2]*h)
        cap2 = (c[0] + u[0]*h, c[1] + u[1]*h, c[2] + u[2]*h)
        for i in range(seg):
            j = (i + 1) % seg
            self.faces.append(([cap, ring[0][i], ring[0][j]], mat))     # -u cap
            self.faces.append(([cap2, ring[1][j], ring[1][i]], mat))    # +u cap

    def ring(self, axis, c, r0, r1, h, mat, seg=16):
        """Annulus (open ring) centred on c, half length h - arch trim, no caps."""
        u = {"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}[axis]
        a, b = {"x": ((0, 0, 1), (0, 1, 0)), "y": ((1, 0, 0), (0, 0, 1)), "z": ((0, 1, 0), (1, 0, 0))}[axis]

        def P(t, r, s):
            return (c[0] + u[0]*s*h + (a[0]*math.cos(t) + b[0]*math.sin(t))*r,
                    c[1] + u[1]*s*h + (a[1]*math.cos(t) + b[1]*math.sin(t))*r,
                    c[2] + u[2]*s*h + (a[2]*math.cos(t) + b[2]*math.sin(t))*r)

        ro = [[P(2*math.pi*i/seg, r1, s) for i in range(seg)] for s in (-1, 1)]
        ri = [[P(2*math.pi*i/seg, r0, s) for i in range(seg)] for s in (-1, 1)]
        for i in range(seg):
            j = (i + 1) % seg
            self.faces.append(([ro[0][i], ro[1][i], ro[1][j], ro[0][j]], mat))   # outer wall
            self.faces.append(([ri[0][j], ri[1][j], ri[1][i], ri[0][i]], mat))   # inner wall
            self.faces.append(([ro[1][i], ri[1][i], ri[1][j], ro[1][j]], mat))   # +u face
            self.faces.append(([ro[0][j], ri[0][j], ri[0][i], ro[0][i]], mat))   # -u face

    def profile(self, pts, y0, y1, mat):
        """Extrude a closed XZ polygon along Y. pts: CCW-outward in XZ.
        Caps are strip-triangulated (a vertex fan overflows into arch notches)."""
        n = len(pts)
        for i in range(n):
            j = (i + 1) % n
            x0, z0 = pts[i]
            x1, z1 = pts[j]
            self.faces.append(([(x0, y0, z0), (x0, y1, z0), (x1, y1, z1), (x1, y0, z1)], mat))
        for i in range(1, n - 1):
            # XZ-plane CCW loop yields a -Y normal, so the +Y cap runs backwards.
            self.faces.append(([(pts[0][0], y1, pts[0][1]), (pts[i+1][0], y1, pts[i+1][1]),
                                (pts[i][0], y1, pts[i][1])], mat))       # +Y cap
            self.faces.append(([(pts[0][0], y0, pts[0][1]), (pts[i][0], y0, pts[i][1]),
                                (pts[i+1][0], y0, pts[i+1][1])], mat))   # -Y cap

    def slab(self, p0, p1, p2, p3, y0, y1, mat):
        """Flat quad p0..p3 (XZ, tilted) extruded along Y - open lids, flaps."""
        self.faces.append(([p0, p1, p2, p3], mat))
        self.faces.append(([(p3[0], y1, p3[2]), (p2[0], y1, p2[2]),
                            (p1[0], y1, p1[2]), (p0[0], y1, p0[2])], mat))
        self.faces.append(([(p0[0], y0, p0[2]), (p1[0], y0, p1[2]),
                            (p2[0], y0, p2[2]), (p3[0], y0, p3[2])], mat))
        pts = (p0, p1, p2, p3)
        for i in range(4):
            j = (i + 1) % 4
            a, b = pts[i], pts[j]
            self.faces.append(([(a[0], y0, a[2]), (b[0], y0, b[2]),
                                (b[0], y1, b[2]), (a[0], y1, a[2])], mat))

    # -- output
    def write_bin(self, fname):
        groups = {}
        for (v, matname) in self.faces:
            n = len(v)
            tris = [(v[0], v[1], v[2]), (v[0], v[2], v[3])] if n == 4 else [(v[0], v[1], v[2])]
            for t in tris:
                groups.setdefault(matname, []).extend(t)
        path = os.path.join(CITY, fname + ".bin")
        with open(path, "wb") as f:
            for matname in sorted(groups):
                tri = groups[matname]
                f.write(struct.pack("<II", COLORS[matname], len(tri)))
                for k in range(0, len(tri), 3):
                    a, b, c = tri[k], tri[k+1], tri[k+2]
                    # engine normal = cross(v2-v0, v1-v0); (a,c,b) keeps it outward
                    for v in (a, c, b):
                        f.write(struct.pack("<fff", v[0]/100., v[1]/100., v[2]/100.))
        print("WROTE", fname, os.path.getsize(path)//1024, "KB sections=", len(groups))



COLORS.update(sand=0x98956e,moss=0x667052,black=0x111514,trim=0x89918b,light=0xdfd6b5,amber=0xc78333,cloth=0x474c50,vinyl=0x262c31,face=0x10151b,red=0xb63424)
# BTR-82A reference proportions: raised pointed prow, narrow roof, paired axles
PROW = [(452, 148), (424, 108), (330, 162), (210, 184), (-250, 184), (-330, 172), (-392, 110), (-392, 46), (330, 46)]
BELT = [(424, 120), (330, 164), (210, 180), (-250, 180), (-330, 170), (-392, 112)]


def quad(b, pts, mat):
    """Single flat facet, verts CCW as seen from outside."""
    b.faces.append((list(pts), mat))


def build_hull():
    b = Builder("BTRHull")
    rings = [(-392,112,85,152,80),(-320,141,106,178,52),(-225,143,99,186,47),(204,143,99,186,47),(320,142,107,163,53),(420,127,105,132,95),(452,100,95,122,113)]
    verts = []
    for x, w, h, roof, keel in rings:
        verts.append([(x,-.64*w,keel),(x,.64*w,keel),(x,.68*w,112),(x,w,120),(x,h,roof),(x,-h,roof),(x,-w,120),(x,-.68*w,112)])
    for i in range(len(rings)-1):
        a, d = verts[i], verts[i+1]
        for j in range(8):
            k = (j+1)%8
            mat = "green2" if j == 0 else "green"
            b.faces.append(([a[j],a[k],d[k],d[j]],mat))
    for ring, flip in [(verts[0],True),(verts[-1],False)]:
        for j in range(1,7):
            tri = [ring[0],ring[j],ring[j+1]]
            if flip: tri = tri[::-1]
            b.faces.append((tri,"green"))
    for s in (-1,1):
        b.box(20,s*125,91,91,18,60,"green2")
        b.box(20,s*125,55,91,18,12,"green2")
    # four separated large treaded wheels per side, spaced in pairs
    for s in (-1, 1):
        for x in AXLES:
            b.cyl("y", (x, s*WY, WR), WR, WH, "rubber", 32)
            for k in range(26):
                t = 2*math.pi*k/26
                b.box(x + 55*math.cos(t), s*WY, WR + 55*math.sin(t), 11, WH*2-4, 11, "rubber")
            b.cyl("y", (x, s*(WY+WH-2), WR), 32, 3, "metal", 12)
            b.cyl("y", (x, s*(WY+WH+1), WR), 10, 3, "dark", 8)
    # narrow raised roof cap with sloped shoulders
    b.box(-20, 0, 188, 430, 196, 10, "green")
    for s in (-1, 1):
        sh = [(206, s*132, 180), (-252, s*132, 180), (-252, s*98, 192), (206, s*98, 192)]
        quad(b, sh[::-1] if s < 0 else sh, "green")
    # Twin frontal windscreens closed and visible from the three-quarter camera.
    # Frames sit on the sloped prow; glass is offset clear of the frame face.
    a = math.radians(-32)
    ca, sa = math.cos(a), math.sin(a)
    for s in (-1, 1):
        y0, y1 = s*44 - 27, s*44 + 27
        hx0, hz0 = 244, 171
        px = lambda d: hx0 + d*ca
        pz = lambda d: hz0 + d*sa
        b.slab((px(0), 0, pz(0)), (px(58), 0, pz(58)), (px(58), 0, pz(58)+7), (px(0), 0, pz(0)+7), y0, y1, "green2")
        b.slab((px(5), 0, pz(5)+3), (px(53), 0, pz(53)+3), (px(53), 0, pz(53)+6), (px(5), 0, pz(5)+6), y0+6, y1-6, "glass")
        # Wiper arms attached at the lower frame edge.
        b.box(px(18)-2, s*44, pz(18)+7, 4, 4, 24, "dark")
        b.box(px(25)+5, s*44, pz(25)+12, 20, 3, 3, "dark")
    # driver hatch + periscope block behind the left windscreen
    b.box(190, -62, 194, 62, 66, 8, "green2")
    b.box(190, -62, 200, 50, 54, 6, "green")
    b.box(150, -62, 196, 14, 56, 10, "dark")
    # engine deck grilles: slatted louvers on the rear roof
    for i in range(5):
        b.box(-52 - i*38, 0, 194, 26, 176, 6, "dark")
    # troop roof hatches (two circles, centre-left)
    for s in (-1, 1):
        b.cyl("z", (30, s*52, 194), 26, 4, "green2", 12)
        b.cyl("z", (30, s*52, 199), 6, 3, "metal", 8)
    # stowed snorkel tube on the rear deck + raised stowage box at the tail
    b.cyl("x", (-300, -52, 194), 16, 62, "dark", 10)
    b.box(-290, 0, 182, 56, 120, 22, "green2")
    # rear door leaves, tail lamps, steps on the vertical tail plate
    for s in (-1, 1):
        b.box(-390, s*40, 100, 6, 66, 96, "green2")
        b.box(-394, s*40, 100, 4, 52, 80, "green")
        b.box(-392, s*104, 128, 8, 16, 14, "red")
        b.box(-396, s*60, 34, 14, 28, 8, "metal")
    # rear water jets: two big exhaust pipes on the tail plate
    for s in (-1, 1):
        b.ring("x", (-394, s*70, 74), 22, 30, 14, "green2", 20)
        b.cyl("x", (-404, s*70, 74), 21, 2, "black", 20)
    # Side belt: three firing ports and a wider crew door, all seated on the panel.
    for s in (-1, 1):
        for x in (104, 26, -52):
            b.box(x, s*(BAND_Y+1), 132, 42, 8, 28, "dark")
            b.box(x, s*(BAND_Y+6), 132, 32, 2, 20, "black")
            b.cyl("y", (x+13, s*(BAND_Y+9), 132), 6, 2, "metal", 10)
        b.box(-152, s*(BAND_Y+1), 126, 76, 8, 62, "green2")
        b.box(-152, s*(BAND_Y+6), 126, 62, 4, 50, "green")
        b.box(-152, s*(BAND_Y+9), 126, 38, 4, 5, "metal")
        b.box(-122, s*(BAND_Y+9), 138, 8, 4, 12, "metal")
        b.box(20, s*(BAND_Y+3), 162, 300, 5, 5, "metal")
    # Front fenders, prominent round headlights and protective cage guards.
    for s in (-1, 1):
        b.box(270, s*136, 126, 154, 28, 14, "green2")
        b.cyl("x", (345, s*136, 128), 14, 5, "metal", 16)
        b.cyl("x", (351, s*136, 128), 10, 2, "light", 16)
        b.cyl("x", (353, s*136, 128), 7, 1.5, "glass", 16)
        b.ring("x", (353, s*136, 128), 11, 14, 1.5, "dark", 16)
        for k in range(-2, 3):
            b.box(354, s*136+k*5, 128, 2, 2, 25, "dark")
        b.box(354, s*136, 128, 2, 24, 2, "dark")
        b.box(342, s*102, 126, 12, 16, 14, "dark")
    # glacis upper plate: blackout blocks, winch hatch, tow shackles
    for s in (-1, 1):
        for y in (52, 92):
            b.box(320, s*y, 132, 26, 22, 10, "dark")
        b.box(350, s*110, 66, 16, 14, 18, "metal")           # tow shackle
    b.box(340, 0, 116, 30, 90, 8, "green2")                  # winch/access panel
    # antenna at the rear left
    b.cyl("z", (-300, 118, 252), 2.5, 70, "metal", 6)
    b.box(-300, 118, 180, 12, 12, 12, "dark")
    b.box(271, 53, 176, 18, 14, 10, "glass")
    b.box(271, -53, 176, 18, 14, 10, "glass")
    b.box(271, 53, 176, 22, 18, 6, "dark")
    b.box(271, -53, 176, 22, 18, 6, "dark")
    b.cyl('z', (30, 0, 198), 69, 6, 'dark', 24)
    b.box(280, 40, 140, 8, 8, 8, "dark")
    b.box(280, -40, 140, 8, 8, 8, "dark")
    finish_hull(b)
    return b


# ---------------------------------------------------------------- turret
def build_tower():
    b = Builder("BMPTower")
    # Ring base remains within existing collision box (centre 10,0,26; half 64,64,30).
    b.cyl("z", (0, 0, 4), 62, 5, "dark", 24)
    # BTR-82A: larger rounded two-stage turret, faceted but clearly raised and voluminous.
    seg = 24
    ring0 = [(62*math.cos(2*math.pi*i/seg), 62*math.sin(2*math.pi*i/seg), 8) for i in range(seg)]
    ring1 = [(60*math.cos(2*math.pi*i/seg), 60*math.sin(2*math.pi*i/seg), 34) for i in range(seg)]
    ring2 = [(46*math.cos(2*math.pi*i/seg), 46*math.sin(2*math.pi*i/seg), 54) for i in range(seg)]
    for ring_a, ring_b in ((ring0, ring1), (ring1, ring2)):
        for i in range(seg):
            j = (i + 1) % seg
            b.faces.append(([ring_a[i], ring_a[j], ring_b[j], ring_b[i]], "green"))
    top = (0, 0, 54)
    bot = (0, 0, 8)
    for i in range(seg):
        j = (i + 1) % seg
        b.faces.append(([top, ring2[i], ring2[j]], "green"))
        b.faces.append(([bot, ring0[j], ring0[i]], "green"))
    # Solid mantlet and sleeve: gun mesh starts inside this block, not floating.
    b.box(42, -18, 30, 38, 34, 30, "green2")
    b.cyl("x", (58, -18, 30), 13, 10, "dark", 12)
    # Smoke launchers: raised dark banks on front-left and front-right of turret.
    for s in (-1, 1):
        b.box(32, s*34, 42, 34, 20, 24, "dark")
        for k in range(4):
            b.cyl("x", (52, s*(26+k*6), 46+(k%2)*6), 5.5, 12, "metal", 10)
            b.cyl("x", (65, s*(26+k*6), 46+(k%2)*6), 4.2, 2, "black", 10)
    # Commander cupola and gunner sight housing; closed lids, no floating panels.
    b.cyl("z", (-8, 20, 58), 22, 8, "green2", 20)
    b.cyl("z", (-8, 20, 70), 16, 3, "green", 20)
    b.box(-8, 20, 74, 24, 30, 6, "dark")
    b.box(8, -24, 60, 38, 26, 22, "green2")
    b.box(29, -24, 62, 4, 20, 10, "glass")
    # Loader hatch and rear bustle remain attached to the shell.
    b.cyl("z", (-22, -26, 55), 18, 5, "green2", 18)
    b.box(-52, 0, 34, 12, 52, 18, "dark")
    finish_tower(b)
    return b


# ---------------------------------------------------------------- gun
def build_gun():
    b = Builder("BTRGun")
    # Local origin is attached inside the turret mantlet, so the first sleeve overlaps it.
    b.cyl("x", (-8, 0, 0), 10, 12, "green2", 14)
    b.cyl("x", (12, 0, 0), 9, 10, "dark", 14)
    b.cyl("x", (30, 0, 0), 7, 10, "dark", 12)
    # Long 2A42 barrel with stepped thermal sleeve and prominent multi-baffle brake.
    b.cyl("x", (82, 0, 0), 5.5, 42, "metal", 12)
    b.cyl("x", (112, 0, 0), 6.5, 4, "dark", 12)
    b.cyl("x", (128, 0, 0), 9, 13, "dark", 14)
    for x in (121, 128, 135):
        b.ring("x", (x, 0, 0), 6, 9.5, 1.5, "black", 14)
    b.cyl("x", (142, 0, 0), 6, 2, "black", 12)
    # Coaxial PKT visually clamped beside the cannon, connected by a dark mount.
    b.box(28, 17, -4, 24, 12, 12, "dark")
    b.cyl("x", (44, 17, -4), 2.8, 24, "metal", 10)
    b.cyl("x", (70, 17, -4), 1.8, 5, "black", 8)
    b.write_bin("BTRGun33")
    return b


# ---------------------------------------------------------------- run
def finish_hull(b):
    # Paired eight-wheel stance: tread blocks follow the tyre circumference.
    for s in (-1,1):
        for x in AXLES:
            b.ring('y',(x,147*s,58),28,38,2,'dark',28)
            b.cyl('y',(x,150*s,58),25,3,'green',20)
            b.cyl('y',(x,153*s,58),12,4,'moss',14)
            for j in range(8):
                a=j*math.pi/4
                b.cyl('y',(x+19*math.cos(a),155*s,58+19*math.sin(a)),2.0,1.5,'dark',8)
        for x in (-275,-202,15,148):
            b.box(x,144*s,141,50,8,32,'green2')
            b.box(x,149*s,141,40,3,23,'moss')
            b.box(x,152*s,146,26,3,7,'black')
        for x in (-86,149):
            b.cyl('z',(x,52*s,195),31,4,'dark',22)
            b.cyl('z',(x,52*s,200),27,2,'moss',22)
            b.box(x,52*s,203,16,4,3,'metal')
        b.cyl('x',(-221,s*133,165),10,62,'moss',10)
        for j in range(12): b.box(-222+j*7,s*66,194,4,73,4,'metal')
        # Irregular pale sand / olive / dark patches on the actual vertical side panels.
        for j,x in enumerate((-335,-250,-155,-55,55,150,255)):
            w=62+(j%3)*28
            pts=[(x+dx,s*143.5,z) for dx,z in ((0,108),(w,104),(w*0.88,130),(w*0.66,158),(w*0.22,164),(0,146))]
            b.faces.append((pts[::-1] if s>0 else pts,('sand','moss','dark')[j%3]))
    # Roof patches remain flat on the roof plane but are not coplanar with it.
    for j,(x0,w) in enumerate(((-245,145),(-80,170),(105,100))):
        b.faces.append(([(x0,-88,193.7),(x0+w,-88,193.7),(x0+w*0.84,-30,193.7),(x0+w*0.58,34,193.7),(x0+w*0.24,76,193.7),(x0,92,193.7)],('sand','moss','dark')[j%3]))
    # Glacis patches follow the existing sloped front plate.
    for j,(x0,w) in enumerate(((208,112),(292,76))):
        zl=lambda x: 184-(x-210)*0.18333+0.7
        p0=(x0,-72,zl(x0)); p1=(x0+w,-72,zl(x0+w)); p2=(x0+w,64,zl(x0+w))
        p3=(x0+w*0.58,92,zl(x0+w*0.58)); p4=(x0+w*0.12,42,zl(x0+w*0.12))
        b.faces.append(([p0,p1,p2,p3,p4],('moss','sand','dark')[j%3]))
    # Tail patches use the vertical rear face.
    for j,(z0,h) in enumerate(((54,72),(136,62))):
        b.faces.append(([(-392.7,-64,z0+h),(-392.7,92,z0+h*0.58),(-392.7,70,z0),(-392.7,-84,z0)],('sand','dark','moss')[j%3]))
    b.write_bin('BTRHull33')

def finish_tower(b):
    # Additional compact sights and aerials on the raised cupola, all seated on solid parts.
    b.cyl('z',(-34,12,70),3.5,12,'metal',10)
    b.box(-34,12,84,20,14,10,'dark')
    b.box(-18,-10,73,18,22,10,'dark')
    b.cyl('z',(34,26,70),1,38,'dark',8)
    # Camo patches are lifted just clear of each tapered turret facet.
    for j,(a0,w) in enumerate(((0.15,1.0),(1.75,1.25),(3.65,1.0),(5.05,0.9))):
        pts=[]
        for r,z in ((64.0,12),(62.0,36),(48.0,56)):
            pts.append((r*math.cos(a0),r*math.sin(a0),z))
            pts.append((r*math.cos(a0+w),r*math.sin(a0+w),z))
        b.faces.append((pts[::-1],('sand','moss','dark')[j%3]))
    b.write_bin('BMPTower33')

def cabin(truck):
    b=Builder('Cab')
    # Camera is the local origin. Dashboard sits below the forward sightline.
    b.box(75,35,-51,54,176,44,'vinyl')
    b.box(82,35,-30,46,172,5,'cloth')
    b.box(52,35,-38,9,174,2,'trim')
    b.box(60,0,-29,24,54,19,'black')
    b.box(53,0,-19,21,56,3,'vinyl')
    for y in (-11,11):
        b.cyl('x',(46,y,-29),9,1,'trim',36)
        b.cyl('x',(44.5,y,-29),8.4,1,'face',36)
        for i in range(25):
            a=(-.75+i/24*4.65)
            b.box(43,y-7*math.cos(a),-29+7*math.sin(a),.4,.55,.65,'light' if i<21 else 'red')
        b.cyl('x',(42.9,y,-29),1,.5,'amber')
    for y in (-37,34,53,102):
        b.box(48,y,-32,3,15,7,'black')
        for j in range(4): b.box(46,y,-34+j*1.4,1,14,.35,'trim')
    b.box(45,44,-46,9,37,19,'black')
    b.box(40,44,-43,1,23,6,'glass')
    for j in range(8): b.box(39,36+2*j,-43,.5,1,2+(j%3),'amber')
    for y in (30,58): b.cyl('x',(40,y,-48),3,2,'metal')
    for y in (-49,120):
        b.box(19,y,-54,183,8,60,'vinyl')
        b.box(26,y,-27,119,10,5,'cloth')
        b.box(5,y,-42,27,12,5,'trim')
        b.profile([(87,-28),(100,-28),(47,32),(35,32)],y-4,y+4,'vinyl')
        b.box(-35,y,-5,9,6,80,'black')
    b.box(15,35,32,151,182,5,'cloth')
    b.box(59,35,15,3,25,8,'black')
    b.box(57,35,15,1,23,6,'glass')
    b.box(59,35,24,3,3,11,'dark')
    for y in (0,74):
        b.box(-32,y,-40,15,49,67,'cloth')
        b.box(-32,y,3,15,29,22,'vinyl')
        b.box(-2,y,-69,60,52,15,'cloth')
    if truck:
        b.box(97,34,1,5,4,65,'metal')
        b.box(118,35,-36,46,176,10,'green2')
    else:b.box(145,35,-37,103,170,11,'metal')
    b.write_bin('CabTruck30' if truck else 'CabCar30')

def wheel():
    b=Builder('Steering')
    b.ring('x',(0,0,0),16,18.8,1.7,'black',48)
    b.box(0,0,0,6,17,10,'vinyl')
    b.box(0,0,0,2.8,35,3,'metal')
    b.box(0,0,-10,2.6,4,15,'metal')
    b.box(-3.3,0,0,1,8,2,'trim')
    b.write_bin('Steering30')

build_hull()
build_tower()
build_gun()
# unrelated cabin/steering exports excluded from the BTR-82A pass
# cabin(False)
# cabin(True)
# wheel()
