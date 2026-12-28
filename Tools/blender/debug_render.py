# Debug render visibility.
import bpy, math, os, mathutils

HERE = os.path.dirname(os.path.abspath(__file__))
import importlib.util
spec = importlib.util.spec_from_file_location("soviet_buildings", os.path.join(HERE, "soviet_buildings.py"))
sb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sb)

bpy.context.view_layer.update()
sc = bpy.context.scene
print("scene:", sc.name, "collection objects:", [o.name for o in bpy.context.collection.objects])
for n in ("Stalinka6f", "Khrushchevka5f", "Panel9f"):
    o = bpy.data.objects[n]
    print(n, "hide_render=", o.hide_render, "hide_viewport=", o.hide_viewport,
          "visible_get=", o.visible_get(), "in view layer=", o.name in bpy.context.view_layer.objects)
    # check where it actually is in world space
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    print("   world bb x:[%.0f..%.0f] y:[%.0f..%.0f] z:[%.0f..%.0f]" % (
        min(v.x for v in bb), max(v.x for v in bb),
        min(v.y for v in bb), max(v.y for v in bb),
        min(v.z for v in bb), max(v.z for v in bb)))

# top-down ortho control shot of the whole area
cam_data = bpy.data.cameras.new("TopCam")
cam_data.type = "ORTHO"
cam_data.ortho_scale = 12000
cam = bpy.data.objects.new("TopCam", cam_data)
bpy.context.collection.objects.link(cam)
cam.location = (0, 0, 5000)
cam.rotation_euler = (0, 0, 0)
sc.camera = cam

sun_data = bpy.data.lights.new("Sun", "SUN")
sun_data.energy = 4.0
sun = bpy.data.objects.new("Sun", sun_data)
bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(-40), 0, math.radians(120))

for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
    try:
        sc.render.engine = eng
        break
    except Exception:
        continue
sc.render.resolution_x = 1200
sc.render.resolution_y = 1200
out = os.path.join(HERE, "debug_top.png")
sc.render.filepath = out
bpy.ops.render.render(write_still=True)
print("TOP_OK", os.path.getsize(out)//1024, "KB")
