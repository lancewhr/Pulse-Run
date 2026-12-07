# First playable version - handoff for Qianmo

Open this repository's CMakeLists.txt with your local Qt 6 desktop kit and run pulse_run. Start triggers the preview; test pause during both preview and gameplay and R during each phase. Run the core tests and --verify-merge after changes.

This version is the agreed gameplay baseline: fixed 12.75 m/s speed, mixed obstacle encounters, expanded two-lane yellow movement, large finish direction changes, normal ball highlights and no extra rotating white marker. The README describes building and controls; VALIDATION records the current checks. On macOS, configure your own fresh build directory with your Qt kit.

## Where to refine the level

- `src/course.h`: fixed 12.75 m/s speed and 18 events with six hazard kinds. Tile rows are 4 m; lane centers are X=-2,0,2; forward is -Z. Gaps last two rows. Pure Gap removes two unsafe lanes; compound gaps remove gapLane. Eight full sweeps span 4 m. Five paired sweeps use localAmplitude=1 (2 m span): moverCenterX is the midpoint of the two lanes not occupied by fixedLane or gapLane. movingLane identifies the lane occupied at arrival for component tests, not the movement center. Frequencies and phases are independent. `routeTarget` includes compound gap length and is only a validation driver.
- `Simulation::reset` creates visible/collidable geometry together. Gap/sweep rows are 23/60; fixed/sweep rows 35/50/69; gap/red rows 39/77. Paired sweeps must visit both available lane centers and remain clear of the excluded side. Every obstacle footprint must stay supported. The finish route crosses left-to-right at 69 and right-to-left at 73, then returns to the middle at 77. Mid-course rows 53/56 preserve a middle-to-left response before the next large crossing. Two moving encounters hold and eleven require a response. Verify all 18 keyboard routes, including two measured large finish changes, response variety, support and compound three-lane checks.
- `src/viewport.cpp::scene`: uses world box/body poses for rendering. The runner ball keeps normal material specular lighting; the extra rotating white marker is removed. Do not add decorative geometry that appears traversable but lacks matching support. Adjust colors, lights and finish gate here.
- `src/camera/camerapath.cpp`: Qianmo's connected-curve implementation with control points expanded for this course. Keep gameplay follow offsets X=0 in both position and target. Current offsets are (0,6,10) and (0,.25,-4).
- `Viewport::advanceFrame`: one integration clock. Preview holds the simulation Ready through the 1.5 s handoff; after that simulation starts. One reset clears everything. Do not introduce another timer or scripted ball.
- `src/rendering/hdrtarget.*`, `resources/shaders/display.*`: Qianmo's HDR target/display pass, adapted to accept independent output dimensions for the internal resolution cap.
- `resources/shaders/default.frag`, `src/renderer.cpp`, `SceneLightData::intensity`: unified physical-light interface; preserve HDR intensities and linear-space particle pass.

## Remaining work

Start with a macOS build and playthrough, then improve level detail, visual composition and final UI, and prepare the <=4 minute demo. The current gameplay/course is the first-version baseline. Any later gameplay, speed or obstacle-timing changes should preserve a verified safe route and rerun the core and viewport checks. Keep build products and captured frames outside Git. See README and VALIDATION for the current state.
