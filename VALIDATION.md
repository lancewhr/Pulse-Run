# Fixed-speed course validation

Local Windows / Qt 6.9.3 MinGW / Intel(R) Graphics / OpenGL 3.3.

- Release build passed.
- 33 core tests passed through the 318 m course at fixed 12.75 m/s. The 18 events preserve all six hazard types and seven mixed encounters. Paired yellow movement expands from a 0.8-0.9 m span to 2 m, reaching both lane centers on the side opposite a fixed red block or gap.
- All 18 keyboard route runs completed without collision or fall. Inputs used left/right/release at 20/30/60 Hz, offsets of -0.1/0/+0.1 m and delays of 0/50 ms. Every run included at least three changes above 3.4 m, six changes between 1.2 and 2.8 m, and two holds below 0.35 m. Two measured changes above 3.4 m occurred from row 69 onward, completing the right/left finish sequence. Minimum sphere-to-obstacle surface clearance was 0.482953 m. This is a tested margin, not arbitrary-input tolerance.
- Every obstacle footprint is supported. Actual collision simulations verified that eight full-width movers visit all three lanes and five paired movers visit both available lanes while never threatening the excluded lane. Compound three-lane tests verified independent fall/fixed/moving effects and a supported timed passage. Complete-prefix checks found two holds and eleven required responses; holding can fail through the encounter's red block, mover or gap. At the 16 m observation, ten responses move toward the visible mover position and one away.
- Demo mass/gravity/restitution changes do not alter the fixed runner physics or sweeper replay timing.
- Integrated viewport checks all passed: 9 s preview holds player, preview/game pause, handoff starts gameplay, fixed forward speed, centered rear camera, reset clears playback/particles, failure, complete route through the actual viewport update using discrete input, stable terminal player, restart Ready, and no OpenGL errors.
- HDR peak linear RGB was 1.26367 1.9541 1.76758. Captures were saved under ignored build/two-lane-check. The expanded paired mover and finish sequence were visually inspected; the ball keeps its normal specular highlight and no extra rotating marker.
- 90 consecutive gameplay frames with two physics steps per frame, guaranteed framebuffer rendering/readback and GPU completion: 47.5 FPS locally at the default window size. Internal scene resolution is capped at 1280x720; Qt HUD uses full window resolution. Other systems are unverified.

Reproduce with the README commands; use --verify-merge build/two-lane-check for the integrated capture/report directory. This does not replace final course submission or video validation.
