# Pulse Run — Project 7

Ping Phong: Heran Wang (hwang349) and Qianmo Qin (qqin3).

A finite floating-track runner integrating Heran's rigid-body translation and particles with Qianmo's final P6 HDR and Bezier camera paths. The level is approximately 318 m (about 24.9 s at its fixed 12.75 m/s), with a quiet opening and increasingly dense, authored hazard sequences inspired by Rolling Sky. The scene uses a pink-purple neon palette, collision shattering, music and outcome sounds.

## Build

Requires C++20, CMake 3.16+, Qt 6 Widgets/OpenGLWidgets/OpenGL and desktop OpenGL 3.3. GLM/GLEW source is included. No external physics engine, Python runtime or scene-file submodule is required to run the game. Audio assets are embedded; Windows uses WinMM and macOS uses AudioQueue. Qt Multimedia is not required.

Open `CMakeLists.txt` in Qt Creator, select your desktop Qt 6 kit, configure Release, build and run **pulse_run**. On macOS use your own Qt kit and a fresh build directory; do not reuse the Windows cache.

Windows PowerShell on Heran's computer:

```powershell
$env:PATH = 'C:/Qt/Tools/mingw1310_64/bin;C:/Qt/6.9.3/mingw_64/bin;C:/Qt/Tools/Ninja;' + $env:PATH
& 'C:/Qt/Tools/CMake_64/bin/cmake.exe' -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.9.3/mingw_64 -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe -DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/Ninja/ninja.exe
& 'C:/Qt/Tools/CMake_64/bin/cmake.exe' --build build --parallel 4
& './build/pulse_run.exe'
```

## Play and presentation

Click the viewport for keyboard focus. Space or Start runs the 3 s course preview and 1.5 s camera handoff, then starts the ball. Steer with A/D or Left/Right; there is no jump. Space pauses/resumes. R or Reset restores the simulation, particles, debris, camera and audio. F1 hides/restores the sidebar for recording.

The presentation menu contains four choices:

- **Play / Pulse Run**: the full finite course, fixed at 12.75 m/s. Cyan spikes are fixed, pink spikes move, and missing tiles cause a fall. Music starts with gameplay, failure stops it and plays a short cue, and completion plays a celebration once.
- **Showcase / shatter and debris**: an automatic spike collision at game speed. Watch 32 solid fragments scatter, collide with the track, tumble, bounce and settle. R repeats.
- **Showcase / cliff fall**: the ball loses platform support and falls without shattering.
- **Showcase / particle trail**: inspect the pink-purple spray at game speed. Press B for a separate outward burst during motion; the counter confirms each burst. Change emission or disable the trail to inspect bursts alone. R repeats the short run and clears the counter.

The sidebar contains HDR tone mapping, exposure (0–5), particle emission (0–3000 per second), the trail toggle, opening preview duration (2–20 seconds, default 3), and a game audio on/off switch. Use the computer volume controls to adjust loudness. Controls appear only in relevant scenes. Mass, gravity, force, particle lifetime/speed, random seed and capacity use their existing defaults and are no longer exposed in the presentation interface. B is a manual particle debug shortcut while the ball is intact; it does nothing after shattering, failure or completion. Existing collision particles finish fading after death. The Burst button was removed.

Standalone showcases are silent. Reset or Replay restarts the current scene. For the timed recording plan and English narration, see [DEMO_SCRIPT.md](DEMO_SCRIPT.md).

## Integration

- One fixed 120 Hz simulation controls player physics, obstacle motion and particle updates; camera and audio follow the same lifecycle.
- The authored course combines fixed obstacles, full-width sweepers, gaps and paired hazards. Discrete-input route tests exercise holds, small changes, large changes and timed crossings through the full course.
- Connected cubic Bezier curves preview the track and blend into a centered rear camera. The ball remains at spawn until the handoff finishes.
- Rigid-body translation supplies gravity, steering forces and contacts. Spikes cause one shatter event. Thirty-two convex fragment meshes use ground/obstacle contacts, friction, damping, rotation and sleep; resting debris persists until reset.
- Continuous pink-purple particles spray behind the ball and respond to gravity and drag. Impact particles burst once. Particles shrink, change color, fade and expire, and render as depth-tested instanced billboards with additive blending.
- Geometry and particles share an RGBA16F target. Bloom extracts and blurs bright regions; exponential exposure tone mapping and sRGB encoding happen once before the Qt HUD. Disabling tone mapping clamps the same HDR image for comparison.
- Offscreen rendering uses up to 4x MSAA with a resolve pass, and an internal resolution cap of 1920x1080. Geometry culling accounts for box extent so the long showcase track remains visible.
- Music and outcome clips are embedded PCM audio. Pause, resume, reset, mute and volume are supported. Failure/victory cues play once and replace the background music.

## Validation

```powershell
& 'C:/Qt/Tools/CMake_64/bin/ctest.exe' --test-dir build --output-on-failure
& './build/pulse_run.exe' --capture-dir build/captures
& './build/pulse_run.exe' --verify-merge build/merge-check
```

45 core tests cover physics, particles, shattering/debris, complete safe routes, fixed-speed behavior and blocked manual bursts after destruction or terminal states. Audio tests cover assets, preview silence, start/pause/resume, failure/victory once, retry, looping, mute and volume. The visual capture suite also checks presentation-menu mapping and retains the ten internal validation scenes without listing them all in the UI. Existing P6 test sources and scenarios remain available for automated verification.

## Known limitations

The level is a finite, hand-authored course. Ball contacts use spheres versus axis-aligned boxes; fragment contacts use their convex geometry against road/obstacle boxes. Fragments do not collide with one another. Particles have no geometry collisions or shadows. There is no jump or arbitrary mesh collision solver. The ball's rolling appearance is visual; the project does not claim a general torque-driven rigid-body rotation solver. Windows/Intel OpenGL and native Windows audio are tested locally; the macOS code path still requires teammate verification.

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

## Audio sources

The synth music and electronic cues are generated by `tools/generate_audio.py`. The victory cue includes an edited excerpt of [Crowd Cheering by SoundsExciting](https://freesound.org/people/SoundsExciting/sounds/365132/), released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). See `resources/audio/SOURCES.txt` for provenance. NumPy is needed only to regenerate procedural audio, not to build or run the game.

## Presentation footage export

`pulse_run --demo-dir <fresh-output-directory> --encoder <absolute-ffmpeg-executable>` exports 1280x720, 30 FPS presentation clips with synchronized raw PCM audio and validation manifests. This separate export path uses the existing game renderer and simulation. Successful clips are cached in the chosen directory, so use a fresh directory after changing game code. The full run uses the validated discrete left/right input replay; slow shots are time-scaled and labeled by the editor.

`tools/assemble_demo.py` assembles the 126-second picture lock, title cards, feature comparisons and member credits. It expects the source clips in `build/demo-footage` and the optional `imageio-ffmpeg` tool package in `build/video-tools`. Neither Python nor FFmpeg is needed for ordinary gameplay. The exported picture lock contains game audio; the final voice mix is pending the two members' recordings.
