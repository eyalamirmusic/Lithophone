# Lithophone

A short 3D game in C++20 built on EACP, EACPModels and MakeASound.

## Screenshots

| | |
|---|---|
| ![Title](docs/images/title.jpg) | ![Night run](docs/images/night-run.jpg) |
| ![A strike](docs/images/strike.jpg) | ![Round three at sunrise](docs/images/sunrise-round.jpg) |
| ![Finale: Pip and the Heart](docs/images/finale-pip.jpg) | ![Finale: sunrise](docs/images/finale-sunrise.jpg) |

Captured headlessly from the autoplay bot's playthrough.

## What it is

Before dawn, five singing stones stand around a pool with a tall monolith, the Heart, on
its islet. You are Pip, a small lantern robot with a mallet. The Heart calls, the stones
light up and ring in order, and you run to them and strike them in the same order. There
are three rounds, of 3, 4 and 5 notes, and each one you complete raises the sun, from deep
night to sunrise. A wrong note makes the stones sing the phrase again. A game takes about
two minutes; afterwards the stones are free to play.

All models, textures, animation, sound and music are generated in code. The only art file
in the repository is the app icon.

## How to play

| Action | Keyboard and mouse | Gamepad | Touch |
|---|---|---|---|
| Start, on the title | any key except Escape, F and modifiers, or a click in the window | any button, or the right trigger | tap |
| Move | WASD or arrow keys | left stick | drag on the left |
| Look | mouse | right stick | drag on the right |
| Jump | Space | south button (A) | the large button |
| Strike | left click or E | west button (X) or right trigger | the button beside it |
| Restart | R | Back | the replay button, once the game is won |
| Full screen on or off | F | none | none |
| Quit | Escape or Cmd+Q | none | none |

The on-screen controls show from the start on a phone or tablet, and elsewhere from the
first touch. They hide while a keyboard, mouse or gamepad is used.

Restart does nothing special on the title. In a game it skips the title and picks a new
melody. If you wait too long to answer, the stones sing the phrase again.

## Building and running

CMake 3.31 or later and Ninja. CPM fetches the dependencies at the commits pinned in
`CMake/Find*.cmake`:

| Dependency | Pin |
|---|---|
| `eyalamirmusic/eacp` | `40475a94c6960ccd58cb2781ceedc66c9632e8ab` |
| `eyalamirmusic/eacpmodels` | `f2691a2f87312046091bc969085c3f8edc5bbeb1` |
| `eyalamirmusic/MakeASound` | `4ccdcd2d4c9e11d7f7b75470fb239fb00aa1f46a` |
| `jrouwe/JoltPhysics` | `v5.7.0` |

NanoTest, used by the tests only, is not pinned: it follows `main`.

    cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target Lithophone
    open build/bin/Lithophone.app

Link-time optimisation is off by default; `-DLITHOPHONE_LTO=ON` turns it on. To pass
flags, run `build/bin/Lithophone.app/Contents/MacOS/Lithophone` directly. With no flags
the game starts in full screen, with sound.

For browsers with WebGPU, `cmake --preset web && cmake --build --preset web` builds with
Emscripten. Publish `index.html`, `isolation.js`, `Lithophone.js` and `Lithophone.wasm`
from `build-web/bin` together, over https. The game uses threads, so the host should send
`Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`;
where it cannot, as on GitHub Pages, `isolation.js`, a service worker, adds them.

**Quality and resolution**

- `--quality web|low|medium|high`: chosen from the GPU's name by default. Medium adds
  ray-traced reflections, high also ray-traced ambient occlusion, where the device
  affords them. Web, the lightest, is what a browser gets.
- `--render-height N`: the tallest drawable of a window in pixels, 0 for no limit. The
  default is 1080 on web and low, 1440 otherwise.
- `--render-scale S`: holds the scene at this share of the drawable's sides, 0.25 to 1.
- `--no-dynamic-resolution`: stops the scene's scale from following the GPU time.

**Window**

- `--windowed [WxH]`: does not start in full screen; 1280x720 points by default.
- `--no-hud`: leaves out the text and interface.
- `--quit-after S`: closes the window after S real seconds.

**Sound and melody**

- `--mute`: opens no audio device. The sound is still computed, because the stones' glow
  follows it.
- `--seed N`: picks the melody and seeds the music. The place itself never changes.

**Headless capture and the bot**

- `--out file.png`: writes one frame and exits, with no window or audio device.
- `--at S`: the simulated second to capture; 2 by default.
- `--size WxH`: the picture's size; 1600x900 by default.
- `--draw-seconds S`: how long before the picture drawing begins; 1 by default.
- `--wav file.wav`: with `--out`, writes the sound up to the picture. The score alone goes
  to `file.wav.score.wav` and a list of the sounds asked for to `file.wav.txt`.
- `--autoplay`: a bot plays, through the same controls as a person. Works in a window too.

**Debugging**

- `--log`: prints phase changes, with simulated times and strikes; without the bot, also
  where Pip and the camera are, twice a second.
- `--timing`: prints average frame times at the end.
- `--physics-report`: prints the cost of the physics and its contacts at the end.
- `--phase NAME`: starts in Title, Intro, Calling, Responding, Wrong, RoundComplete,
  Finale or FreePlay.
- `--dawn D`: holds the dawn at 0 to 1. `--dawn-sweep S` takes it from 0 to 1 in S seconds
  and logs the look.
- `--detours`: with `--autoplay`, the bot also errs, jumps, wades, kicks a rock and rings
  the chimes.
- `--portrait D`: stays close on Pip, D degrees round from his front toward his right.
- `--visit pool|chimes`: with `--autoplay`, the bot goes there instead of playing.
- `--no-effects`: no light effects or particles. `--plants D`: planting density, 0 to 1.

## How it uses each library

**EACP.** The app, window, menu, input and argument parsing are EACP's. Three modules
write their own shaders in its C++ shader language:

- `litho_Particles` simulates fireflies, dust, sparks and the finale's rising lights with
  five `ComputeProgram` kernels. The particles stay in storage buffers on the GPU.
- `litho_FX` has four scene effects: pulse rings on the ground, glow halos, the Heart's
  beam and the aurora. They are EACPModels `SceneEffect`s with composed EACP programs.
- `litho_HUD` draws antialiased signed-distance shapes in one instanced `ShaderProgram`
  draw, and text with EACP's `TextRenderer`.

**EACPModels.** The content modules return CPU `Model`s. `litho_Render` merges them into
one, uploads it once, and per frame sets the world matrices, the scarf's skin palette,
the lights and the emissive materials. It also moves the sky and its key light, runs the
pool's ripple simulation, hands plant materials to the renderer's wind, and enables
ray-traced reflections. `litho_Look` turns the dawn into settings for atmosphere, fog,
light shafts, shadows, bloom, grading, temporal antialiasing, wind and water.

**MakeASound.** Only `litho_Audio` links it. A `Processor` runs in its `Engine` and
`DeviceManager`; the game thread sends events through its `SPSCQueue`. Levels come back
through atomics, so a stone's glyph glows with the envelope that is being heard. The same
processing renders offline, without a device, for tests, captures and recordings.
`litho_Music` has no audio dependency: the app plugs it into the engine as a source.

| Module | What it does |
|---|---|
| `litho_Core` | Layout constants, terrain height, dawn keyframes, seeded random numbers and noise |
| `litho_Kit` | Procedural mesh, texture and material toolkit |
| `litho_Audio` | Synthesized stones, chimes, rocks, footsteps and water; space, mixer, device |
| `litho_Music` | Generative score and ambience |
| `litho_Physics` | Jolt wrapper: world, bodies, character controller |
| `litho_Camera` | Follow camera, focus, cinematic moves, shake |
| `litho_Game` | Phases, melody, call and response; pure logic |
| `litho_Touch` | Fingers to controls: floating stick, look, buttons and their layout; pure logic |
| `litho_Anim` | Pip's rig and procedural animation |
| `litho_World` | Terrain, cliffs, pool bed, boulders, far ridges |
| `litho_Stones` | Singing stones, Heart, glyphs, paving, loose rocks |
| `litho_Flora` | Grass, small plants, the chime tree and its chimes |
| `litho_Character` | Pip's model |
| `litho_Render` | Scene assembly and the driven renderer; quality and dynamic resolution |
| `litho_Look` | Everything about the picture that follows dawn |
| `litho_FX` | Custom scene effects |
| `litho_Particles` | Compute-simulated particles |
| `litho_HUD` | Title, phrase tracker, prompts, hints, end card, on-screen touch controls |
| `litho_Preview` | Harness that renders one module's content by itself |

The modules meet in `Apps/Lithophone`; `docs/app.md` describes it.

## How it was verified

- Headless captures of the game, played by the bot, and of most modules through previews.
- Test suites for 14 modules in `Tests/`. Look, FX, Particles, HUD, Preview and the app
  itself have none and were judged from pictures.
- An offline recording of a whole session's sound, made by the game itself.

Nobody has yet tried the following, so check these first:

- full screen on a high-resolution display;
- a person playing, with keyboard and mouse, with a gamepad or by touch;
- sound through a live audio device;
- any machine other than the Mac Studio it was built on.

## Continuous integration

`.github/workflows/build.yml` runs on every pull request, every push to `main` and every
night at 03:00 UTC:

- **macOS** builds everything in Release for both arm64 and x86_64 and runs all the
  test suites.
- **Linux** (GCC and Clang) and **Windows** (MSVC and Clang, each on x64 and ARM64) try
  the same build and tests. The game was not written on either, so these lanes are there
  to find what breaks. They do not hold back the deployment.
- **Web Emscripten** builds the game for browsers with the `web` preset and keeps the
  page as the `lithophone-web` artifact of the run. It does not open the page yet.
- **Deploy to GitHub Pages** runs on pushes to `main` alone, once the macOS and web
  builds pass, and publishes that page. It needs Pages switched on for the repository,
  with GitHub Actions as its source.

## License

MIT. See [LICENSE](LICENSE).
