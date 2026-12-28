# FractureUkraine — project state (checkpoint 2026-12-28, BTR-80 photo-accurate v2 + doctrine AI)

Task history: Soviet facade pass (DONE, released) → BTR-80 enemy APC v1 (DONE) →
photo-accurate BTR-80 v2 + non-suicidal doctrine (DONE, this pass).
Release v0.6.1 published: https://github.com/VitaliyNec/FractureUkraine/releases/tag/v0.6.1
(github.com/VitaliyNec/FractureUkraine, branch main; gh CLI broken — `read:org` scope
missing, uploads go through REST API + uploads.github.com).

## BTR-80 photo-accurate v2 + doctrine AI — DONE (2026-12-28)
- User feedback on v1: "едет прямо на цель и стреляет как камикадзе, не как на рисунке".
  Research: real BTR-80 refs downloaded from Wikimedia Commons to %TEMP%\btr_refs and
  reviewed (base BTR-80 = 14.5-mm KPVT; the 30-mm 2A42 turret belongs to BTR-80A; user's
  clipboard sketch confirmed as genuine base BTR-80 silhouette).
- Model rewritten in `Tools/blender/btr80.py`: 31° flat glacis with twin OPEN windscreen
  flaps (`slab()`), convex armoured side belt + sill blocks + wheel-arch trim annuli
  (`ring()`, replaces capped `cyl()` discs that hid the wheels), 4 axles @ (262,100,-62,-224)
  with tread lugs/hubs, 3 firing ports + rotary handles per side, access hatch, grab rail,
  engine-deck louvers, troop roof hatches, snorkel, rear doors/tail lamps, fenders,
  headlights/blackout lamps, winch, tow shackles, antenna; low faceted BTR-80A turret
  (r56→r42, 16 seg) with mantlet RIGHT of centreline (-Y), 4 smoke dischargers front-left,
  open cupola lid, loader hatch, bustle rack; 2A42 gun w/ trunnion, thermal sleeve, muzzle
  brake, coaxial PKT. EEVEE previews re-reviewed: silhouette reads as BTR-80.
- Exports three `.bin` meshes to `Content/City/` (metres; LoadSceneMesh x100 → UE cm):
  `BTRHull.bin` (7 sections, 4260 tris, bounds m [-3.95,-1.51,-0.08]..[3.78,1.51,3.10]),
  `BMPTower.bin` (4 sections, 454 tris), `BTRGun.bin` (3 sections, 252 tris);
  node parse check: endOK true for all three. .bin gotchas: tris only, winding (a,c,b),
  floats written v/100.
- Rig mirrored in C++: tower parent hull @ (30,0,170), gun parent tower @ (52,-16,24) pitch
  -4°; muzzle flash + round spawn now on BTRGun @ (132,0,0); recoil pulls gun back on fire.
- New `Source/FractureUkraine/BTR.cpp`:
  - `BuildBTR()` bare AActor + scene pivots + LoadSceneMesh + 2 UBoxComponent bounds
    (Block Visibility+Vehicle only) + tracer (Detail 0xffc04a) + muzzle point light.
  - `ResetBTR()` restores BTRPaint colors, pose, default spawn (-3800,-10600,-6) yaw 76.
  - `UpdateBTR(Dt)` AI rewritten as engagement doctrine (no more kamikaze charge):
    state machine BTRMode 0 approach / 1 peel-off / 2 flee / 3 stand-off hold;
    HP<=55 → flee (never fires), hit-flash or dist<1150 → peel off, dist>3200 → approach,
    dist<1900 → peel; target speeds 620/-430/760 (+180 fleeing); obstacle probes
    (ECC_Visibility, forward 560 + sides ±40°) arc around blockers instead of stopping;
    RoadHeight ground clamp; turret RInterpConstantTo 40°/s; burst fire 3×0.55 s then
    5.6 s reload, only when aimed (dot>.995) + LOS clear (target actor itself no longer
    counts as sight blocker); LOS sight range 9000.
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
- Test spawn/duel placement: `StreetStart()` now puts a live BTR at (-2560,-9400,-6) yaw 90
  (in-street clear lane); the old test spawn (-2348,-10060) sat behind a street-end scene
  piece (Actor_67/ProceduralMeshComponent) which blocked probes and LOS.
- Verification: build Succeeded; `-BTRCapture` → **BTRTest PASS moved=1 aim=1 stand=1
  shots=6 armorHits=6 hull=28 dead=1 aimmax=1.00**; `-RangeSmokeTest` → **RangeSmokeTest
  PASS pieces=69 debris=48 roof fallen=19** (no regressions). Aim check samples the running
  max dot (BTRAimMax) at test end, not a mid-turn snapshot. In-engine screenshot NOT
  possible in this session (no display/GPU context); model visually confirmed via Blender
  EEVEE previews + exact .bin bounds instead.
- Disclosure: the open UE editor session (PID 158116) was terminated to unblock UBT
  ("Unable to build while Live Coding is active" persisted after killing LiveCodingConsole);
  no unsaved artifacts were lost. Headless recipe that works: Start-Process or direct call
  of UnrealEditor-Cmd.exe with -game -nullrhi -nosound -unattended -nop4 -nosplash
  -NoLiveCoding -log <flag>; log lands in Saved\Logs\FractureUkraine.log.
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