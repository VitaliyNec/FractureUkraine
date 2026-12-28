# FRACTURE: Ukraine

A single-player tactical first-person game. The goal of the first campaign is an artistic story of a Ukrainian unit in Mariupol in spring 2022. Allies and adversaries are AI-controlled. We plan a single open world with persistent destruction. [The visual reference](Docs/Concept.png) shows a fictional industrial location.

## 0.6.1 · Browser range

Open Preview/index.html in a WebGL-capable browser. "Demo shot" resets the scene and runs a repeatable shot with ×4 slowdown. In tank mode, point the mouse at a building or the ground. Left click fires, holding repeats shots, right click rotates the camera, the wheel changes zoom. The shell checks the nearest collision along the segment of motion. A hit detaches the struck fragment, and debris moves under game physics. Speeds and damage are approximate. The contact peak shows an estimate for body collisions, not shell energy. Saving is available after a hit. For the old controls, switch "Mode · tank" to manual. Slabs and columns fall under gravity. Mouse to rotate, wheel to zoom. You can slow time, pause, and save the motion. Loading pauses the scene. Old scheme saves are kept separately.

Cannon-es models contact between free-standing rigid bodies. The frame settles under g = 9.81 m/s² at a 1/120 s step. Concrete density in the model is 2.4 t/m³. A click splits a column along inclined planes, preserving mass, center of mass, and the velocity field. Slab connections weaken. The first click adds no impulse. A second click on any block of that column shatters four blocks into 32 pieces and gives them opposing impulses. For clearance, small debris linear dimensions are reduced by 10% while mass is preserved. The speed on the panel is the current maximum downward vertical speed. The energy peak is an estimate for a single contact from the closing normal speed and the effective mass including rotation. This measure helps model damage of deformed connections and does not give the total collapse energy. Each slab holds 13–16 convex fragments of different mass and shape. "Reset" generates a new Voronoi diagram for each floor. The load determines which of the pre-built boundaries will fail. Chips on the faces are visual. Slab height is averaged over the area. Differences in tilt and offset between neighboring sections cause cracks. After a crack, the softer connection models the action of steel rebar until rupture. The "Rebar" button shows the grid. The first click on an intact section damages the concrete along its edges, a second click breaks the weakened connections. Thresholds are approximate; individual bars are shown graphically. Saves 0.2–0.4 are stored separately.

To rebuild the browser version from Tools/Renderer run

    npm ci
    npx esbuild main.mjs --bundle --minify --outfile=../../Preview/range.js

## Windows build

Verified build of FractureUkraineEditor Win64 Development with UE 5.9.0, MSVC 14.52 and SDK 10.0.26100.0. To run the built range, open Start-Range.cmd. By default the engine is expected at %USERPROFILE%\Epic Games\UE_5.9. To rebuild and run from the project root use PowerShell

    .\Tools\Run.ps1

The -BuildOnly flag skips launching after the build. -EngineRoot points to another engine folder. -SmokeTest runs three shots without graphics. To save frames to Saved/Screenshots/WindowsEditor use -game -RangeCapture. In the editor, press Play. The range is created on the Entry map at game start.

## Tank and destruction in UE 5.9

- F restores the demo frame and runs three shots. T toggles ×4 slowdown.
- Left click fires toward the cursor, holding repeats shots. Right click controls the view, WASD moves the camera, Home returns to the starting view.
- M toggles tank and direct damage. R creates a new frame. K and L save and load part and debris positions in a separate v2 slot. Velocities, broken connections and decorative bars are not saved.
- Slabs have 19 convex pieces. Connected sections rest on columns by a simplified diagonal-pair rule. After losing support, Chaos physics with breakable constraints takes over. A direct hit detaches a slab piece or shatters a column into 24 chunks. The shell and destruction thresholds are approximate. The tank and surroundings are decorative, without collisions.

[Start](Docs/TankReady.png) · [Breach](Docs/TankImpact.png) · [Collapse](Docs/TankCollapse.png)

## Tests and continuation

    node Tools/test.cjs

Browser-model tests require the Tools/Renderer dependencies and Node.js 24. The browser and UE use different physics models.

The Git backup stores pinned versions. To update after a commit, use a new file name.

    git bundle create Backups/next.bundle --all
    git bundle verify Backups/next.bundle

A copy on the same disk can be used to restore the repository, but it will be lost too if the disk fails.