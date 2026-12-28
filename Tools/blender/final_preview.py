# Final preview: three Soviet buildings on a ground plane, muted hazy sky.
import bpy, math, os, sys, mathutils, bmesh

HERE = os.path.dirname(os.path.abspath(__file__))
import importlib.util
spec = importlib.util.spec_from_file_location("soviet_buildings", os.path.join(HERE, "soviet_buildings.py"))
sb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sb)   # builds + (re)exports the FBX files

sc = bpy.context.scene

# ---- ground plane
def clean(n):
    if bpy.data.objects.get(n):
        bpy.data.objects.remove(bpy.data.objects[n], do_unlink=True)
for n in ("Ground", "Sun", "Cam"):
    clean(n)

gm = bpy.data.meshes.new("Ground")
bm = bmesh.new()
S = 30000
vs = [bm.verts.new(v) for v in ((-S,-S,0),(S,-S,0),(S,S,0),(-S,S,0))]
bm.faces.new(vs)
bm.to_mesh(gm); bm.free()
gobj = bpy.data.objects.new("Ground", gm)
bpy.context.collection.objects.link(gobj)
gmat = bpy.data.materials.new("M_Ground")
gmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.16, 0.16, 0.155, 1)
gmat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.95
gm.materials.append(gmat)

# ---- arrange the three buildings
objs = {n: bpy.data.objects[n] for n in ("Stalinka6f", "Khrushchevka5f", "Panel9f")}
objs["Stalinka6f"].location = (-5200, 400, 0)
objs["Stalinka6f"].rotation_euler = (0, 0, math.radians(8))
objs["Khrushchevka5f"].location = (600, 1500, 0)
objs["Khrushchevka5f"].rotation_euler = (0, 0, math.radians(-14))
objs["Panel9f"].location = (5600, -1800, 0)
objs["Panel9f"].rotation_euler = (0, 0, math.radians(22))

# ---- light: soft sun + muted hazy sky
sun_data = bpy.data.lights.new("Sun", "SUN")
sun_data.energy = 1.9
sun_data.angle = 0.06
sun = bpy.data.objects.new("Sun", sun_data)
bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(-42), 0, math.radians(320))

world = sc.world
if world is None:
    world = bpy.data.worlds.new("World"); sc.world = world
bg = world.node_tree.nodes.get("Background")
bg.inputs[0].default_value = (0.50, 0.55, 0.63, 1)   # hazy pale blue-grey
bg.inputs[1].default_value = 0.65

# ---- camera
cam_data = bpy.data.cameras.new("Cam")
cam_data.lens = 32
cam_data.clip_start = 10
cam_data.clip_end = 200000
cam_data.clip_start = 10
cam_data.clip_end = 200000
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
sc.camera = cam

def look_at(loc, target, lens):
    cam.location = loc
    cam.data.lens = lens
    cam.rotation_euler = (mathutils.Vector(target) - mathutils.Vector(loc)).to_track_quat('-Z', 'Y').to_euler()

sc.render.engine = "BLENDER_EEVEE"
try:
    sc.eevee.taa_render_samples = 64
except Exception:
    pass
sc.render.resolution_x = 1600
sc.render.resolution_y = 900
try:
    sc.view_settings.look = "AgX - Medium High Contrast"
except Exception:
    pass

bpy.context.view_layer.update()
print("CAM", tuple(cam.matrix_world.translation))
for n, o in objs.items():
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    print(n, "world x[%.0f..%.0f] y[%.0f..%.0f] z[%.0f..%.0f]" % (
        min(v.x for v in bb), max(v.x for v in bb),
        min(v.y for v in bb), max(v.y for v in bb),
        min(v.z for v in bb), max(v.z for v in bb)))
# top-down control
print("TOP_CTRL", end=" ")
cam.data.lens = 50
top = mathutils.Vector((0, 0, 40000))
cam.location = top
cam.rotation_euler = (0, 0, 0)
out = os.path.join(HERE, "final_topctrl.png")
sc.render.filepath = out
bpy.ops.render.render(write_still=True)
print(os.path.getsize(out)//1024, "KB")

shots = [
    # (name, cam_loc, target, lens)
    ("group",  (-3400, 16800, 3600), (0, 800, 1100), 30),
    ("stalinka", (-5600, 8800, 1900), (-5200, 400, 900), 35),
    ("khrushchevka", (3400, 5600, 1200), (600, 1500, 600), 35),
    ("panel", (13200, 1200, 2600), (5600, -1800, 1000), 35),
]
for name, loc, tgt, lens in shots:
    look_at(mathutils.Vector(loc), tgt, lens)
    out = os.path.join(HERE, f"final_{name}.png")
    sc.render.filepath = out
    bpy.ops.render.render(write_still=True)
    print("FINAL_OK", name, os.path.getsize(out)//1024, "KB")
print("ALL_DONE")
