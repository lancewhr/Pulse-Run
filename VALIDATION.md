# First merge validation

Local Windows / Qt 6.9.3 MinGW / Intel(R) Graphics / OpenGL 3.3.

- Release build passed.
- 27 core tests passed, including a complete simulated route through the 318 m level.
- Integrated viewport checks all passed: preview holds player, preview/game pause, handoff starts gameplay, centered rear camera, reset clears playback/particles, failure, complete route, stable terminal player, restart Ready, and no OpenGL errors.
- HDR scene inspection found peak linear RGB: 4.14844 3.31641 2.51758. Tone mapping off, zero exposure, normal HDR and preview/gameplay/failure/complete captures were saved under ignored build/merge-check.
- 90 consecutive gameplay frames with two physics steps per frame, guaranteed framebuffer rendering/readback and GPU completion: 63.7 FPS locally at the default window size. Internal scene resolution is capped at 1280x720; Qt HUD uses full window resolution. Other systems and maximum slider speeds are unverified.

Reproduce with the README commands. This is an initial integration validation, not final course submission or video validation.
