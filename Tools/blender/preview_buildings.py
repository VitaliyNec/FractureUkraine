# Debug: print building bounds, then close-up renders of each building.
import bpy, math, os, sys, mathutils

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import importlib.util
spec = importlib.util.spec_from_file_location("soviet_buildings", os.path.join(HERE, "soviet_buildings.py"))
sb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sb)

# remove preview leftovers
for n in ("Ground", "Sun", "Cam"):
    if bpy.data.objects.get(n):
        bpy.data.objects.remove(bpy.data.objects[n], do_unlink=True)

for n in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
    o = bpy.data.objects[n]
    bpy.context.view_layer.update()
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    mn = mathutils.Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb)))
    mx = mathutils.Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb)))
    mats = [m.name if m else None for m in o.data.materials]
    print(f"{n}: center={((mn+mx)/2)} size={mx-mn} polys={len(o.data.polygons)} mats={mats[:4]}...")

# sun + world
sun_data = bpy.data.lights.new("Sun", "SUN")
sun_data.energy = 4.0
sun = bpy.data.objects.new("Sun", sun_data)
bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(-40), 0, math.radians(120))
world = bpy.context.scene.world
if world is None:
    world = bpy.data.worlds.new("World"); bpy.context.scene.world = world
bg = world.node_tree.nodes.get("Background")
bg.inputs[0].default_value = (0.45, 0.58, 0.75, 1)

sc = bpy.context.scene
for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
    try:
        sc.render.engine = eng
        print("engine:", eng)
        break
    except Exception:
        continue
sc.render.resolution_x = 1280
sc.render.resolution_y = 800

cam_data = bpy.data.cameras.new("Cam")
cam_data.lens = 40
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
sc.camera = cam

def look_at(cam, loc, target):
    cam.location = loc
    d = target - loc
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()

i = 0
for n in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
    o = bpy.data.objects[n]
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    c = sum(bb, mathutils.Vector()) / 8
    size = max((max(v[i2] for v in bb) - min(v[i2] for v in bb)) for i2 in range(3))
    # isolate: move the other two buildings far away
    for n2 in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
        bpy.data.objects[n2].location = (0, 0, 0) if n2 == n else (99999, 0, 0)
    o.location = (0, 0, 0)
    dist = size * 2.2
    look_at(cam, mathutils.Vector((dist*0.8, -dist*1.1, size*0.45)), c + mathutils.Vector((0, 0, size*0.15)))
    out = os.path.join(HERE, f"preview_{n}.png")
    sc.render.filepath = out
    bpy.ops.render.render(write_still=True)
    print("RENDER_OK", out, os.path.getsize(out)//1024, "KB")
    i += 1
print("DEBUG_OK")
