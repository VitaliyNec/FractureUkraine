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
AXLES = (262, 100, -62, -224)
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
def build_hull():
    b = Builder("BTRHull")
    # inner tub: long flat glacis (31 deg), flat roof, sloped rear plate
    prof = [(378, 52), (238, 178), (-258, 178), (-330, 166), (-384, 52)]
    b.profile(prof, -132, 132, "green")
    # armoured side belts with real wheel arches (polygon notches)
    # side belts: convex upper band + sill blocks between the wheel arches,
    # arch trim rings proud of the face so the slots read as real arches
    for s in (-1, 1):
        y0, y1 = s*130, s*BAND_Y
        b.profile([(378, 122), (238, 178), (-258, 178), (-330, 166), (-384, 122)],
                  min(y0, y1), max(y0, y1), "green")
        spans = [(326, 378), (164, 198), (2, 36), (-160, -126), (-288, -160), (-384, -288)]
        for x0, x1 in spans:
            b.box((x0+x1)/2, s*136, 83, x1-x0, 12, 76, "green")
        for ax in AXLES:
            b.ring("y", (ax, s*143, 56), 52, 64, 3, "green2", 16)
    # wheels: tyre + tread lugs + hub disc + centre cap
    for s in (-1, 1):
        for x in AXLES:
            b.cyl("y", (x, s*WY, WR), WR, WH, "rubber", 32)
            for k in range(24):
                t = 2*math.pi*k/24
                b.box(x + 52*math.cos(t), s*WY, WR + 52*math.sin(t), 10, WH*2-4, 10, "rubber")
            b.cyl("y", (x, s*(WY+WH-2), WR), 30, 3, "metal", 12)
            b.cyl("y", (x, s*(WY+WH+1), WR), 9, 3, "dark", 8)
    # twin windscreen openings on the roof front, lids flapped OPEN (~65 deg)
    a = math.radians(-32)
    ca, sa = math.cos(a), math.sin(a)
    for s in (-1, 1):
        y0, y1 = s*43 - 30, s*43 + 30
        hx0, hz0 = 208, 180                          # hinge at the roof edge
        px = lambda d: hx0 + d*ca                    # d along the lid
        pz = lambda d: hz0 + d*sa
        b.slab((px(0), 0, pz(0)), (px(62), 0, pz(62)), (px(62), 0, pz(62)+6), (px(0), 0, pz(0)+6), y0, y1, "green2")
        b.slab((px(6), 0, pz(6)+2), (px(56), 0, pz(56)+2), (px(56), 0, pz(56)+5), (px(6), 0, pz(6)+5), y0+6, y1-6, "glass")
    # driver hatch + periscope block behind the left windscreen
    b.box(168, -62, 180, 62, 66, 8, "green2")
    b.box(168, -62, 186, 50, 54, 6, "green")
    b.box(128, -62, 182, 14, 56, 10, "dark")
    # engine deck grilles: slatted louvers on the rear roof
    for i in range(5):
        b.box(-52 - i*38, 0, 176, 26, 196, 6, "dark")
    # troop roof hatches (two circles, centre-left)
    for s in (-1, 1):
        b.cyl("z", (30, s*64, 180), 26, 4, "green2", 12)
        b.cyl("z", (30, s*64, 185), 6, 3, "metal", 8)
    # stowed snorkel tube on the rear deck + raised stowage box at the tail
    b.cyl("x", (-300, -52, 176), 16, 62, "dark", 10)
    b.box(-352, 0, 176, 56, 120, 22, "green2")
    # rear door leaves, tail lamps, steps
    for s in (-1, 1):
        b.box(-382, s*40, 100, 6, 66, 96, "green2")
        b.box(-386, s*40, 100, 4, 52, 80, "green")
        b.box(-384, s*104, 128, 8, 16, 14, "red")
        b.box(-388, s*60, 34, 14, 28, 8, "metal")
    # side belt details: three firing ports with rotary handles + access door
    for s in (-1, 1):
        for x in (96, 16, -64):
            b.box(x, s*(BAND_Y+2), 132, 40, 6, 26, "dark")
            b.cyl("y", (x, s*(BAND_Y+6), 132), 7, 3, "metal", 8)
        b.box(-150, s*(BAND_Y+2), 128, 56, 6, 44, "green2")   # access hatch
        b.box(-150, s*(BAND_Y+6), 128, 40, 4, 6, "metal")     # hatch handle
        b.box(20, s*(BAND_Y+4), 162, 300, 5, 5, "metal")      # grab rail
    # front fenders over the first axle, headlights + blackout lamps
    for s in (-1, 1):
        b.box(262, s*136, 122, 150, 26, 12, "green2")
        b.cyl("x", (338, s*136, 122), 11, 4, "metal", 10)
        b.cyl("x", (341, s*136, 122), 8, 3, "glass", 10)
        b.box(336, s*100, 122, 10, 16, 12, "dark")
    # glacis upper plate: blackout blocks, winch hatch, tow shackles
    for s in (-1, 1):
        for y in (52, 92):
            b.box(300, s*y, 128, 26, 22, 10, "dark")
        b.box(368, s*118, 62, 16, 14, 18, "metal")           # tow shackle
    b.box(320, 0, 108, 30, 90, 8, "green2")                  # winch/access panel
    # antenna at the rear left
    b.cyl("z", (-300, 118, 240), 2.5, 70, "metal", 6)
    b.box(-300, 118, 176, 12, 12, 12, "dark")
    finish_hull(b)
    return b


# ---------------------------------------------------------------- turret
def build_tower():
    b = Builder("BMPTower")
    b.cyl("z", (0, 0, 4), 58, 5, "dark", 16)             # ring
    # low faceted body: r56 at the ring, r44 at the roof (BTR-80A profile)
    seg = 16
    ring0 = [(56*math.cos(2*math.pi*i/seg), 56*math.sin(2*math.pi*i/seg), 8) for i in range(seg)]
    ring1 = [(42*math.cos(2*math.pi*i/seg), 42*math.sin(2*math.pi*i/seg), 42) for i in range(seg)]
    for i in range(seg):
        j = (i + 1) % seg
        b.faces.append(([ring0[i], ring0[j], ring1[j], ring1[i]], "green"))
    top = (0, 0, 42)
    bot = (0, 0, 8)
    for i in range(seg):
        j = (i + 1) % seg
        b.faces.append(([top, ring1[i], ring1[j]], "green"))     # +Z cap fan
        b.faces.append(([bot, ring0[j], ring0[i]], "green"))     # -Z cap fan
    # gun mantlet RIGHT of the centreline (-Y = vehicle right)
    b.box(44, -16, 24, 30, 30, 26, "green2")
    b.cyl("x", (56, -16, 24), 10, 6, "dark", 10)                # mantlet collar
    # smoke dischargers: four tubes on the turret front-LEFT, angled out
    b.box(26, 34, 26, 30, 22, 20, "dark")
    for k in range(4):
        b.cyl("x", (44, 26 + k*6, 30 + (k % 2)*6), 5, 9, "metal", 8)
    # commander cupola left-rear with the lid flapped open
    b.cyl("z", (-14, 22, 46), 18, 6, "green2", 12)
    b.slab((-30, 0, 52), (2, 0, 52), (2, 0, 74), (-30, 0, 74), 12, 32, "green")
    b.box(-14, 22, 50, 12, 26, 6, "dark")                      # periscope block
    # loader hatch right-rear
    b.cyl("z", (-20, -26, 45), 16, 4, "green2", 12)
    # rear bustle rack
    b.box(-46, 0, 28, 10, 44, 16, "dark")
    finish_tower(b)
    return b


# ---------------------------------------------------------------- gun
def build_gun():
    b = Builder("BTRGun")
    b.cyl("x", (6, 0, 0), 9, 11, "green2", 12)          # trunnion sleeve
    b.cyl("x", (30, 0, 0), 7, 12, "dark", 10)           # thermal sleeve
    b.cyl("x", (78, 0, 0), 5.5, 40, "metal", 10)        # 2A42 barrel
    b.cyl("x", (52, 0, 0), 7, 8, "dark", 10)            # sleeve step
    b.cyl("x", (120, 0, 0), 7, 9, "dark", 10)           # muzzle brake
    b.cyl("x", (34, 16, -3), 2.5, 22, "metal", 8)       # coaxial PKT
    b.box(16, 16, -3, 18, 10, 10, "dark")
    b.write_bin("BTRGun30")
    return b


# ---------------------------------------------------------------- run
def finish_hull(b):
    for s in (-1,1):
        for x in AXLES:
            b.ring('y',(x,143*s,56),23,31,2,'dark',24)
            b.cyl('y',(x,145*s,56),21,3,'green',18)
            b.cyl('y',(x,148*s,56),10,4,'moss',12)
            for j in range(8):
                a=j*math.pi/4
                b.cyl('y',(x+16*math.cos(a),149*s,56+16*math.sin(a)),1.8,1.5,'dark',6)
        for x in (-275,-202,15,148):
            b.box(x,144*s,141,48,5,31,'green2')
            b.box(x,147*s,141,39,2,22,'moss')
            b.box(x,149*s,146,26,2,7,'black')
        for x in (-86,149):
            b.cyl('z',(x,73*s,181),31,4,'dark',22)
            b.cyl('z',(x,73*s,186),27,2,'moss',22)
            b.box(x,73*s,189,16,4,3,'metal')
        b.ring('x',(-381,s*94,73),17,22,16,'green2',24)
        b.cyl('x',(-390,s*94,73),17,1,'black',24)
        b.cyl('x',(346,s*136,122),6,2,'light',16)
        b.cyl('x',(-221,s*133,165),10,62,'moss',10)
        for j in range(12): b.box(-222+j*7,s*78,180,4,73,4,'metal')
        # Irregular polygons on the side belt, wound toward the outside.
        for j,x in enumerate((-303,-195,-78,22,115,190)):
            vs=[(x+dx,s*142.4,z) for dx,z in [(0,123),(42,123),(80,173),(53,173)]]
            b.faces.append((vs[::-1] if s>0 else vs,'sand' if j%3 else 'moss'))
    b.write_bin('BTRHull30')

def finish_tower(b):
    for s in (-1,1):
        for j in range(3):
            y=s*(50+j*6)
            b.cyl('x',(-17,y,29+j*5),5,16,'green2',12)
            b.cyl('x',(0,y,29+j*5),3.8,1,'black',12)
    b.cyl('z',(-15,-20,64),4,14,'metal')
    b.box(0,-20,78,42,12,13,'dark')
    b.cyl('x',(48,-20,81),2,34,'metal')
    b.box(-21,0,67,18,20,18,'green2')
    b.cyl('z',(-42,18,89),.75,52,'dark',6)
    b.write_bin('BMPTower30')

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
cabin(False)
cabin(True)
wheel()
