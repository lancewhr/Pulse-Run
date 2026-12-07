# First merge handoff for Qianmo

Open this repository's CMakeLists.txt with your local Qt 6 desktop kit and run pulse_run. Start triggers the preview; test pause during both preview and gameplay and R during each phase. Run the core tests and --verify-merge after changes.

## Where to refine the level

- `src/course.h`: number of rows, finish Z and ordered gate rows/safe lanes. Each tile row is 4 m; lanes are X=-2,0,2; forward is -Z. Gate row r is at Z=2-4r. `routeTarget` is a test driver, not automatic player steering.
- `Simulation::reset` in `src/simulation.cpp`: produces visible/collidable boxes together. Early gates remove one lane; later gates remove two, while leaving the listed safe lane. Moving obstacles stay confined to the unsafe side. Extend generation here for richer arrangements. Verify a route after every layout change; adjust the test route if the intended route changes.
- `src/viewport.cpp::scene`: uses world box/body poses for rendering. Do not add decorative geometry that appears traversable but lacks matching support. Adjust colors, lights and finish gate here.
- `src/camera/camerapath.cpp`: Qianmo's connected-curve implementation with control points expanded for this course. Keep gameplay follow offsets X=0 in both position and target. Current offsets are (0,6,10) and (0,.25,-4).
- `Viewport::advanceFrame`: one integration clock. Preview holds the simulation Ready through the 1.5 s handoff; after that simulation starts. One reset clears everything. Do not introduce another timer or scripted ball.
- `src/rendering/hdrtarget.*`, `resources/shaders/display.*`: Qianmo's HDR target/display pass, adapted to accept independent output dimensions for the internal resolution cap.
- `resources/shaders/default.frag`, `src/renderer.cpp`, `SceneLightData::intensity`: unified physical-light interface; preserve HDR intensities and linear-space particle pass.

## Remaining work

Refine obstacle variety, level detail and visual composition; tune player difficulty manually; test macOS build and frame rate; polish final UI and prepare the <=4 minute demo. Current high speed slider values are diagnostics, not validated play settings. Keep build products and captured frames outside Git. See README and VALIDATION for the current state.
