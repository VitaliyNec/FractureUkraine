# Cycles control render (top-down + 3/4 view).
import bpy, math, os, mathutils

HERE = os.path.dirname(os.path.abspath(__file__))
import importlib.util
spec = importlib.util.spec_from_file_location("soviet_buildings", os.path.join(HERE, "soviet_buildings.py"))
sb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sb)

sc = bpy.context.scene
sc.render.engine = "BLENDER_CYCLES"
sc.cycles.device = "CPU"
sc.cycles.samples = 32
sc.cycles.use_denoising = True

# sun
sun_data = bpy.data.lights.new("Sun", "SUN")
sun_data.energy = 4.0
sun = bpy.data.objects.new("Sun", sun_data)
bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(-40), 0, math.radians(120))

# bright sky
world = bpy.context.scene.world
bg = world.node_tree.nodes.get("Background")
bg.inputs[0].default_value = (0.45, 0.58, 0.78, 1)
bg.inputs[1].default_value = 1.0

cam_data = bpy.data.cameras.new("Cam")
cam_data.lens = 40
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
sc.camera = cam

def look_at(loc, target):
    cam.location = loc
    cam.rotation_euler = (target - loc).to_track_quat('-Z', 'Y').to_euler()

sc.render.resolution_x = 1280
sc.render.resolution_y = 800

# 3/4 view of stalinka (isolate others)
for n2 in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
    bpy.data.objects[n2].location = (0, 0, 0)
bpy.data.objects["Khrushchevka5f"].location = (8000, 0, 0)
bpy.data.objects["Panel9f"].location = (-8000, 0, 0)
look_at(mathutils.Vector((5200, -5600, 1500)), mathutils.Vector((0, 0, 1200)))
out = os.path.join(HERE, "cycles_stalinka.png")
sc.render.filepath = out
bpy.ops.render.render(write_still=True)
print("CYCLES_OK", out, os.path.getsize(out)//1024, "KB")

# close khrushchevka
for n2 in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
    bpy.data.objects[n2].location = (0, 0, 0)
bpy.data.objects["Stalinka6f"].location = (8000, 0, 0)
bpy.data.objects["Panel9f"].location = (-8000, 0, 0)
look_at(mathutils.Vector((2600, -2400, 900)), mathutils.Vector((0, 0, 700)))
out = os.path.join(HERE, "cycles_khrushchevka.png")
sc.render.filepath = out
bpy.ops.render.render(write_still=True)
print("CYCLES_OK", out, os.path.getsize(out)//1024, "KB")

# panel
for n2 in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
    bpy.data.objects[n2].location = (0, 0, 0)
bpy.data.objects["Stalinka6f"].location = (8000, 0, 0)
bpy.data.objects["Khrushchevka5f"].location = (-8000, 0, 0)
look_at(mathutils.Vector((6200, -6800, 2200)), mathutils.Vector((0, 0, 1400)))
out = os.path.join(HERE, "cycles_panel.png")
sc.render.filepath = out
bpy.ops.render.render(write_still=True)
print("CYCLES_OK", out, os.path.getsize(out)//1024, "KB")
print("CYCLES_ALL_OK")
