# Procedural Soviet residential buildings for FractureUkraine (UE 5.9).
# Modelled in centimetres so FBX imports 1:1 into the UE world (cm).
# Run: blender --background --python soviet_buildings.py
import bpy, math, os

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))), "Content", "Buildings")
os.makedirs(OUT, exist_ok=True)

# ---------------------------------------------------------------- materials
def mat(name, color, rough=0.85, metal=0.0, alpha=1.0):
    m = bpy.data.materials.get(name)
    if m is None:
        m = bpy.data.materials.new(name)
        b = m.node_tree.nodes.get("Principled BSDF")
        b.inputs["Base Color"].default_value = (*color, 1.0)
        b.inputs["Roughness"].default_value = rough
        b.inputs["Metallic"].default_value = metal
        if alpha < 1.0:
            if hasattr(m, "blend_method"):
                m.blend_method = "BLEND"
            elif hasattr(m, "surface_render_method"):
                m.surface_render_method = "BLENDED"
            b.inputs["Alpha"].default_value = alpha
    return m

M = {
    "stucco":   mat("B_Stucco",     (0.56, 0.54, 0.49)),
    "stucco_d": mat("B_StuccoDark", (0.44, 0.42, 0.39)),
    "cream":    mat("B_Cream",      (0.78, 0.72, 0.60)),
    "plaster":  mat("B_Plaster",    (0.55, 0.52, 0.47)),
    "brick":    mat("B_Brick",      (0.42, 0.26, 0.20)),
    "stone":    mat("B_Stone",      (0.35, 0.34, 0.32)),
    "concrete": mat("B_Concrete",   (0.52, 0.52, 0.50)),
    "panel":    mat("B_Panel",      (0.48, 0.48, 0.45)),
    "panel2":   mat("B_Panel2",     (0.46, 0.45, 0.43)),
    "glass":    mat("B_Glass", (0.10, 0.14, 0.18), rough=0.12, metal=0.85, alpha=1.0),
    "frame":    mat("B_Frame", (0.20, 0.26, 0.24), rough=0.6),
    "metal":    mat("B_Metal", (0.15, 0.16, 0.18), rough=0.45, metal=0.9),
    "roof":     mat("B_Roof", (0.22, 0.21, 0.20)),
}
MATS = list(M.keys())

# ---------------------------------------------------------------- builder
class Builder:
    """Collects quads/tris into one mesh object (world units: cm)."""
    def __init__(self, name):
        self.name = name
        self.faces = []   # ([verts], mat_name)
        self.obj = None
        self.mesh = None

    # -- primitives
    def box(self, x, y, z, sx, sy, sz, mat):
        hx, hy, hz = sx/2, sy/2, sz/2
        v = [(x-hx, y-hy, z-hz), (x+hx, y-hy, z-hz), (x+hx, y+hy, z-hz), (x-hx, y+hy, z-hz),
             (x-hx, y-hy, z+hz), (x+hx, y-hy, z+hz), (x+hx, y+hy, z+hz), (x-hx, y+hy, z+hz)]
        # faces: (bottom, top, -Y, +Y, -X, +X) with outward CCW winding
        for f in ((0,3,2,1), (4,5,6,7), (0,1,5,4), (3,7,6,2), (0,4,7,3), (1,2,6,5)):
            self.faces.append(([v[i] for i in f], mat))

    def frame_bars(self, cx, cy, cz, w, h, s, axis, frame_t=8, depth=8, glass_gap=4):
        """Four frame bars + recessed glass. axis 'y': facade plane y=cy, side s.
        axis 'x': facade plane x=cx, side s."""
        if axis == "y":
            yf, yg = cy + s*(depth/2), cy + s*glass_gap
            self.box(cx - w/2 + frame_t/2, yf, cz, frame_t, depth, h, "frame")
            self.box(cx + w/2 - frame_t/2, yf, cz, frame_t, depth, h, "frame")
            self.box(cx, yf, cz + h/2 - frame_t/2, w, depth, frame_t, "frame")
            self.box(cx, yf, cz - h/2 + frame_t/2, w, depth, frame_t, "frame")
            self.box(cx, yf, cz, w, depth, frame_t*0.6, "frame")          # transom
            self.box(cx, yg, cz, w - 2*frame_t, 3, h - 2*frame_t, "glass")
            self.box(cx, cy + s*(frame_t/2 + 4), cz - h/2 - 3, w + 20, frame_t + 8, 8, "stucco_d")
        else:
            xf, xg = cx + s*(depth/2), cx + s*glass_gap
            self.box(xf, cy - w/2 + frame_t/2, cz, depth, frame_t, h, "frame")
            self.box(xf, cy + w/2 - frame_t/2, cz, depth, frame_t, h, "frame")
            self.box(xf, cy, cz + h/2 - frame_t/2, depth, w, frame_t, "frame")
            self.box(xf, cy, cz - h/2 + frame_t/2, depth, w, frame_t, "frame")
            self.box(xf, cy, cz, depth, w, frame_t*0.6, "frame")
            self.box(xg, cy, cz, 3, w - 2*frame_t, h - 2*frame_t, "glass")
            self.box(cx + s*(frame_t/2 + 4), cy, cz - h/2 - 3, frame_t + 8, w + 20, 8, "stucco_d")

    def window(self, cx, cy, cz, w, h, side, frame_t=8):
        """Window on a facade whose plane is y=cy. side: +1 => faces +Y."""
        self.frame_bars(cx, cy, cz, w, h, 1 if side > 0 else -1, "y", frame_t)

    def window_h(self, cx, cy, cz, w, h, side, frame_t=8):
        """Window on a facade whose plane is x=cx. side: +1 => faces +X."""
        self.frame_bars(cx, cy, cz, w, h, 1 if side > 0 else -1, "x", frame_t)

    def arch_band(self, cx, cy, cz_top, r, side, seg=8, matname="frame", thick=10):
        """Half-cylinder band: apex at (cx, cz_top), radius r, on facade y=cy."""
        s = 1 if side > 0 else -1
        y0, y1 = cy + s*3, cy + s*(3 + thick)
        ya, yb = (y0, y1) if s > 0 else (y1, y0)   # outward winding both sides
        rows = []
        for i in range(seg + 1):
            a = math.pi * i / seg
            rows.append((cx - r + 2*r*i/seg, cz_top - r + r*math.sin(a)))
        for i in range(seg):
            x0, z0 = rows[i]; x1, z1 = rows[i+1]
            self.faces.append(([
                (x0, ya, z0), (x1, ya, z1), (x1, yb, z1), (x0, yb, z0)], matname))

    def arch_window(self, cx, cy, cz, w, h, side, seg=8):
        """Window with arched top. cz = vertical centre of the whole opening."""
        s = 1 if side > 0 else -1
        r = w/2
        ztop = cz + h/2
        zg = ztop - r                       # glass starts under the arch
        zbot = cz - h/2
        # frame arch moulding + glass arch
        self.arch_band(cx, cy, ztop + 6, r + 6, side, seg, "frame")
        self.arch_band(cx, cy, zg + 4, r - 10, side, seg, "glass")
        # rectangular glass part
        gh = zg - zbot
        self.box(cx, cy + s*3, (zbot + zg)/2, w - 20, 3, gh, "glass")
        # side frames
        for sx in (-1, 1):
            self.box(cx + sx*(r + 2), cy + s*3, (zbot + zg)/2, 8, 8, gh + 8, "frame")
        self.box(cx, cy + s*3, zbot - 2, w, 8, 8, "stucco_d")  # sill

    def balcony(self, cx, cy, cz, w, d, side):
        """Slab + bar railing cantilevered from facade plane y=cy."""
        s = 1 if side > 0 else -1
        self.box(cx, cy + s*(d/2), cz - 8, w, d, 16, "concrete")
        ry = cy + s*(d - 2)
        n = max(3, int(w/45))
        for i in range(n + 1):
            x = cx - w/2 + w*i/n
            self.box(x, ry, cz + 45, 4, 4, 90, "metal")
        self.box(cx, ry, cz + 90, w, 5, 5, "metal")
        self.box(cx, ry, cz + 5, w, 5, 5, "metal")
        # door on the facade
        self.frame_bars(cx + w/2 - 22, cy, cz + 45, 44, 220, s, "y", frame_t=6)

    def balcony_h(self, cx, cy, cz, w, d, side):
        """Balcony on a facade whose plane is x=cx (extent w along Y)."""
        s = 1 if side > 0 else -1
        self.box(cx + s*(d/2), cy, cz - 8, d, w, 16, "concrete")
        rx = cx + s*(d - 2)
        n = max(3, int(w/45))
        for i in range(n + 1):
            y = cy - w/2 + w*i/n
            self.box(rx, y, cz + 45, 4, 4, 90, "metal")
        self.box(rx, cy, cz + 90, 5, w, 5, "metal")
        self.box(rx, cy, cz + 5, 5, w, 5, "metal")
        self.frame_bars(cx, cy + w/2 - 22, cz + 45, 44, 220, s, "x", frame_t=6)

    # -- output
    def build(self):
        self.mesh = bpy.data.meshes.new(self.name)
        self.obj = bpy.data.objects.new(self.name, self.mesh)
        bpy.context.collection.objects.link(self.obj)
        me = self.mesh
        for name in MATS:
            me.materials.append(M[name])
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
        me.from_pydata(verts, [], indices)
        # Assign per-triangle materials BEFORE any update that may reorder faces.
        for p, matname in zip(me.polygons, tris_mat):
            p.material_index = idx[matname]
        uv = me.uv_layers.new(name="UVMap")
        for p in me.polygons:
            n = p.normal
            i = max(range(3), key=lambda k: abs(n[k]))
            for li in p.loop_indices:
                co = me.vertices[me.loops[li].vertex_index].co
                if i == 0:   u, v2 = co.z/200., co.y/200.
                elif i == 1: u, v2 = co.x/200., co.z/200.
                else:        u, v2 = co.x/200., co.y/200.
                uv.data[li].uv = (u, v2)
        me.update()
        return self.obj

    def export(self, fname):
        if self.mesh is None:
            self.build()
        bpy.context.view_layer.objects.active = self.obj
        path = os.path.join(OUT, fname)
        # Geometry is authored in centimetres; export at 0.01 so the FBX
        # carries metric units and UE (cm) imports 1:1.
        bpy.ops.export_scene.fbx(
            filepath=path, use_selection=False,
            global_scale=0.01,
            apply_scale_options='FBX_SCALE_NONE',
            axis_forward='-Z', axis_up='Y',
            mesh_smooth_type='FACE',
            use_mesh_modifiers=True,
            path_mode='COPY', embed_textures=False,
            bake_anim=False,
        )
        return path, len(self.mesh.polygons)

# ---------------------------------------------------------------- run
def clean_scene():
    """Remove default scene objects so exports contain only our buildings."""
    for o in list(bpy.data.objects):
        if o.name in ("Cube", "Light", "Camera"):
            bpy.data.objects.remove(o, do_unlink=True)

clean_scene()

# ---------------------------------------------------------------- archetypes
def khrushchevka():
    """1-335 type: 5 floors, 24 x 16 m, balconies on the long sides."""
    b = Builder("Khrushchevka5f")
    W, D, F, FH = 2400, 1600, 5, 310
    H = F*FH + 120
    b.box(0, 0, H/2, W, D, H, "stucco")
    b.box(0, 0, H + 10, W + 30, D + 30, 20, "stucco_d")        # parapet
    for side in (-1, 1):
        y = side * D/2
        n = 6
        for f in range(F):
            z = 50 + f*FH + 130
            for i in range(n):
                x = -W/2 + 300 + i*(W - 600)/(n - 1)
                b.window(x, y, z, 150, 150, side)
        for i in (0, 2, 4):
            x = -W/2 + 300 + i*(W - 600)/(n - 1) + 260
            for f in range(1, F):
                b.balcony(x, y, 50 + f*FH, 240, 120, side)
    for side in (-1, 1):
        x = side * W/2
        for f in range(F):
            z = 50 + f*FH + 130
            for i in range(3):
                y = -D/2 + 400 + i*(D - 800)/2
                b.window_h(x, y, z, 150, 150, side)
    # entrance
    b.box(0, D/2 + 20, 100, 300, 40, 200, "brick")
    b.box(0, D/2 + 44, 100, 240, 8, 190, "glass")
    b.box(0, D/2 + 20, 215, 340, 40, 30, "stucco_d")
    b.box(-W/4, 0, H + 60, 400, 400, 100, "concrete")          # roof house
    b.export("Khrushchevka_5f.fbx")

def stalinka():
    """Stalinka: 6 floors, central projecting bay, arched windows, cornices."""
    b = Builder("Stalinka6f")
    W, D, F, FH = 4000, 2500, 6, 340
    H = F*FH + 200
    b.box(0, 0, (H - 300)/2, W, D, H - 300, "cream")
    b.box(0, 0, 150, W + 40, D + 40, 300, "stone")             # plinth
    b.box(0, 0, H - 100, W + 80, D + 80, 200, "cream")         # main cornice
    b.box(0, 0, H + 30, W + 40, D + 40, 80, "stucco_d")        # attic band
    BW = 1600
    for side in (-1, 1):
        y = side * D/2
        b.box(0, y + side*120, (H - 300)/2, BW, 240, H - 300, "cream")
        b.box(0, y + side*120, 150, BW + 60, 280, 300, "stone")
        b.box(0, y + side*270, H - 140, BW + 120, 280, 160, "cream")
        b.box(0, y + side*290, H + 20, BW + 60, 140, 80, "stucco_d")
        # arched windows on the bay, 3rd-4th floors
        for f in (2, 3):
            z = 50 + f*FH + 150
            for i in range(3):
                x = -BW/2 + 320 + i*(BW - 640)/2
                b.arch_window(x, y + side*240, z, 200, 280, side)
        if side > 0:
            # arched entrance portal on the front
            for sx in (-1, 1):
                b.box(sx*250, y + side*300, 240, 100, 560, 240, "stone")
            b.box(0, y + side*340, 400, 600, 280, 80, "stone")
            b.arch_band(0, y + side*360, 440, 210, side, 10, "stone", 60)
            b.box(0, y + side*368, 200, 420, 16, 320, "glass")
    # regular windows on the main mass, long facades
    for side in (-1, 1):
        y = side * D/2
        for f in range(F):
            z = 80 + f*FH + 140
            for i in range(9):
                x = -W/2 + 450 + i*(W - 900)/8
                if abs(x) < BW/2 + 100:
                    continue
                b.window(x, y, z, 170, 190, side)
    # short sides
    for side in (-1, 1):
        x = side * W/2
        for f in range(F):
            z = 80 + f*FH + 140
            for i in range(5):
                y = -D/2 + 500 + i*(D - 1000)/4
                b.window_h(x, y, z, 170, 190, side)
    b.box(0, 0, H + 70, W*0.7, D*0.6, 90, "roof")
    b.box(-1200, 400, H + 150, 300, 300, 120, "concrete")
    b.box(1400, -500, H + 150, 300, 300, 120, "concrete")
    b.export("Stalinka_6f.fbx")

def panel9():
    """Panel 9-storey: 54 x 22 m, long facades with 7 balconies, panel seams."""
    b = Builder("Panel9f")
    W, D, F, FH = 5400, 2200, 9, 290
    H = F*FH + 150
    b.box(0, 0, H/2, W, D, H, "panel")
    b.box(0, 0, H + 12, W + 30, D + 30, 24, "panel2")
    # long facades (x = +/- W/2): 7 balcony columns along Y
    for side in (-1, 1):
        x = side * W/2
        n = 7
        for i in range(n):
            y = -D/2 + 300 + i*(D - 600)/(n - 1)
            for f in range(1, F):
                b.balcony_h(x, y, 50 + f*FH, 240, 130, side)
                z = 50 + f*FH + 120
                b.window_h(x, y - 55, z, 140, 170, side)
                b.window_h(x, y + 55, z, 140, 170, side)
        # ground floor: doors / glass
        for i in range(n):
            y = -D/2 + 300 + i*(D - 600)/(n - 1)
            if i % 2 == 0:
                b.box(x + side*20, y, 110, 40, 300, 220, "panel2")
                b.box(x + side*44, y, 100, 8, 240, 200, "glass")
            else:
                b.window_h(x, y - 60, 160, 140, 170, side)
                b.window_h(x, y + 60, 160, 140, 170, side)
    # short facades (y = +/- D/2): 3 window columns along X
    for side in (-1, 1):
        y = side * D/2
        for f in range(F):
            z = 50 + f*FH + 120
            for i in range(3):
                x = -W/2 + 900 + i*(W - 1800)/2
                b.window(x, y, z, 160, 180, side)
    # panel seams on the long facades
    for f in (2, 4, 6, 8):
        z = 50 + f*FH - 20
        b.box(W/2 + 2, 0, z, 8, D + 8, 10, "panel2")
        b.box(-W/2 - 2, 0, z, 8, D + 8, 10, "panel2")
    b.box(-W/4, 0, H + 60, 600, 600, 120, "concrete")
    b.box(W/4, 0, H + 60, 600, 600, 120, "concrete")
    b.box(1600, 0, H + 45, 400, 400, 90, "metal")
    b.export("Panel_9f.fbx")

khrushchevka()
stalinka()
panel9()
print("FBX_EXPORT_OK")
for f in sorted(os.listdir(OUT)):
    p = os.path.join(OUT, f)
    print(f"{f} {os.path.getsize(p)//1024} KB")
