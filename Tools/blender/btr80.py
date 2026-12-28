# Russian BTR-80 (8x8) armoured personnel carrier for FractureUkraine (UE 5.9).
# Geometry follows real photos (Wikimedia Commons: side view TEK, front view
# BTR-80A Ludovika 2024, turret KPVT close-up): long flat glacis with twin
# open windscreen flaps, armoured side belt with three firing ports and wheel
# arches, low turret with the gun offset to the RIGHT of the centreline,
# smoke dischargers on the turret front-left, stowed snorkel on the rear deck.
# Modelled in centimetres, split into three rigid bodies matching the C++
# scene pivots: BTRHull (hull + wheels), BMPTower (turret ring + body),
# BTRGun (autocannon, pivots at the trunnion).
#
# Outputs:
#   Content/City/BTRHull.bin / BMPTower.bin / BTRGun.bin
#     -> the section format LoadSceneMesh() reads: per colour section
#        (uint32 sRGB colour, int32 vertex count, count*3 float32 xyz in METRES).
#        Normals inside LoadSceneMesh are cross(v2-v0, v1-v0), so every
#        CCW-outward triangle (a,b,c) is written as (a,c,b).
#   btr_preview_front.png / btr_preview_side.png / btr_preview_rear34.png
#
# Run: blender --background --python btr80.py
import bpy, math, os, struct, mathutils

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CITY = os.path.join(ROOT, "Content", "City")
os.makedirs(CITY, exist_ok=True)

# sRGB colours: preview materials and .bin section ids share the same palette.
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


def srgb_lin(name):
    r = ((COLORS[name] >> 16) & 255) / 255.
    g = ((COLORS[name] >> 8) & 255) / 255.
    b = (COLORS[name] & 255) / 255.
    f = lambda c: c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4
    return (f(r), f(g), f(b), 1.)


# ---------------------------------------------------------------- builder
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
    def build(self):
        mesh = bpy.data.meshes.new(self.name)
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(obj)
        for name in MATS:
            mesh.materials.append(bpy.data.materials.get("BTR_" + name) or make_mat(name))
        idx = {s: i for i, s in enumerate(MATS)}
        verts, indices, tris_mat = [], [], []
        for (v, matname) in self.faces:
            base = len(verts)
            verts.extend(v)
            n = len(v)
            if n == 4:
                indices += [(base, base+1, base+2), (base, base+2, base+3)]
                tris_mat += [matname, matname]
            else:
                indices += [(base, base+1, base+2)]
                tris_mat += [matname]
        mesh.from_pydata(verts, [], indices)
        for p, matname in zip(mesh.polygons, tris_mat):
            p.material_index = idx[matname]
        mesh.update()
        return obj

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


def make_mat(name):
    m = bpy.data.materials.new("BTR_" + name)
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = srgb_lin(name)
    b.inputs["Roughness"].default_value = .55 if name in ("metal", "glass") else .85
    b.inputs["Metallic"].default_value = .7 if name == "metal" else 0.
    return m


def clean_scene():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)


# ---------------------------------------------------------------- hull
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
            b.cyl("y", (x, s*WY, WR), WR, WH, "rubber", 16)
            for k in range(8):
                t = 2*math.pi*k/8
                b.box(x + 52*math.cos(t), s*WY, WR + 52*math.sin(t), 14, WH*2-4, 10, "rubber")
            b.cyl("y", (x, s*(WY+WH-2), WR), 30, 3, "metal", 12)
            b.cyl("y", (x, s*(WY+WH+1), WR), 9, 3, "dark", 8)
    # twin windscreen openings on the roof front, lids flapped OPEN (~65 deg)
    a = math.radians(65)
    ca, sa = math.cos(a), math.sin(a)
    for s in (-1, 1):
        y0, y1 = s*10 - 30, s*10 + 30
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
    b.write_bin("BTRHull")
    return b.build()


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
    b.write_bin("BMPTower")
    return b.build()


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
    b.write_bin("BTRGun")
    return b.build()


# ---------------------------------------------------------------- run
clean_scene()
hull = build_hull()
tower = build_tower()
gun = build_gun()

# place the pivots exactly as the C++ rig does, for the preview
tower.parent = hull
tower.location = (30, 0, 170)
gun.parent = tower
gun.location = (52, -16, 24)
gun.rotation_euler = (0, math.radians(-4), 0)

# ---- preview scene
sc = bpy.context.scene
gm = bpy.data.meshes.new("Ground")
bm = __import__("bmesh").new()
S = 20000
vs = [bm.verts.new(v) for v in ((-S, -S, 0), (S, -S, 0), (S, S, 0), (-S, S, 0))]
bm.faces.new(vs)
bm.to_mesh(gm)
bm.free()
gobj = bpy.data.objects.new("Ground", gm)
bpy.context.collection.objects.link(gobj)
gmat = bpy.data.materials.new("M_Ground")
gmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.16, .16, .155, 1)
gmat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .95
gm.materials.append(gmat)

sun_data = bpy.data.lights.new("Sun", "SUN")
sun_data.energy = 2.2
sun_data.angle = .06
sun = bpy.data.objects.new("Sun", sun_data)
bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(-45), 0, math.radians(320))

world = sc.world
if world is None:
    world = bpy.data.worlds.new("World")
    sc.world = world
bg = world.node_tree.nodes.get("Background")
bg.inputs[0].default_value = (.50, .55, .63, 1)
bg.inputs[1].default_value = .65

cam_data = bpy.data.cameras.new("Cam")
cam_data.lens = 50
cam_data.clip_start = 10
cam_data.clip_end = 200000
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
sc.camera = cam


def look_at(loc, target, lens):
    cam.location = loc
    cam.data.lens = lens
    cam.rotation_euler = (mathutils.Vector(target) - mathutils.Vector(loc)).to_track_quat('-Z', 'Y').to_euler()


for eng in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT"):
    try:
        sc.render.engine = eng
        break
    except Exception:
        continue
try:
    sc.eevee.taa_render_samples = 64
except Exception:
    pass
sc.render.resolution_x = 1400
sc.render.resolution_y = 800
try:
    sc.view_settings.look = "AgX - Medium High Contrast"
except Exception:
    pass

bpy.context.view_layer.update()
for o in (hull, tower, gun):
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    print(o.name, "world x[%.0f..%.0f] y[%.0f..%.0f] z[%.0f..%.0f]" % (
        min(v.x for v in bb), max(v.x for v in bb),
        min(v.y for v in bb), max(v.y for v in bb),
        min(v.z for v in bb), max(v.z for v in bb)))

for name, loc, tgt, lens in (
    ("front", (1500, -1700, 620), (0, 0, 90), 55),
    ("side", (60, -2600, 320), (0, 0, 95), 60),
    ("rear34", (-1500, 1600, 700), (0, 0, 100), 55),
):
    look_at(mathutils.Vector(loc), tgt, lens)
    out = os.path.join(HERE, "btr_preview_%s.png" % name)
    sc.render.filepath = out
    bpy.ops.render.render(write_still=True)
    print("PREVIEW_OK", name, os.path.getsize(out)//1024, "KB")
print("BTR_DONE")