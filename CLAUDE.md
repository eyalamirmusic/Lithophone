# Lithophone

A 3D game in C++20 that shows off three libraries: EACP (app and GPU framework),
MakeASound (audio) and EACPModels (PBR renderer on EACP). It is one short, highly
polished game loop. All content (models, textures, sound) is generated in code. CMake
fetches the libraries from GitHub, pinned to commits in `CMake/Find*.cmake`.

Docs index:
- `docs/design.md`: read before working on any module.
- `docs/app.md`: read before working on the app (`Apps/Lithophone`).
- `README.md`: controls, every command-line flag, how each library is used.

## Building: always through tools/remote.sh

Run it on the MacBook. It syncs the sources to the Mac Studio (`studio:~/Code/GameIdea`)
and builds there. Calls queue behind a lock, so agents can run it at the same time.

    tools/remote.sh build [target...]                 # all targets if none are named
    tools/remote.sh test litho_World_tests [args...]  # build, run, print the results
    tools/remote.sh shot litho_World_preview shots/world.png [preview args...]
    tools/remote.sh shot Lithophone shots/app.png --autoplay --at 60 --log   # the game
    tools/remote.sh exec <target> [args...]           # build, run, last 40 lines
    tools/remote.sh web-build                         # the game for browsers, build-web/bin
    tools/remote.sh web-run -- --autoplay --log --quit-after 30     # its log, headless
    tools/remote.sh web-page web 10,25 1600x900 -- --autoplay --mute   # shots/web-10.png...
    tools/remote.sh sync

- Name your own targets; a plain `build` fails when anyone's module is broken.
- Only errors and the project's own warnings are printed. The full log is
  `build/last-build.log` on studio.
- `exec` runs without `EACP_HEADLESS`, so an app opens a window on the user's screen.
  Prefer `shot`.
- Release build, no LTO (`-DLITHOPHONE_LTO=ON` for a shipping build).

## Hard rules

- Never configure, compile or run anything on the MacBook.
- Never open a window or an audio device on studio: use `shot`, not `exec`, for the app
  and previews. The one exception is a short muted windowed check that the orchestrator
  asks for (`docs/app.md`).
- Edit only your own module: `Lib/litho_<Module>/` and `Tests/<Module>/`. Everything
  else (CMake, tools, this file) changes only by orchestrator request.
- Shared headers in `Lib/litho_Core` change only by orchestrator request.
- Never commit. Leave changes in the working tree or staged.
- Edit files with the Edit and Write tools, not through the shell.
- On studio, leave alone everything you did not start.

## Layout

    Apps/Lithophone          the game: input, fixed-step loop, wiring of the modules
    CMake/                   CPM, Find modules, LithoTargets.cmake
    Lib/litho_Core           layout, terrain, dawn keyframes, random numbers, noise
    Lib/litho_Kit            procedural mesh and texture toolkit
    Lib/litho_Audio          MakeASound: synthesized sounds, mixer, device, offline
    Lib/litho_Music          generative score and ambience
    Lib/litho_Physics        Jolt: world, bodies, character controller
    Lib/litho_Camera         game camera
    Lib/litho_Game           game rules
    Lib/litho_Touch          fingers to controls: stick, look, buttons, their layout
    Lib/litho_Anim           rig spec and procedural animation
    Lib/litho_World          terrain, cliffs, pool bed, boulders
    Lib/litho_Stones         singing stones, Heart, paving, loose rocks
    Lib/litho_Flora          grass, plants, the chime tree
    Lib/litho_Character      the character's model
    Lib/litho_Render         scene assembly and the driven EACPModels renderer
    Lib/litho_Look           dawn-driven atmosphere and grading
    Lib/litho_FX             custom scene effects
    Lib/litho_Particles      compute-simulated particles
    Lib/litho_HUD            on-screen text and interface
    Lib/litho_Preview        the preview harness
    Tests/<Module>/          NanoTest suites: litho_<Module>_tests
    tools/                   remote.sh; studio-build.sh is its half on studio
    shots/                   pictures, not in git

- Sources are globbed: adding a file never needs a CMake edit.
- Include as `<litho_Core/Thing.h>`. Everything is in namespace `Litho`.
- What each module links is in `Lib/CMakeLists.txt`.
- Tests must pass with no GPU and no audio device.

## Previews

A module with `Preview/Main.cpp` gets the target `litho_<Module>_preview`. Fill in a
`Litho::Preview::Scene` (model, camera, sun, options, `onFrame`) and return
`Litho::Preview::run(argc, argv, std::move(scene))`. See `Lib/litho_Preview/Preview.h`
for the API and `Lib/litho_Preview/Preview/Main.cpp` for an example.

Flags: `--size WxH` (1600x900), `--frames N` (64), `--time seconds`, `--cam x,y,z`,
`--target x,y,z`, `--fov degrees`, `--sun elevation,azimuth` (azimuth 0 is +Z, 90 is
+X). `shot` adds `--out`; without it a window with an orbit camera opens.

## Style

- `.clang-format` rules: Allman braces, 85 columns, 4 spaces.
- `auto` for local variables. Name things well; comments are rare.
- No `#if` platform blocks in shared files: `<File>-Web.cpp` is built for browsers alone,
  `<File>-Native.cpp` everywhere else.
