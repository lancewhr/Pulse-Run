# Pulse Run — Project 7

Ping Phong: Heran Wang (hwang349) and Qianmo Qin (qqin3).

A finite floating-track runner integrating Heran's rigid-body translation and particles with Qianmo's final P6 HDR and Bezier camera paths. The first merged level is approximately 318 m (about 46 s at the default speed), with a quiet opening and increasing hazard density. This is the first integration version for further level and art refinement.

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

Click the viewport for keyboard focus. Space or Start plays the course preview (7 s plus 1.5 s handoff); the ball stays at spawn until it ends. Then steer with A/D or Left/Right. Space pauses/resumes preview and gameplay. R or Reset restores ball, obstacles, particles, random seed, clock and camera together. Failure and completion also accept Space to return to the start. B triggers a standalone particle burst.

Avoid coral blocks and missing tiles. There is no jump. The final green gate marks completion. The native Qt sidebar retains all nine P6 demonstrations and diagnostic controls, and adds tone mapping, exposure and preview duration. Physical/seed changes reset the scene. Speed defaults to 7 m/s; the user's 140 upper limit is retained as an experiment, not a playable difficulty guarantee.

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

27 core tests cover physics/particle correctness and an actually simulated route through the extended course. The integration check exercises the actual viewport update code for preview, pause, handoff, reset and centered camera, then tests HDR values above 1, exposure/comparison renders, full course completion, failure and terminal-state stability. It writes PNGs and `merge_report.json`. The measured gameplay workload includes 120 Hz simulation, rendering, framebuffer readback and GPU completion for 90 frames; it is a local measurement, not a guarantee for other hardware. See `VALIDATION.md` for results.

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

GLM/GLEW are the course-provided dependencies; retain their included license notices.
