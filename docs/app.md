# The app: Apps/Lithophone

Read this before working on the app. It owns input, the fixed-step loop and all wiring
between modules, which never include each other. The flags are described in `README.md`
and parsed in `Main.cpp`.

## Files in Apps/Lithophone/Source

| File | What it is |
|---|---|
| `Main.cpp`, `Options.h` | Command line; chooses between a capture (`--out`) and a window |
| `GameWindow` | The window, full screen, quit, `--quit-after` |
| `Platform.h`, `MouseLock.h` | What a browser does differently: start-up options, quality, menu, Escape, pointer lock. One of `-Native.cpp` and `-Web.cpp` is built |
| `GameView` | Turns real time into fixed steps and draws between them; `skipAhead` steps without drawing |
| `App` | Owns all the parts and defines the order of one step |
| `Step.h` | The step: 120 per second |
| `GameState.h` | Plain data the parts exchange: `Controls`, `PipState`, `PlayerEvents`, `Progress`, `SoundLevels`, `LookState`, `Snapshot` |
| `Controls` | Keyboard, mouse and gamepads to `Controls` |
| `TouchReader` | Adapts `litho_Touch`: fingers to `Controls`, and whether the on-screen controls show |
| `Autoplay`, `AutoplayDetours` | The bot, and its extra errands for `--detours` |
| `Level` | Builds the content modules' models into one scene; collects colliders, landmarks and camera obstacles |
| `PhysicsSetup.h`, `PhysicsGround` | What physics needs to know of the level; the sampled height field |
| `Player` | Pip's movement and strikes, rocks and chimes, contacts |
| `PipAnimator`, `PipAnimatorPose.h` | Adapts `litho_Anim`: moods, footfalls, when the mallet lands |
| `PhysicsReport` | `--physics-report` |
| `Director` | Runs `Game::Session`; relays its events and Pip's to sound and picture; eases dawn |
| `Sound` | Adapts `litho_Audio` and `litho_Music`: device or offline rendering |
| `SoundRecording`, `SoundLog` | The WAV files and the text file of `--wav` |
| `Presentation` | Everything seen: poses, glows, lights, ripples, and the frame's order |
| `LookDirector` | Applies `litho_Look` for the current dawn to the renderer |
| `CameraDirector` | Picks the camera's shot for the phase; shake and rumble |
| `EffectsDirector`, `EffectsDirectorLandmarks.h` | Drives `litho_FX` and `litho_Particles`; where light comes from in the level |
| `EffectsDirectorTiming` | `FrameTiming`, for `--timing`: CPU, GPU and per-pass times |
| `HudDirector`, `Ending.h` | Feeds `litho_HUD`; how long the end card stands |

## How a frame flows

`GameView::update`, once a frame:

1. `readControls` gives the frame's `Controls`. Presses and turns wait until a step takes
   them, so none is lost or taken twice.
2. The frame's time, cut to 0.1 s, is spent in steps of 1/120 s. Each is `App::step`:
   - the bot replaces the controls under `--autoplay`;
   - `Player::act` and `Player::step`: movement, physics, animation, strikes;
   - `Director::step`: the session's rules, and events relayed to `Sound` and
     `Presentation`;
   - `App::observe` collects the `Snapshot`;
   - `Presentation::step`: glows, water, camera, effects, HUD;
   - `Sound::step`: due chimes and impacts. Offline it also renders the step's samples.

Touch: `GameView` takes touch events, so eacp sends no mouse events for fingers, and
`GameWindow::readControls` adds them through `TouchReader`.

- `usingTouch` starts as `primaryPointerIsTouch()`. A touch sets it; any use of keyboard,
  mouse or gamepad clears it. It decides only what the HUD shows and whether the pointer
  may be locked: hidden controls still answer the next touch.
- The replay button is there for all of free play, not just under the end card.
- A cancelled touch lets go of every finger and presses nothing. In a browser, eacp
  cancels them when the page is hidden or loses focus.
- Fingers never ask for the pointer lock: `MouseLock` gets the controls without them.

`GameView::render`, once per drawn frame: `Sound::update` follows device changes, then
`Presentation::render` interpolates between the last two steps:

1. `LookDirector::show`: sky, light, fog, exposure and grading for this dawn;
2. `poseWorld`: node matrices of Pip, the rocks and the chimes;
3. `lightWorld`: point and spot lights and emissive materials;
4. `flushRipples`: what disturbed the pool since the last frame;
5. `prepareEffects`: light effects and the particles' compute pass, with no pass open;
6. `GameRenderer::render`: commits the scene and draws it;
7. `drawOverlay`: the HUD, over the finished picture.

A window is capped at 60 frames a second. Captures run at 60 too, with dynamic resolution
off so that pictures do not depend on how busy the machine is.

## Recipes

All run on the build box through `tools/remote.sh` (see `CLAUDE.md`). `shot` adds `--out`
and `EACP_HEADLESS=1`, copies the picture back, and prints the last 20 lines of output.

    # The bot's game, 60 simulated seconds in, with the phase changes so far
    tools/remote.sh shot Lithophone shots/app.png --autoplay --at 60 --log

    # One moment, without playing up to it
    tools/remote.sh shot Lithophone shots/finale.png --phase finale --at 5

    # One time of day, on the title
    tools/remote.sh shot Lithophone shots/dawn.png --dawn 0.66 --at 2

    # Where the frame's time goes
    tools/remote.sh shot Lithophone shots/t.png --autoplay --at 40 --draw-seconds 5 --timing

    # Every kind of sound in one recording, which stays on the box
    tools/remote.sh shot Lithophone shots/s.png --autoplay --detours --at 150 --wav shots/s.wav
    scp 'studio:Code/GameIdea/shots/s.wav*' shots/

- `--log` prints a line at each phase change: simulated time, round, dawn, swings and
  hits, and the stones struck since the last line. Use it to find the `--at` you want.
- `--at` counts simulated seconds from the start of the run. With `--phase` it counts from
  that phase.
- `--phase` plays the rules up to the phase unseen: Pip is still at his start. Names
  match in any case. Without `--autoplay` nobody answers, so an answering phase replays.
- `--dawn` holds the light only; the rules carry on.
- `--draw-seconds` is how long the run draws before the picture. Raise it for particles,
  temporal antialiasing, ripples or `--timing`, which need history.
- `--detours` adds a wrong note, a ground strike, jumps, a wade, a kicked rock and the
  chimes. The game takes longer.
- `--wav` needs `--out`. It also writes `<name>.score.wav`, the score alone, and
  `<name>.txt`, one sound to a line: seconds, kind, detail, amount, distance. `<name>`
  includes the `.wav`.
- To isolate a problem: `--no-effects`, `--no-hud`, `--quality low`, `--plants 0`,
  `--render-scale 1`, `--visit pool|chimes` (with `--autoplay`), `--physics-report`.

## In a browser

Both commands build first and use headless Chrome on the build box, with no sound.

    # The log with real seconds, and exit code 1 if WebGPU complained or was missing
    tools/remote.sh web-run --timeout 200 -- --autoplay --log --quit-after 75

    # index.html as published: pictures, frame rate, memory, when the cover went
    tools/remote.sh web-page web 10,25 1600x900 -- --autoplay --log --mute

    # The same from a host that sends no isolation headers, as GitHub Pages
    tools/remote.sh web-page web 10 1600x900 --no-isolation -- --autoplay --mute

    # A phone: tap to start at 8 s, then push the stick with finger 1 and lift it
    tools/remote.sh web-page phone 9,14 844x390 --phone 8:down:1:400,200 8.1:up:1 \
        12:down:1:120,280 12.1:move:1:120,220 13.9:up:1 -- --log --mute

- `--phone` emulates touch at 3 pixels to a point. A step is `seconds:action`, in seconds
  since the load; the actions are listed at the top of `tools/web-page.mjs`.
- The app is built with eacp's `THREADS`, so MakeASound plays through an AudioWorklet,
  off the page's thread. A browser allows threads only in a cross-origin isolated page:
  over https or on localhost, with `Cross-Origin-Opener-Policy: same-origin` and
  `Cross-Origin-Embedder-Policy: require-corp`. Where the host does not send them,
  `index.html` registers the service worker `isolation.js`, which adds them, and
  reloads once.
- A host needs `index.html`, `isolation.js`, `Lithophone.js` and `Lithophone.wasm`, all in
  one directory, at any path. eacp's own page, `Lithophone.html` with `eacp-app.js`, is
  not needed, and has no service worker of its own.
- The page's thread builds the level and waits for it, so its cost is the loading time.
  `Kit::parallelRanges` shares the work with eacp's thread pool, one worker per core,
  as it does natively. `Level.cpp`'s `Budget` for `Quality::Web` is where to cut it. `web-page ... --profile`
  lists the slowest functions; for their names, link with `--profiling-funcs`.
- `web-page ... --no-webgpu` shows what a browser without WebGPU gets.

## Rules that have bitten people

- **Never open a window or an audio device on the build box.** It is someone's desktop.
  Without `--out` the app opens a full-screen window and plays sound, so do not use
  `tools/remote.sh exec Lithophone`. The one exception is a single short, muted, windowed
  check, only when the orchestrator asks for it:
  `exec Lithophone --windowed 1280x720 --mute --autoplay --quit-after 10`.
- **A capture simulates without drawing until the last `--draw-seconds`.** Anything that
  builds up only while drawing (particles, ripples, temporal history, the sky's
  transition) has just that long. State that must be right after a skip belongs in a
  step, not in `render`.
- **The place has fixed seeds.** World, stones and plants are always the same; `--seed`
  changes the melody and the music. Do not pass it on to a content module.
- Muted and captured runs still render the sound in each step, because the glyphs' light
  follows its levels. Do not skip it to save time.
- `EffectsDirector` must outlive the renderer's options, `Sound`'s engine must stop before
  its score goes, and `GameWindow`'s members are ordered for the same reason. Keep the
  order of such members.
- Handles come from node and material names (`docs/design.md`). A name that is not found
  is ignored silently: if something does not move or glow, check the name first.
