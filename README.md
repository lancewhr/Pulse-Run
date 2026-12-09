# Pulse Run

<img width="1256" height="814" alt="Screenshot 2026-12-09 at 02 49 32" src="https://github.com/user-attachments/assets/93877bf9-9973-4ed6-976b-aa5ef1472c55" />

Pulse Run is a 3D obstacle-dodging game inspired by *Rolling Sky*. It combines Heran Wang's rigid-body translation and particles with Qianmo Qin's HDR rendering and Bézier camera paths.

## Play

Open `CMakeLists.txt` in Qt Creator with a desktop Qt 6 kit, then build and run `pulse_run`. Click the game view to focus it.

- **Left/Right** or **A/D** to steer.
- **Space** to start, pause, or resume.
- **R** to restart.

## AI Use

We used ChatGPT 6.2 to remove unused code and build the level (json) editor.

## HDR

The renderer draws the scene and particles into an RGBA16F framebuffer and applies bloom to bright areas. The sidebar has an **HDR tone mapping** toggle and an **Exposure** slider from 0 to 5, with a default of 2. **Visual Speed** changes how quickly the track appears to approach without changing gameplay speed or music timing.

## Level Editor

Click **Edit Level…** to open `levels/course.json`. Paint individual cells on the three-lane grid:

- **Gap** removes the floor.
- **Fixed** places a stationary spike block.
- **Moving** places a block that sweeps between two draggable endpoints. Set its starting beat and round-trip duration, then preview the motion with the beat slider.
- **Glass** supports the ball and drops straight down once the ball has rolled off.

Drag with **Select** to edit multiple cells at once. Add rows before the finish or delete selected rows. Set the course BPM and first-beat offset, and enable **5 rows per 4 beats** to tie the ball's speed to the music. **Save** writes the JSON. **Playtest** runs the current draft.

## Sources

- [P7 handout](https://cs1230.graphics/projects/final/)
- [P6 handout](https://cs1230.graphics/projects/final/gear-up/)
- [Feature list](https://cs1230.graphics/projects/final/final-features/)
- [Revised proposal](https://docs.google.com/document/d/1ACra4R1cfIc0Rw698KSXuHQWGMbZ1qbFozm-S0oiSSo)
- [Baraff rigid-body notes](https://www.cs.cmu.edu/~baraff/sigcourse/notesd1.pdf)
- [Particle instancing reference](https://www.opengl-tutorial.org/intermediate-tutorials/billboards-particles/particles-instancing/)
- [HDR reference](https://learnopengl.com/Advanced-Lighting/HDR)
- [Bézier camera reference](https://publications.scss.tcd.ie/tech-reports/reports.94/TCD-CS-94-18.pdf)
- [Rolling Sky publisher description on Nintendo](https://www.nintendo.com/us/store/products/rolling-sky-switch/)

## Assets

- **Music:** "a tiny creature learns to speak" by a tiny creature.
- **Sound effects:** The death and level-complete sounds from *Geometry Dash* by RobTop Games. [Geometry Dash](https://geometrydash.wiki.gg/wiki/Geometry_Dash)
