# Russian BTR-80 (8x8) armoured personnel carrier for FractureUkraine (UE 5.9).
# Modelled in centimetres, split into three rigid bodies matching the C++
# scene pivots: BTRHull (hull + wheels), BMPTower (turret ring + body),
# BTRGun (2A42 autocannon, pivots at the trunnion).
#
# Outputs:
#   Content/City/BTRHull.bin / BMPTower.bin / BTRGun.bin
#     -> the section format LoadSceneMesh() reads: per colour section
#        (uint32 sRGB colour, int32 vertex count, count*3 float32 xyz in METRES).
#        Normals inside LoadSceneMesh are cross(v2-v0, v1-v0), so every
#        CCW-outward triangle (a,b,c) is written as (a,c,b).
#   btr_preview_front.png / btr_preview_side.png  (EEVEE renders)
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

    def profile(self, pts, y0, y1, mat):
        """Extrude a closed XZ polygon along Y. pts: CCW-outward in XZ."""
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
    # main silhouette: sharp glacis, low roof, sloped rear plate (x forward)
    prof = [(352, 38), (352, 92), (222, 170), (-248, 170), (-352, 98), (-352, 38)]
    b.profile(prof, -142, 142, "green")
    # armoured skirts over the wheel tops
    for s in (-1, 1):
        b.box(-10, s*146, 74, 640, 8, 76, "green2")
    # wheels: four per side, tyre + hub + cap
    for s in (-1, 1):
        for x in (252, 100, -100, -252):
            b.cyl("y", (x, s*124, 50), 50, 17, "rubber", 16)
            b.cyl("y", (x, s*124, 50), 20, 19, "metal", 12)
            b.cyl("y", (x, s*141, 50), 8, 3, "dark", 10)
    # driver: windscreen panel lying on the glacis + roof hatch + periscope
    a = math.atan2(78, 130)                      # glacis slope ~31 deg
    ca, sa = math.cos(a), math.sin(a)
    wx, wz = 287, 131
    verts = []
    for (dx, dz) in ((-47, -3), (47, -3), (47, 3), (-47, 3)):
        verts.append((wx + dx*ca - dz*sa, -70, wz + dx*sa + dz*ca))
    b.faces.append((verts, "glass"))
    b.faces.append(([(v[0], v[1] + 64, v[2]) for v in reversed(verts)], "glass"))
    for i in range(4):
        j = (i + 1) % 4
        b.faces.append(([verts[i], (verts[i][0], verts[i][1] + 64, verts[i][2]),
                         (verts[j][0], verts[j][1] + 64, verts[j][2]), verts[j]], "dark"))
    b.box(185, -70, 176, 66, 70, 12, "green2")           # driver hatch ring
    b.box(185, -70, 184, 54, 58, 6, "green")             # hatch lid
    b.box(145, -70, 178, 16, 60, 10, "dark")             # periscope block
    # engine deck grilles on the rear roof
    for i in range(4):
        b.box(-96 - i*44, 0, 172, 30, 210, 6, "dark")
    # troop roof hatches
    for s in (-1, 1):
        b.cyl("z", (-45, s*72, 173), 26, 4, "green2", 12)
        b.cyl("z", (-45, s*72, 178), 6, 3, "metal", 8)
    # antenna at the rear right
    b.cyl("z", (-300, 118, 240), 2.5, 70, "metal", 6)
    b.box(-300, 118, 176, 12, 12, 12, "dark")
    # front plate: headlights + trim plates
    for s in (-1, 1):
        b.box(356, s*96, 70, 12, 24, 20, "metal")
        b.box(362, s*96, 70, 4, 16, 12, "glass")
    b.box(354, 0, 60, 8, 240, 14, "green2")
    # rear: door, lamps, steps
    b.box(-354, 0, 96, 8, 150, 104, "green2")
    b.box(-358, 0, 96, 4, 120, 84, "green")
    for s in (-1, 1):
        b.box(-356, s*104, 122, 8, 18, 16, "red")
        b.box(-360, s*60, 30, 16, 30, 8, "metal")
    # side firing ports
    for s in (-1, 1):
        for x in (-150, -30, 90):
            b.box(x, s*143, 122, 42, 6, 26, "dark")
    b.write_bin("BTRHull")
    return b.build()


# ---------------------------------------------------------------- turret
def build_tower():
    b = Builder("BMPTower")
    b.cyl("z", (0, 0, 4), 64, 5, "dark", 16)             # ring
    # low conical body: r62 at the ring, r44 at the roof
    seg = 16
    ring0 = [(62*math.cos(2*math.pi*i/seg), 62*math.sin(2*math.pi*i/seg), 8) for i in range(seg)]
    ring1 = [(44*math.cos(2*math.pi*i/seg), 44*math.sin(2*math.pi*i/seg), 46) for i in range(seg)]
    for i in range(seg):
        j = (i + 1) % seg
        b.faces.append(([ring0[i], ring0[j], ring1[j], ring1[i]], "green"))
    top = (0, 0, 46)
    bot = (0, 0, 8)
    for i in range(seg):
        j = (i + 1) % seg
        b.faces.append(([top, ring1[i], ring1[j]], "green"))     # +Z cap fan
        b.faces.append(([bot, ring0[j], ring0[i]], "green"))     # -Z cap fan
    b.box(50, 0, 26, 26, 36, 28, "green2")               # gun mantlet
    b.cyl("z", (-16, 26, 50), 20, 6, "green2", 12)      # commander cupola
    b.cyl("z", (-16, 26, 57), 7, 3, "metal", 8)
    b.cyl("z", (-20, -28, 49), 17, 4, "green2", 12)     # loader hatch
    for s in (-1, 1):                                     # smoke dischargers
        b.box(14, s*60, 24, 34, 16, 22, "dark")
        for k in range(3):
            b.cyl("x", (32, s*60 + (k-1)*11, 28), 4.5, 8, "metal", 8)
    b.box(-44, 0, 30, 10, 40, 16, "dark")               # rear bustle rack
    b.write_bin("BMPTower")
    return b.build()


# ---------------------------------------------------------------- gun
def build_gun():
    b = Builder("BTRGun")
    b.cyl("x", (8, 0, 0), 8, 10, "green2", 12)          # trunnion sleeve
    b.cyl("x", (86, 0, 0), 4.5, 78, "metal", 10)        # 2A42 barrel
    b.box(160, 0, 0, 18, 13, 13, "dark")                # muzzle brake
    b.cyl("x", (44, -16, -2), 3, 26, "metal", 8)        # coaxial PKT
    b.box(20, -16, -2, 16, 10, 10, "dark")
    b.write_bin("BTRGun")
    return b.build()


# ---------------------------------------------------------------- run
clean_scene()
hull = build_hull()
tower = build_tower()
gun = build_gun()

# place the pivots exactly as the C++ rig does, for the preview
tower.parent = hull
tower.location = (40, 0, 168)
gun.parent = tower
gun.location = (58, 0, 26)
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