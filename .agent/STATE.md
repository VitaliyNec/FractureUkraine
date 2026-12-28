# FractureUkraine — project state (checkpoint 2026-12-28)

Task: improve building facades to match Soviet-style reference photos
(C:\Users\rock_\Downloads\ChatGPT Image Dec 23, 2026, 09_53_*.png).

## Blender asset pipeline — DONE
- Generator: `Tools/blender/soviet_buildings.py` (3 archetypes, cm units, global_scale=0.01)
- Previews: `Tools/blender/final_group.png`, `final_stalinka.png`, `final_khrushchevka.png`, `final_panel.png`
- Fixed bugs: box() face winding, arch_band -Y winding, material zip truncation
  (from_pydata triangulates quads -> use per-triangle material list), panel9() swapped W/D.
- Blender: `C:\Program Files\Blender Foundation\Blender 5.3\blender.exe` (5.3.1, EEVEE)

## UE import — DONE (2026-12-28)
- `Tools/import_buildings.py` (run via `UnrealEditor-Cmd.exe -run=pythonscript`,
  PythonScriptPlugin now enabled in .uproject): imports 3 FBX to /Game/Buildings.
- Verified StaticMesh bounds (UE cm):
  - Khrushchevka_5f: 2432x1841x1780
  - Stalinka_6f: 4080x3490x2450
  - Panel_9f: 5661x2232x2880
- Gotcha: UE 5.9 uses Interchange (FBXSDK) for import; it strips underscores from
  asset names (Khrushchevka5f) — script renames back to canonical names.
- Gotcha: pythonscript -script= path resolves relative to engine Binaries; absolute
  path required, and paths with spaces break arg passing — copy script to %TEMP%.
- Gotcha: AssetImportTask.result is protected; use get_objects().

## City analysis — DONE (2026-12-28)
- `node Tools/analyze-city.cjs Mariupol` (script now appends .bin automatically).
- Mariupol/Mariupol25.bin: 17 sections, all flat (z=0) — ground/terrain/water only,
  no facade geometry. Facade-colored sections exist only in Works.bin:
  0x686360 (plaster, 768 tris), 0xd1c8b5 (concrete, 1656 tris), plus metal colors.
- Facade colors are already mapped in Paint() (RangeYard.cpp): worn_plaster_wall
  (0x798d8b, 0x686360, 0x918473...), cracked_concrete_wall (0x797b79, 0xd1c8b5...),
  factory_brick (0xb58b72, 0x865549, 0x77645a), with Meters tiling + Facade flag.

## Build/test — PASS (2026-12-28)
- `Tools/Run.ps1 -BuildOnly`: Target up to date (RangeYard.cpp facade work compiled 24.12).
- `Tools/Run.ps1 -SmokeTest`: RangeSmokeTest PASS pieces=69 debris=48 roof fallen=19.

## Remaining (optional next steps)
- [ ] Place the 3 imported building StaticMeshes in the range scene (BuildYard or
      a new LoadSceneMesh path) using Paint()-tinted materials or their own materials.
- [ ] If facade look needs tuning: Works.bin plaster/concrete tones via Paint() gains.
- [ ] Commit: large uncommitted working set (facades, UE5.9 port, Buildings assets).

## Key facts
- .bin format: sections of (uint32 color, int32 vertexCount, vertexCount*3 float32 xyz)
- Colors in cm are /100 to meters in code (V.Emplace(X*100.))
- Blender gotchas: camera clip_end default 1000 (set 200000), from_pydata triangulates,
  assign per-face data before me.update()/validate()