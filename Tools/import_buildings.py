import unreal, os

def log(msg):
    unreal.log("FACADE_IMPORT " + str(msg))

project_dir = unreal.SystemLibrary.get_project_content_directory()
tools = unreal.AssetToolsHelpers.get_asset_tools()

# Remove earlier duplicate assets with sanitized names
for dup in ("Khrushchevka5f", "Stalinka6f", "Panel9f"):
    p = "/Game/Buildings/" + dup
    if unreal.EditorAssetLibrary.does_asset_exist(p):
        unreal.EditorAssetLibrary.delete_asset(p)
        log("deleted duplicate " + dup)

names = ["Khrushchevka_5f", "Stalinka_6f", "Panel_9f"]
tasks = []
for name in names:
    fbx = os.path.join(project_dir, "Buildings", name + ".fbx")
    task = unreal.AssetImportTask()
    task.filename = fbx
    task.destination_path = "/Game/Buildings"
    task.destination_name = name
    task.replace_existing = True
    task.save = True
    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_materials = False
    opts.import_animations = False
    opts.import_textures = False
    task.options = opts
    tasks.append(task)

tools.import_asset_tasks(tasks)

# Interchange sanitizes underscores in asset names; restore canonical names.
renames = [("/Game/Buildings/Khrushchevka5f", "Khrushchevka_5f"),
           ("/Game/Buildings/Stalinka6f", "Stalinka_6f"),
           ("/Game/Buildings/Panel9f", "Panel_9f")]
for old, newname in renames:
    if unreal.EditorAssetLibrary.does_asset_exist(old) and not unreal.EditorAssetLibrary.does_asset_exist("/Game/Buildings/" + newname):
        unreal.EditorAssetLibrary.rename_asset(old, "/Game/Buildings/" + newname)

ok = True
for name in names:
    path = "/Game/Buildings/" + name
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        log("VERIFY FAIL: " + path + " missing"); ok = False; continue
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if mesh is None:
        log("VERIFY FAIL: " + path + " not loadable"); ok = False; continue
    try:
        bounds = mesh.get_bounds()
        log("VERIFIED %s: class=%s bounds=%s" % (name, mesh.get_class().get_name(), str(bounds)))
    except Exception as e:
        log("bounds error for %s: %r" % (name, e))

log("DONE ok=" + str(ok))