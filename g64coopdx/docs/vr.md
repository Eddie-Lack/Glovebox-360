# VR

This page is for developers. It says how the VR mode draws the game for a headset, where its code is, and what is
tested. The VR mode is built in steps:

1. Stereo drawing without a headset. Done.
2. The OpenXR layer, on Windows and Linux, tested with Monado's simulated headset. Done: see "The headset: `--vr`".
3. The Touch controllers, a snap turn, smoothing and the world's scale.

## What VR does

- The player sees the level in first person, from the glove's eyes. VR uses the First Person (Steady) view
  ([firstperson.h](../src/client/firstperson.h)), also without a First Person pack, for this machine's view only.
- The view never rolls or tips with the glove. A cartwheel doesn't turn it.
- The head turns the view. It never reaches the game: only the stick and the buttons do. Two machines with the
  same inputs still give the same state hash.
- The stick walks the way the head looks. Its heading is the first-person heading plus the head's yaw. The stick's
  turns and the C buttons still turn the heading, as in the First Person packs.
- Online play stays possible: the view is local, and the inputs are normal inputs.

## Two times: build and draw

The game builds its display lists once a game frame (20 a second in a level). A headset needs the head's latest pose
in every drawn frame, for each eye. So the work is split.

### Build time

`netplay_frame` ([netplay.c](../src/client/netplay.c)) builds the view on a copy of the game's state. The state is
loaded again after the view. With VR on:

- The game's camera stands at the glove's eyes, at the Steady view's height.
- It looks along the heading plus the head's yaw, at the head's pitch. The roll is left out. Its pitch stops at 1.4
  radians.
- Its field of view is wide enough for both eyes and a margin of 0.18 radians (`g64_vr_cover_fov`).
  `G64SetVRView` ([g64camera.c](../weemitt/src/game/g64camera.c)) sets it on the copy, and grows the fade's overlay as
  the game does for a wide view. It returns the game's own field of view.
- `netplay_vr_built` gives the head orientation the view was built with: the yaw and the pitch. It is the identity
  where the game's camera stays (`G64ViewCamera` returns 0: the level's start, scenes, the look-around mode). The eyes
  then turn with the whole head, from the game's camera.

The game seems to cull objects by their distance only: `IsActorVisible` in object.c checks no angle. Only a few of
the game's files were searched for other culls. Its 3D sprites (garibs, sparkles) are placed on its
screen, and those off its screen aren't drawn. The wide field of view keeps them in.

### Draw time

The renderer ([gfx_dl.c](../weemitt/src/gfx/gfx_dl.c)) draws the lists once for each eye
(`gfx_draw_frame_eyes` in [gfx.c](../weemitt/src/gfx/gfx.c)). For each eye it gets a `GfxEye`: matrices made by
`g64_vr_eye_draw_make` ([vrview.c](../src/client/vrview.c)).

The game's `SetupViewing` loads its perspective with `G_MTX_PROJECTION | G_MTX_LOAD`, then multiplies the camera's view
into it with `G_MTX_PROJECTION | G_MTX_MUL`. At that multiply, `eye_projection` replaces the projection:

    projection = game's view * eye's view * eye's projection     (row vectors, as gfx_dl.c multiplies)

- The game's view is the matrix of the multiply, after the interpolation between game frames.
- The eye's view takes the eye from the game's camera: the inverse of (head's position, head's latest orientation,
  eye's place in the head), times the build orientation. Positions are in meters, times `G64_VR_UNITS_PER_METER`
  (10, a placeholder for step 3).
- The eye's projection comes from the eye's four field-of-view angles, as OpenXR gives them. Its depth terms are the
  game's: the depth, the fog and the sprites' depth stay as the game made them.
- The drawn frame blends the last two game frames. The build orientation is blended the same way (a slerp by the same
  fraction), only while the renderer blends (`gfx_interp_blending`).

Other projections and the screen's parts:

| What | In an eye |
| --- | --- |
| The scene (a multiply with the camera's view) | the eye's view and projection, as above |
| A view from the camera's own place (`ClearViewing`: the fade and the star) | the eye's projection, held to the head; the fade covers the eye |
| Any other projection, and rectangles of the screen (the counts, the text, the chat, the menus drawn with `G64ChatView` and `G64MenuView`) | a flat panel held to the head, 2 meters ahead, about 64 by 49 degrees, in each eye (`panel`) |
| A rectangle that fills the whole screen (a fill, a fade) | the whole eye |
| A 3D sprite (a texture rectangle with the primitive depth, in the scene) | moved into the eye: back from the game's screen to the world through the game's projection, then into the eye; its size as at the game's own field of view (`sprite_to_eye`) |
| A backdrop (the Sprite2D microcode: the sky's pictures) | far away, where the game's own field of view would show it (`sky`); it covers only that part of the eye |

The window's own interface (the Esc menu, the pause menu, the Cheats window) draws over the window only.

The recording pass for the interpolation keeps the game's own matrices: no eye is set then.

## The window: `--vr-test`

`--vr-test` turns VR on without a headset. It is a picture option: the start screen still opens. In any game through
the netplay client (LEVEL SELECT, CHEATS, LOAD PACK, PLAY on a pack, a hosted game):

- A test head turns left and right (0.5 radians, every 200 game frames) and up and down (0.2 radians, every 300).
- Two test eyes, 64 mm apart, see 50 degrees each way.
- Each eye draws into a framebuffer of 600 x 600 (`gfx_eye_targets`). The window shows both side by side
  (`gfx_draw_mirror`).
- `G64_VR_TEST_HOLD=1` holds the head still for the draw. The views are still built where the test head looks.
- `G64_VR_TEST_HEAD=YAW,PITCH` holds the head at that place, in radians.
- `G64_VR_TEST_SPEED=N` makes the test head turn N times as fast.

The glue is in [platform.c](../weemitt/src/port/platform.c) (`vr_test_before_frame`, `vr_test_after_frame`,
`vr_test_draw`). Without `--vr-test` or `--vr`, none of it runs, and the renderer draws as before.

## The headset: `--vr`

`--vr` sends the VR view to a headset through OpenXR. OpenXR is the Khronos standard that VR runtimes offer: Meta's
Quest Link runtime, SteamVR and Monado. Like `--vr-test`, it works in every game of the netplay client: LEVEL SELECT,
CHEATS, LOAD PACK, PLAY on a pack, a hosted or joined game. The start screen and solo stay flat in the window. The
headset shows the runtime's own place there.

### The loader

The program doesn't link OpenXR. At a game's start it loads the OpenXR loader: `openxr_loader.dll` on Windows,
`libopenxr_loader.so.1` (or `libopenxr_loader.so`) on Linux. It takes `xrGetInstanceProcAddr` from the loader, and
every other function through it. The loader finds the active runtime by itself.

- The Windows release ships `openxr_loader.dll` next to `g64coopdx.exe`, with its licenses (`LICENSE-openxr-loader.txt`,
  Apache 2.0, and `LICENSE-jsoncpp.txt`). CI builds it from the official OpenXR SDK at `release-1.1.65`, checked
  against its commit, with MinGW (tools/build_openxr_loader.sh). It needs only Windows's own DLLs. The runtimes install
  their runtime, not a loader that a program can count on.
- On Linux the loader comes from the system: the package `libopenxr-loader1` on Debian and Ubuntu.
- `third_party/openxr` holds the Khronos headers only.

### The session

`g64_xr_start` ([vrxr.c](../src/client/vrxr.c)) runs at the first window frame of a game:

1. The instance, with `XR_KHR_opengl_enable` and the API version 1.0.
2. The system: a head-mounted display. Without one (the headset is off, or Link isn't on), `xrGetSystem` fails with
   `XR_ERROR_FORM_FACTOR_UNAVAILABLE`.
3. The view configuration PRIMARY_STEREO, and the runtime's OpenGL versions (`xrGetOpenGLGraphicsRequirementsKHR`).
4. The session, with SDL's OpenGL context: on Windows its HDC and HGLRC (`wglGetCurrentDC`, `wglGetCurrentContext`);
   on Linux the Xlib binding, with GLX's display, context, drawable, frame buffer configuration and visual. A window
   that isn't X11 (SDL on Wayland) can't make a session.
5. The reference space LOCAL, or STAGE when LOCAL isn't offered. A VIEW space gives the head.
6. One swapchain for each eye, both at the larger of the two recommended sizes. Their format is `GL_SRGB8_ALPHA8`, or
   `GL_RGBA8` when sRGB isn't offered. The renderer's pictures hold the game's colors as a screen shows them. An sRGB
   image takes them as they are: the copy converts nothing while `GL_FRAMEBUFFER_SRGB` is off. In an RGBA8 image the
   runtime reads them as linear, and the picture looks brighter.

The session then waits for the runtime's READY. The events (`xrPollEvent`, at the start of each window frame):

| Event | What happens |
| --- | --- |
| READY | `xrBeginSession`: the session runs |
| STOPPING | `xrEndSession`. The view stays the VR view, drawn into the window only, until READY comes again |
| EXITING, LOSS_PENDING, instance loss | the layer goes down; the game goes on, drawn flat |
| A reference space change (the player recentered) | the next head sets the center |
| SYNCHRONIZED, VISIBLE, FOCUSED, IDLE | logged only |

At the game's end (back to the start screen, or the program's end) `g64_xr_stop` asks the runtime to end the session
(`xrRequestExitSession`). It keeps the frames going until STOPPING, for at most 3 seconds, then frees all it made. The
next game starts a new session.

Any step that fails writes one line with the step and the XrResult's name. The layer goes down, and the game is drawn
flat. A failed start isn't tried again in the same game.

### A window frame

With a running session:

1. `g64_xr_frame_begin`, at the top of the window frame, before the input is read: the events, then `xrWaitFrame` and
   `xrBeginFrame`.
2. `g64_xr_locate`: the head and the eyes at the frame's predicted display time. The head is the VIEW space in the
   reference space. The eyes are the views in the VIEW space: each eye's place in the head and its four field-of-view
   angles, as step 1's `g64_vr_eye` has them. A head or eye without a valid orientation keeps its last pose.
3. The game's frames. Each is built where the head looks (`netplay_set_vr`).
4. The draw: the head is located again for the same time, and both eyes are drawn (`gfx_draw_frame_eyes`) into two
   framebuffers of the program (`gfx_eye_targets`). The window shows them side by side (`gfx_draw_mirror`).
5. `g64_xr_frame_end`: each picture is copied into its swapchain's next image (acquire, wait, a blit, release), and
   `xrEndFrame` sends a projection layer. The layer's poses and fields of view are the views located in the reference
   space for that time. When the runtime says not to draw (`shouldRender` 0), the frame ends without a layer.

The center: the first located head sets it. Its yaw and place are taken from every head after it. Its pitch and roll
are not. The game's camera then looks ahead where the player looked at the start. The runtime's recentering sets it
again.

Without a running session (before READY, after STOPPING), the frame isn't waited for. The eyes are drawn into the
window with the last head, and the window's pacing applies.

### Pacing

While the session runs, `xrWaitFrame` paces the window frames at the headset's rate. The window's swap interval is 0
then, and the software limiter is off. Without a running session, the window's VSync and limiter come back.

The game's logic still runs whole game frames, on the window's clock, as in the Original physics mode. The drawn
frame blends the last two game frames by the time since the latest one (weemitt's docs/interpolation.md).

The blend's time is the time when `xrWaitFrame` returns, not the predicted display time. `xrWaitFrame` returns once a
display period, so the blend moves by equal steps; the display time would only add a constant to it. Against the
game's own clock, a constant is only latency. The display time is also on the runtime's clock: it would need
`XR_KHR_win32_convert_performance_counter_time` or `XR_KHR_convert_timespec_time`. A blend past the latest game frame
would need a prediction, which the renderer doesn't make. The head itself is located at the predicted display time.
The runtime corrects the picture for the head's last move (reprojection) from that time.

### The log

`--log FILE` writes the program's lines to a file. The Windows program has no console: its lines are only in the file.
A good start looks like this (from Monado's simulated headset):

    g64coopdx: vr: XR_KHR_opengl_enable: offered (24 extensions offered)
    g64coopdx: vr: runtime: Monado(XRT) by Collabora et al 'GIT-NOTFOUND' 21.0.0
    g64coopdx: vr: system: Monado: Simulated HMD (vendor 42), swapchains up to 16384x16384, 16 layers, orientation tracking on, position tracking on
    g64coopdx: vr: OpenGL: the runtime takes 3.0 to 4.6; the window's context is 4.5 (Core Profile) Mesa 25.2.8-0ubuntu0.24.04.5
    g64coopdx: vr: reference space: LOCAL
    g64coopdx: vr: eye 0: recommended 128x128, largest 1024x1024, 1 samples
    g64coopdx: vr: eye 1: recommended 128x128, largest 1024x1024, 1 samples
    g64coopdx: vr: swapchain formats: GL_RGBA16, GL_RGBA16F, GL_SRGB8_ALPHA8, GL_RGBA8, GL_DEPTH_COMPONENT32F, ...
    g64coopdx: vr: swapchains: 2 of 128x128, GL_SRGB8_ALPHA8, 3 and 3 images
    g64coopdx: vr: session made; it waits for the runtime's READY
    g64coopdx: vr: session state: IDLE
    g64coopdx: vr: session state: READY
    g64coopdx: vr: session running
    g64coopdx: vr: the headset shows a frame every 16.00 ms
    g64coopdx: vr: centered: yaw 0.00, place 0.00 0.00 0.00 m
    g64coopdx: vr: session state: SYNCHRONIZED
    g64coopdx: vr: session state: VISIBLE
    g64coopdx: vr: session state: FOCUSED
    g64coopdx: vr: the first copy into the swapchains is done
    g64coopdx: vr: 1 frame submitted
    g64coopdx: vr: 10 frames submitted
    g64coopdx: vr: 100 frames submitted

The count goes on at every 1000 frames. At the end: `session ended; N frames submitted`. A failure is one line, such
as `g64coopdx: vr: OpenXR: xrGetSystem (a head-mounted display) failed: XR_ERROR_FORM_FACTOR_UNAVAILABLE (-35); the game
is drawn flat`. An OpenGL error in the first copy into the swapchains is logged too.

What to look for with a Quest 3:

- `runtime:` names the active runtime and its version: Meta's, SteamVR's or Monado's.
- `system:` names the headset. `eye 0` and `eye 1` give the size the runtime recommends for each eye. The program draws
  at that size.
- `the headset shows a frame every ... ms`: 13.89 at 72 Hz, 11.11 at 90 Hz, 8.33 at 120 Hz.
- `frames submitted` should go on growing.

### On a Quest 3

With Meta's Quest Link (a cable) or Air Link (Wi-Fi):

1. Install the Meta Quest Link app on the PC. In its settings, make Meta Quest Link the active OpenXR runtime.
2. Start Link or Air Link from the headset. The headset shows the Link home.
3. Start the program with `--vr --log vr.log` (a shortcut, or a command prompt in its folder:
   `g64coopdx.exe --vr --log vr.log`).
4. Start a game from the start screen: SINGLEPLAYER's LEVEL SELECT, for example. The headset shows the level.

With SteamVR: connect the Quest to SteamVR (Steam Link, or Link with SteamVR started from it). In SteamVR's settings,
make SteamVR the active OpenXR runtime. Then steps 3 and 4.

On Linux: Monado or SteamVR as the active runtime (`/etc/xdg/openxr/1/active_runtime.json`, or `XR_RUNTIME_JSON`), the
system's `libopenxr-loader1`, and an X11 session (or SDL on X11: `SDL_VIDEODRIVER=x11`).

`XR_RUNTIME_JSON=FILE` picks a runtime's manifest for one run, on Windows and Linux.

## Where the code is

| What | Where |
| --- | --- |
| The math: quaternions, the eye's projection, the eye's view, the panel, the sky, the cover field of view, the center, the test head | src/client/vrview.h, vrview.c |
| The VR heading and pitch of the first-person view | src/client/firstperson.h (`vr`, `headYaw`, `headPitch`), firstperson.c |
| The view built for VR | src/client/netplay.c (`netplay_set_vr`, `netplay_vr_built`, the view in `netplay_frame`) |
| The wide field of view on the view's copy | `G64SetVRView` in weemitt/src/game/g64camera.c |
| The projection override, the panel, the sprites, the backdrops | weemitt/src/gfx/gfx_dl.c (`eye_projection`, `sprite_to_eye`, `screen_vertex`) |
| The eyes' drawing and the mirror | weemitt/src/gfx/gfx.c (`gfx_draw_frame_eyes`, `gfx_draw_mirror`, `gfx_eye_targets`); `GfxEye` in gfx.h |
| `--vr-test` | weemitt/src/port/platform.c |
| The OpenXR layer: the loader, the session, the events, the head and the eyes, the swapchains, the frames | src/client/vrxr.h, vrxr.c |
| `--vr`: the layer's start and end with a game, the frame's begin, the pacing | weemitt/src/port/platform.c (`vr_xr_frame_start`, `vr_xr_end`, `vr_test_draw`) |
| The Khronos OpenXR headers | third_party/openxr |
| The Windows loader's build | tools/build_openxr_loader.sh; the Windows jobs of .github/workflows/client.yml (and Glovebox-360's forge.yml) |

## What is tested

- `make test` runs tests/net/vrview_test.c: the eye's projection from its angles, symmetric and not; the yaw's sign
  and the axes; the eye's view, with the head turned or moved after the build; the cover field of view; the panel and
  the sky; the inverse and the slerp; the first-person view's VR heading and pitch, and the stick that walks that way.
  `make test-windows` runs it under Wine too and compares the output.
- `make vrtest` runs tests/rom/vr_window.py: a game alone in Atlantis 1, without VR, with `--vr-test`, and with the
  head held for the draw. The hashes at frame 300 are equal. The window shows two eyes. They differ by a small shift:
  the right eye sees the near ground further left. As the head turns left, the picture moves right by about the
  head's turn. With the head held for the draw, the picture stays while the built view turns.
- `make vrxr` runs tests/rom/vr_xr.py: a game alone in Atlantis 1, without VR, then with `--vr`:
  - With no runtime (`XR_RUNTIME_JSON` names a missing file): one line names the failed step, the game is drawn flat,
    and its hash is the same.
  - Under Monado, with `monado-service`, its simulated headset (`SIMULATED_ENABLE=1`) and its null compositor
    (`XRT_COMPOSITOR_NULL=1`), in its own `XDG_RUNTIME_DIR`. The service quits when its standard input closes, so it
    gets a pipe. The log names the runtime, the system, the extension, the formats, the swapchains (sRGB) and LOCAL.
    The session runs, 100 frames and more are submitted, and no step fails. The mirror shows the level in both eyes,
    and they differ. The hash at frame 300 is the same.
  - Under Monado, with the service stopped after 100 frames: the log says the game is drawn flat, and it goes on to
    the same hash. The window then shows one flat picture.
  - Under Monado, two games from the start screen (LEVEL SELECT, each left): each starts a session, submits frames and
    ends it. Both give the same hash. `--vr` keeps the start screen, as `--vr-test` does.

  Without `monado-service` or a loader it runs only the first two. Monado is in Debian and Ubuntu:
  `apt-get install monado-service libopenxr-loader1`.
- `make test` also checks the center (`g64_vr_center_make`, `g64_vr_center_apply`): a head turned and moved in the
  runtime's space looks ahead at its own pitch at the center; a turn and a step forward or to the right after it.
- A run with the loader hidden (a private mount with `/dev/null` over `libopenxr_loader.so.1`) logged
  `the loader libopenxr_loader.so.1 wasn't found (...); the game is drawn flat` and gave the same hash. This run isn't
  in `make vrxr`.
- A run under Monado's real compositor in an X window on Xvfb (`XRT_COMPOSITOR_FORCE_XCB=1` in place of
  `XRT_COMPOSITOR_NULL=1`): Monado's window showed both eyes of the level, upright, with the same colors as the
  program's mirror. The sRGB swapchains took the game's colors without a change. This run isn't in `make vrxr`.
- `make regress` shows 0 differences. A game without `--vr-test` or `--vr` draws the same pictures as before.
- The Windows program builds with the layer (`make -C weemitt studio-windows64`), and the loader builds with MinGW.
  Neither runs here: Wine doesn't run in the test machine.

What isn't tested:

- A real headset: Meta's Quest Link runtime, SteamVR, Air Link. The Windows binding (WGL) has never made a session.
- The pictures the runtime gets, in `make vrxr`: Monado's null compositor shows nothing. The log checks only that the
  first copy into the swapchains gave no OpenGL error. The simulated head stands still, and its eyes are 128 x 128. The head's turns and the eyes' sizes of a real headset are only tested by `--vr-test`.
- The colors in a headset: the sRGB swapchain and the copy without conversion are as the specification says, but no
  one has seen them.
- A STOPPING and a READY again in one game (the headset taken off and put on), and the runtime's recentering.
- The pacing at 72, 90 or 120 Hz with a real compositor, and the time a large eye takes to draw.

## Left for later

- A menu setting for VR. Today only `--vr` turns it on.
- The start screen and solo in the headset, on a flat panel. Today the session lives only while a game of the
  netplay client runs.
- A key or a button that recenters. Today the runtime's own recentering does.
- Step 3: the Touch controllers' mapping, a snap turn, smoothing, and the world's scale (`G64_VR_UNITS_PER_METER`).
  The stick pulled back still turns the heading round at once, as in the First Person packs.
- The backdrops cover only the part of the eye that the game's own view would show. A sky all round needs its own
  drawing.
- The fade and the star are held to the head. The star's depth follows the wide field of view (overlay.c).
- The renderer's culling (`G_CULLDL`) in the recording pass uses the built view. A list outside it, but seen by an
  eye, is drawn without the blend between game frames.
