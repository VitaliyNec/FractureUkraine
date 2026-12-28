import bpy, math, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib, soviet_buildings
importlib.reload(soviet_buildings)
sb = soviet_buildings

sc = bpy.context.scene
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
sb.panel9()   # rebuild only the panel, fresh object name
panel = bpy.data.objects.get("Panel9f")
assert panel is not None, "Panel9f missing"
panel.location = (0, 0, 0)
panel.rotation_euler = (0, 0, math.radians(18))

# ground
gm = bpy.data.meshes.new("G")
gv = [(-30000,-30000,0),(30000,-30000,0),(30000,30000,0),(-30000,30000,0)]
gm.from_pydata(gv, [], [(0,1,2),(0,2,3)])
g = bpy.data.objects.new("G", gm)
bpy.context.collection.objects.link(g)
gm = bpy.data.meshes.new("Gm")
mm = bpy.data.materials.new("Gm"); mm.use_nodes = False
mm.diffuse_color = (0.18,0.18,0.17,1)
g.data.materials.append(mm)

sun_d = bpy.data.lights.new("Sun","SUN"); sun_d.energy = 2.0; sun_d.angle = 0.06
sun = bpy.data.objects.new("Sun", sun_d); bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(-42), 0, math.radians(320))
w = sc.world or bpy.data.worlds.new("World")
sc.world = w
w.node_tree.nodes["Background"].inputs[1].default_value = 0.65

cam_d = bpy.data.cameras.new("C"); cam_d.clip_start = 10; cam_d.clip_end = 200000
cam = bpy.data.objects.new("C", cam_d); bpy.context.collection.objects.link(cam)
sc.camera = cam
try: sc.view_settings.look = "AgX - Medium High Contrast"
except Exception: pass
sc.render.engine = "BLENDER_EEVEE"
sc.render.resolution_x = 1600; sc.render.resolution_y = 900

def shot(name, loc, tgt, lens=35):
    cam.location = loc
    d = (bpy.mathutils if False else None)
    import mathutils
    cam.rotation_euler = (mathutils.Vector(tgt) - mathutils.Vector(loc)).to_track_quat('-Z','Y').to_euler()
    cam_d.lens = lens
    sc.render.filepath = os.path.join(os.path.dirname(os.path.abspath(__file__)), name)
    bpy.ops.render.render(write_still=True)
    print("PANEL_SHOT", name, os.path.getsize(sc.render.filepath)//1024, "KB")

# long facade (local +Y faces world ~ (sin18, cos18))
shot("panel_long.png",  (2600, 10500, 2600), (0, 0, 1100), 40)
# corner view
shot("panel_corner.png", (9800, 4200, 3000), (0, 0, 1100), 35)
print("PANEL_CHECK_DONE")
