# Control: does ANYTHING render? cube + building polygon counts + Cycles test.
import bpy, math, os, mathutils

HERE = os.path.dirname(os.path.abspath(__file__))
import importlib.util
spec = importlib.util.spec_from_file_location("soviet_buildings", os.path.join(HERE, "soviet_buildings.py"))
sb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sb)

sc = bpy.context.scene
bpy.context.view_layer.update()

for n in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
    o = bpy.data.objects[n]
    me = o.data
    print(n, "polys_after_update=", len(me.polygons), "verts=", len(me.vertices),
          "loc=", tuple(o.location), "parent=", o.parent)

# control cube at origin
bpy.ops.mesh.primitive_cube_add(size=2000, location=(6000, 0, 1000))
cube = bpy.context.active_object
print("cube added:", cube.name, "polys=", len(cube.data.polygons))

# sun + bright world
sun_data = bpy.data.lights.new("Sun", "SUN"); sun_data.energy = 4.0
sun = bpy.data.objects.new("Sun", sun_data)
bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(-40), 0, math.radians(120))
bg = bpy.context.scene.world.node_tree.nodes.get("Background")
bg.inputs[0].default_value = (0.45, 0.58, 0.78, 1); bg.inputs[1].default_value = 1.0

cam_data = bpy.data.cameras.new("Cam"); cam_data.lens = 40
cam_data.clip_start = 1
cam_data.clip_end = 200000
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
sc.camera = cam
cam.location = (0, -6000, 2000)
cam.rotation_euler = (mathutils.Vector((3000, 0, 800)) - cam.location).to_track_quat('-Z', 'Y').to_euler()

sc.render.resolution_x = 1000
sc.render.resolution_y = 600

def shot(eng, out):
    sc.render.engine = eng
    sc.render.filepath = out
    bpy.ops.render.render(write_still=True)
    print("SHOT", eng, os.path.basename(out), os.path.getsize(out)//1024, "KB")

try:
    shot("BLENDER_EEVEE", os.path.join(HERE, "ctrl_eevee.png"))
except Exception as e:
    print("eevee failed:", e)
sc.cycles.device = "CPU"; sc.cycles.samples = 8
shot("BLENDER_CYCLES", os.path.join(HERE, "ctrl_cycles.png"))
print("CTRL_OK")
