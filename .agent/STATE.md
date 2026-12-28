# FractureUkraine — project state (checkpoint 2026-12-28, BTR-80 pass)

Task history: Soviet facade pass (DONE, released) → BTR-80 enemy APC (DONE, this pass).
Release v0.6.1 published: https://github.com/VitaliyNec/FractureUkraine/releases/tag/v0.6.1
(github.com/VitaliyNec/FractureUkraine, branch main; gh CLI broken — `read:org` scope
missing, uploads go through REST API + uploads.github.com).

## BTR-80 enemy APC — DONE (2026-12-28)
- Model: `Tools/blender/btr80.py` (Blender 5.3, EEVEE previews `btr_preview_{front,side,rear34}.png`).
  8x8 APC: sloped glacis, windscreen, 8 wheels, turret w/ 2A42 30-mm gun, coaxial PKT,
  smoke dischargers, antenna, engine grilles. Palette: green 0x4B553B / green2 0x39422E /
  dark 0x2A2F25 / rubber / metal / glass / red.
- Exports three `.bin` section meshes to `Content/City/` (metres; LoadSceneMesh x100 → UE cm):
  `BTRHull.bin` (7 sections, 1756 tris, bounds m [-3.68,-1.50,0]..[3.64,1.50,3.10]),
  `BMPTower.bin` (4 sections, 496 tris), `BTRGun.bin` (3 sections, 144 tris).
  .bin gotchas: tris only (no n-gons), winding (a,c,b) for CCW-outward, floats written v/100.
- Rig mirrored in C++: tower parent hull @ (40,0,168), gun parent tower @ (58,0,26) pitch -4°.
- New `Source/FractureUkraine/BTR.cpp`:
  - `BuildBTR()` bare AActor + scene pivots + LoadSceneMesh + 2 UBoxComponent bounds
    (Block Visibility+Vehicle only) + tracer (Detail 0xffc04a) + muzzle point light.
  - `ResetBTR()` restores BTRPaint colors, pose, default spawn (-3800,-10600,-6) yaw 76.
  - `UpdateBTR(Dt)` AI: enabled when Hostiles&&Duel&&all test clocks<0&&!BTRDead;
    chases tank (or foot player), obstacle probes (ECC_Visibility), RoadHeight ground clamp,
    turret RInterpConstantTo 44°/s, fires 3.4 s reload when aimed (dot>.995) + LOS clear.
  - `StepBTRRound(Dt)`: round 5200 u/s; foot near-miss (<170 of FootEye) → Health-18;
    TraceArmor hit → ApplyStrike(12) + BTRArmorHits++; solid hit → HitCar/Impact; 3.4 s expiry.
  - `HitBTR(Point,Normal)`: angle-scaled damage (turret 52 / upper 38 / hull 26);
    death → BTRDead, turret tilt +6°, paint *.19, status "БТР-80 уничтожен".
  - `TestBTR(Dt)`: -BTRCapture headless test (move/aim/fire/armor-hit/kill asserts +
    BTRInGame.png/BTRClose.png screenshot requests when a renderer is available).
- Wiring: `RangeGameMode.h` (BTR members + API), BeginPlay `BuildBTR()`, tick dispatch
  (Driver25 / FreePlay&&OnFoot / main branch), `ResetCity()` → `ResetBTR()`,
  `RangeYard.cpp` registers BTR* materials into `BTRPaint`, `RangeTank.cpp` AdvanceShot
  dispatches player shell hits on BTRActor → `HitBTR`.
- Verification: build Succeeded; `-BTRCapture` → **BTRTest PASS moved=1 aim=1 shots=1
  armorHits=1 hull=88 dead=1**; `-SmokeTest` → **RangeSmokeTest PASS pieces=69 debris=48
  roof fallen=19** (no regressions). In-engine screenshot NOT possible in this session
  (-windowed and -RenderOffScreen exit silently — no display/GPU context); model visually
  confirmed via Blender EEVEE previews + exact .bin bounds instead.
- Gotchas fixed during the pass: ResetBTR must NOT reset BTRCheck (test loop re-entered
  StreetStart every frame → 256k log lines); FVector `.Distance(x)` member not usable —
  use `FVector::Dist(a,b)`; APawn has GetActorLocation, not GetComponentLocation;
  include Engine/StaticMeshActor.h for Detail() return type.

## Facade pass (released in v0.6.1)
- `Tools/blender/soviet_buildings.py` (3 archetypes) → FBX in `Content/Buildings/`
  (Khrushchevka_5f 2432x1841x1780, Stalinka_6f 4080x3490x2450, Panel_9f 5661x2232x2880 cm).
- `Tools/import_buildings.py` imports via pythonscript headless (renames stripped
  underscores back); facade colors mapped in Paint() (RangeYard.cpp).
- City analysis: `node Tools/analyze-city.cjs` — facade-colored sections only in Works.bin.

## Key facts
- .bin format: sections of (uint32 color, int32 vertexCount, vertexCount*3 float32 xyz);
  code multiplies by 100 (cm). Names prefixed `Rival` → RivalPaint, `BTR` → BTRPaint.
- Tools/Run.ps1: -BuildOnly / -SmokeTest; headless tests exit via
  RequestExitWithStatus(false, pass?0:1) → exit code 1 even on PASS (project convention).
- UE 5.9 at `$env:USERPROFILE\Epic Games\UE_5.9`; Blender 5.3 at Program Files.
- Machine session has no usable display for UE windowed/offscreen rendering.