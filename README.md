# Pulse Run — Project 7

Ping Phong: Heran Wang (hwang349) and Qianmo Qin (qqin3).

A finite floating-track runner integrating Heran's rigid-body translation and particles with Qianmo's final P6 HDR and Bezier camera paths. The level is approximately 318 m (about 24.9 s at its fixed 12.75 m/s), with a quiet opening and increasingly dense, authored hazard sequences inspired by Rolling Sky. This is an integration version for further level and art refinement.

## Build

Requires C++20, CMake 3.16+, Qt 6 Widgets/OpenGLWidgets/OpenGL and desktop OpenGL 3.3. GLM/GLEW source is included. No external physics engine, assets, Python runtime or scene-file submodule is required.

Open `CMakeLists.txt` in Qt Creator, select your desktop Qt 6 kit, configure Release, build and run **pulse_run**. On macOS use your own Qt kit and a fresh build directory; do not reuse the Windows cache.

Windows PowerShell on Heran's computer:

```powershell
$env:PATH = 'C:/Qt/Tools/mingw1310_64/bin;C:/Qt/6.9.3/mingw_64/bin;C:/Qt/Tools/Ninja;' + $env:PATH
& 'C:/Qt/Tools/CMake_64/bin/cmake.exe' -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.9.3/mingw_64 -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe -DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/Ninja/ninja.exe
& 'C:/Qt/Tools/CMake_64/bin/cmake.exe' --build build --parallel 4
& './build/pulse_run.exe'
```

## Play

Click the viewport for keyboard focus. Space or Start plays the course preview (9 s plus 1.5 s handoff); the ball stays at spawn until it ends. Then steer with A/D or Left/Right. Space pauses/resumes preview and gameplay. R or Reset restores ball, obstacles, particles, random seed, clock and camera together. Failure and completion also accept Space to return to the start. B triggers a standalone particle burst.

The 18 authored events mix six patterns: standalone gaps, red barriers, full-width sweepers, red plus two-lane yellow, gap plus red, and gap plus two-lane yellow. Seven encounters use combinations: three fixed/moving pairs, two gap/red pairs and two gap/moving pairs. A combined gap removes one lane for 8 m. Its yellow obstacle traverses both remaining lane centers, with a 2 m center-to-center span, while avoiding the missing lane. Red/yellow pairs similarly exclude the fixed block's lane and sweep across the other two. Eight full-width sweepers span 4 m; five paired sweepers span 2 m instead of the previous 0.8-0.9 m. Frequencies and phases are authored individually, so passage depends on the arrival timing rather than a permanently open third lane. The last section changes from left to right at row 69, back to left at row 73, then returns to the middle at row 77. Holds, smaller corrections and reversals remain elsewhere. Two moving-obstacle approaches hold the incoming lane; eleven require a response to the encounter's mover, red block or gap. Phases freeze on pause and repeat on reset. The ball retains its normal specular highlight and no extra rotating marker. Continuous emitters show the cyan trail while playing; impacts emit orange sparks. Use Burst/B for a manual burst, or choose demonstration 09 to inspect two stationary emitters.

Avoid red/orange blocks and missing tiles. There is no jump. The final green gate marks completion. Forward speed is fixed at 12.75 m/s (1.5 times the previous 8.5); there is no speed slider. Steering response is tuned for this speed, while each sweeper has its own animation frequency. Lateral motion remains force-driven and vertical motion uses gravity/contact physics. The runner uses mass 1, gravity 9.81 and zero restitution. Demo physics controls are disabled during the playable course and remain available for the eight physics/particle demonstrations. The native Qt sidebar also includes tone mapping, exposure and preview duration. Demo physics/seed changes reset the scene.

## Integration

- One fixed 120 Hz simulation and one Qt update loop; the scripted teammate demo ball is replaced by the real physics player.
- Connected Bezier preview and smooth handoff into a centered rear camera. Gameplay eye and target have the same X coordinate as the player; vertical framing stays stable during a fall.
- Linear lighting with point/spot radiant intensity in W/sr, directional and ambient irradiance in W/m^2, normalized Lambert/Phong response and inverse-square distance attenuation. RGB tints/materials are linear; the numerical convention is radiometric, without spectral/photometric calibration.
- Opaque geometry and depth-tested additive particles share an RGBA16F target. Exponential exposure tone mapping and sRGB encoding happen once before the Qt HUD. The comparison switch clamps the same HDR image. HDR does not implement bloom.
- Gameplay omits geometry farther than 100 m ahead or 18 m behind and fades the distant scene; physics retains the entire course. The preview draws the full course. Scene rendering preserves aspect ratio and caps the internal target at 1280x720, then scales to the window; HUD remains at window resolution. No multisampling is used in this first merge.

## Validation

```powershell
& 'C:/Qt/Tools/CMake_64/bin/ctest.exe' --test-dir build --output-on-failure
& './build/pulse_run.exe' --verify-merge build/merge-check
```

33 core tests cover physics/particle correctness, supported obstacle footprints, intended moving-obstacle lanes, mixed responses, fixed runner physics and complete simulated routes. Full sweeps must threaten all three lanes; paired sweeps must threaten both available lanes without entering the excluded lane. Route validation includes 18 runs using only left/right/release commands at 20/30/60 Hz, target offsets of +/-0.1 m and up to 50 ms target-update delay. Every run must include at least three actual large changes above 3.4 m, six small changes of 1.2-2.8 m, and two holds below 0.35 m. Two large changes must occur from row 69 onward. Prefix simulations verify two holds and eleven required responses, including toward/away choices relative to the mover seen 16 m ahead. Each compound encounter is also simulated independently in all three lanes to verify the separate fall/fixed-collision/moving-collision effects and the timed safe lane. Completion requires no impact or fall and checks clearance; this establishes an achievable route with a limited tested margin, not arbitrary input tolerance. Reference targets are never used by player controls. The integration check exercises actual viewport preview, pause, handoff, reset, fixed speed, camera, HDR, discrete-input completion, failure and terminal states. It writes PNGs and `merge_report.json`. The measured workload includes 120 Hz simulation, rendering, readback and GPU completion for 90 frames; it is a local measurement. See `VALIDATION.md` for results.

## Known limitations

This first level uses hand-authored straight lanes, sphere-vs-axis-aligned boxes and prescribed translating obstacles. No angular physics, jump, arbitrary mesh collisions, particle collisions/shadows or bloom. The sidebar is still a development interface. Windows/Intel OpenGL is tested locally; Qianmo should verify his macOS Qt kit before further design work. Advanced decoration, music and final presentation are pending.

## Sources and ownership

Heran: physics, particles, original P5 renderer/geometry, gameplay and integration. Qianmo: CameraPath, GraphicsMath, HdrTarget and display/lighting shader from final `prjo6.zip`, adapted for the shared renderer, final track and centered gameplay view. Original P6 repositories remain separate and unchanged.

- [P7 handout](https://cs1230.graphics/projects/final/)
- [P6 handout](https://cs1230.graphics/projects/final/gear-up/)
- [Feature list](https://cs1230.graphics/projects/final/final-features/)
- [Revised proposal](https://docs.google.com/document/d/1ACra4R1cfIc0Rw698KSXuHQWGMbZ1qbFozm-S0oiSSo)
- [Baraff rigid-body notes](https://www.cs.cmu.edu/~baraff/sigcourse/notesd1.pdf)
- [Particle instancing reference](https://www.opengl-tutorial.org/intermediate-tutorials/billboards-particles/particles-instancing/)
- [HDR reference](https://learnopengl.com/Advanced-Lighting/HDR)
- [Bezier camera reference](https://publications.scss.tcd.ie/tech-reports/reports.94/TCD-CS-94-18.pdf)
- [Rolling Sky publisher description on Nintendo](https://www.nintendo.com/us/store/products/rolling-sky-switch/)

GLM/GLEW are the course-provided dependencies; retain their included license notices.
