# VR

This page is for developers. It says how the VR mode draws the game for a headset, where its code is, and what is
tested. The VR mode is built in steps:

1. Stereo drawing without a headset. Done.
2. The OpenXR layer, on Windows and Linux, tested with Monado's simulated headset. Done: see "The headset: `--vr`".
3. The Touch controllers, a snap turn, smoothing, the world's scale, the sky all round and the menu's switch. Done: see
   "The controllers", "Comfort" and "The sky".

## What VR does

- The player sees the level in first person, from the glove's eyes. VR uses the First Person (Steady) view
  ([firstperson.h](../src/client/firstperson.h)), also without the FIRST PERSON option, for this machine's view only.
- The view never rolls or tips with the glove. A cartwheel doesn't turn it.
- The head turns the view. It never reaches the game: only the stick and the buttons do. Two machines with the
  same inputs still give the same state hash.
- The stick walks the way it points, from where the head looks: up walks ahead, right walks right, down walks back.
  Its heading is the first-person heading plus the head's yaw. In VR the stick never turns the heading, and down
  doesn't turn the glove round. The right stick turns the heading (a snap or a smooth turn), and so does the mouse.
- C-left and C-right reach the game in VR. They don't turn the heading.
- Basketball's and Basketball Sim's switch to a bot (C-up and C-down) is not tested in VR. If it fails there, that
  is not an issue (the owner's decision).
- Online play stays possible: the view is local, and the inputs are normal inputs.

## The controllers

The controllers go through OpenXR's action system ([vrxr.c](../src/client/vrxr.c)). One action set, "gameplay", has
11 actions: two sticks (vector), A, B, C-left, C-right and Start (boolean), and Z, L, R and the d-pad's grip (float).
The bindings are suggested for three profiles before the set is attached to the session:

| Action | Touch (`oculus/touch_controller`) | Index (`valve/index_controller`) | Simple (`khr/simple_controller`) |
| --- | --- | --- | --- |
| The stick | left thumbstick | left thumbstick | |
| Turn, C-up, C-down | right thumbstick | right thumbstick | |
| A | right A | right A | right select |
| B | right B | right B | left select |
| C-left | left X | left A | |
| C-right | left Y | left B | |
| Start | left menu | left thumbstick click | menu on either hand |
| Z | right trigger | right trigger | |
| L | left trigger | left trigger | |
| R | right grip | right grip | |
| The d-pad's switch | left grip | left grip | |

A profile the runtime refuses, a set it won't attach or a failed sync writes one line and the controllers rest. The
game then plays with the window's pad and keyboard. The runtime's choice of profile for each hand is logged when it
changes: `vr: controllers: /user/hand/left: /interaction_profiles/oculus/touch_controller`.

`xrSyncActions` runs in each headset frame, after `xrBeginFrame`. Without focus (`XR_SESSION_NOT_FOCUSED`), or for an
action that is not active, the controls rest.

### The mapping

[vrinput.c](../src/client/vrinput.c) turns the controls into an N64 controller's buttons and stick. It is plain C:
the tests drive it without OpenXR.

| Touch | N64 |
| --- | --- |
| Left stick | The stick. It walks the way it points, from where the head looks |
| Left grip held | The left stick is the d-pad: its four directions, past half way |
| Right stick left or right | A turn of the view: a snap of 30 degrees, or a smooth turn of 120 degrees a second at a full stick |
| Right stick up or down | C-up, C-down |
| A, B | A, B |
| X, Y | C-left, C-right |
| Right trigger | Z |
| Left trigger | L |
| Right grip | R |
| Menu, a short press | Start, when the button comes up |
| Menu, held 1 second | Recenter, and no Start |

- The triggers and the grips press past 0.55 and let go below 0.35.
- The sticks have a dead zone of 0.15. The left stick's corner stays in the circle: up and right is 57 and 57.
- The right stick takes its larger axis only. C-up and C-down press past 0.6 and let go below 0.35. A snap turns once
  past 0.6, and again only after the stick came back below 0.35. A snap never presses C-up or C-down, and a held
  C-up never turns.
- Without input (no focus, no controller), all rest. A menu button held as the input went away sends no Start.

The mapping runs once a game frame, in the window's game-frame loop (`vr_controls_game_frame` in
[platform.c](../weemitt/src/port/platform.c)). The window frames between two game frames are folded
(`g64_vr_controls_fold`): a button pressed in any of them stays pressed, a trigger keeps its largest value, the
sticks are the latest. A headset shows 72 to 120 frames a second; the game runs 20 or 30. A short press still reaches
the game.

The N64 buttons are added to the window's pad and keyboard. The VR stick is taken when it is off its rest; the
window's stick otherwise. Both can play at once.

The turn goes to the first-person heading (`netplay_vr_turn`, `g64_fp_turn`). It changes only this machine's view and
the stick's direction. The game frame after a snap is recorded as a cut: the drawn frames don't blend from the frame
before, and the view jumps at once.

### C-left and C-right in VR

The FIRST PERSON option takes C-left and C-right from the game and turn the heading with them. In VR they reach the
game: X and Y are the N64's C-left and C-right. The heading isn't turned by them.

The game moves its own camera to the side while C-left or C-right is held (camera.c, `UpdateCamera`), 16 units a game
frame. The glove walks by the angle from the game's camera. The first-person code turns the stick by the game's
camera's yaw at the last view. While the game's camera moves, that yaw can be a game frame old: the walk's direction
can be off by the camera's turn in one game frame, a few degrees, while C-left or C-right is held. This wasn't
measured.

### Start in the headset

A short press of the menu button is Start. The game never gets Start online: it opens the online pause menu. That
menu is drawn by the game on the screen's panel (`G64MenuView`). The headset shows it in each eye, 2 meters ahead.

## Comfort

- The turn: a snap of 30 degrees by default. `VR TURN` `SMOOTH` turns 120 degrees a second at a full stick instead.
- The view never rolls or tips with the glove: VR always uses the Steady view.
- The eye's height: the eye stands 10 units over the glove's place (or the top of its ball while it rolls it). In VR
  it follows through a low-pass by time (`G64_FP_VR_EYE_TAU`, 0.12 seconds): `1 - exp(-dt / 0.12)` of the way each
  game frame, where dt is the game frame's length (`port_game_retraces() / 60`). It is the same at 20 and at 30 game
  frames a second. A change of more than 80 units in one game frame is taken at once: a teleport, a respawn, a
  level's start. Without VR the FIRST PERSON option keeps its step of 0.3 a game frame.
- Recenter: hold the menu button 1 second. The view's forward becomes where the head looks, and the head's place
  becomes the center. The log says `vr: recentered (the menu button held)`. The runtime's own recentering works too.
  Normal play can't trigger it: the game never needs Start held, and Start is only sent when a short press comes up.

### The world's scale

The game's units in one meter (`g64_vr_set_units_per_meter`) set how far a meter of head movement goes, and the eyes'
distance in the game. A glove stands with its middle 13 units over a floor (weemitt's docs/host-world.md: the glove
rests at 13 on a flat floor). The first-person eye is 10 units higher: 23 units over the floor. The ball's radius is
9 units.

| `VR SCALE` | Units a meter | The eye feels |
| --- | --- | --- |
| `SMALL` | 38.3 | 0.6 m over the floor |
| `HUMAN` (the default) | 14 | 1.64 m over the floor, a person's eye |
| `TALL` | 10 | 2.3 m over the floor (step 2's value) |

At `HUMAN` the ball is 1.3 m across, and a walk (5 units a game frame) is 7 m a second.

The player's real height isn't used: the center takes the head's place away at the start, and the eye starts at the
game's eye height. The scale shows through the eyes' distance (stereo) and through leaning and stepping.

## The sky

The game draws its sky with backdrops: pictures of the Sprite2D microcode, on its screen. A wrapping backdrop scrolls
as the game's camera turns (`UpdateBackSprites` in overlay.c): wrap times its width for each turn. That is `wrap * width /
(2 pi)` pixels of the game's 320-pixel screen for each radian. In the retail levels it is one picture of 640 pixels a
turn: 101.9 pixels a radian. The game's screen shows half a turn of sky at once.

In VR a backdrop lies on a cylinder round the head (`sky_cylinder` in [gfx_dl.c](../weemitt/src/gfx/gfx_dl.c)):

- `G64VRSky` ([g64camera.c](../weemitt/src/game/g64camera.c)) reads the first wrapping backdrop's rate and width from
  the game's state. `netplay_vr_sky` passes them to the renderer through `GfxEye` (`skyPerRad`, `skyPeriod`).
- A point of a backdrop at screen x lies at the yaw `(x - 160) / skyPerRad` from the game's camera's way. Its height is
  where the game's own projection puts screen y, plus the camera's pitch (`g64_vr_sky_direction` in
  [vrview.c](../src/client/vrview.c)). `skyYaw` takes that direction in the camera's level frame to the eye.
- A backdrop as wide as the wrapping one is repeated all round, once: the game draws it twice, side by side, and the
  second is left out (`skySeen`). Other backdrops (the clouds of a parent backdrop) are drawn where the game put them.
- Each picture is drawn in pieces of about 0.08 radians across and a sixth of its height. Their straight edges stay
  close to the cylinder.

The eye then sees sky in every direction a wrapping backdrop covers, also behind and to the sides. Looking up, the
picture's edges curve, as lines of the same height on a dome do.

The log says `vr: sky: a backdrop round the head (101.9 pixels a radian, 640 pixels wide)` when the level's sky
changes. A level without a wrapping backdrop keeps step 1's sky: where the game's own field of view would show it.

Limits:

- The game moves a backdrop up as the camera looks down, by its own rule (`tilt` in `UpdateBackSprites`), not by its
  projection's. The sky's height can move a little as the head tilts.
- The game hides a child backdrop (a cloud) that is off its own screen. Those stay hidden in VR too.

## The menu's switch

The start screen's `SETTINGS`, `CAMERA` page has three rows for VR, kept in settings.ini (`[vr]`):

| Row | Values | What it does |
| --- | --- | --- |
| `VR` | `NO`, `YES` | `YES` starts VR in each game, as `--vr` does |
| `VR TURN` | `SNAP`, `SMOOTH` | The right stick's turn |
| `VR SCALE` | `SMALL`, `HUMAN`, `TALL` | The world's scale |

`--vr` still works, with `VR` at `NO`. `--vr-test` uses `VR TURN` and `VR SCALE` too.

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
  eye's place in the head), times the build orientation. Positions are in meters, times the world's scale (14 game
  units a meter by default; see "The world's scale").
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
| A backdrop (the Sprite2D microcode: the sky's pictures) | on a cylinder round the head, all round (`skyYaw`; see "The sky"). In a level without a wrapping backdrop: far away, where the game's own field of view would show it (`sky`) |

The window's own interface (the Esc menu, the Cheats window, the name tags and the scripts' texts over the balls) draws
over the window only. The pause menu and its Settings are drawn by the game, on the head-locked panel.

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
4. Start a game from the start screen: SINGLEPLAYER, PRACTICE, LEVEL SELECT, for example. The headset shows the level.

With SteamVR: connect the Quest to SteamVR (Steam Link, or Link with SteamVR started from it). In SteamVR's settings,
make SteamVR the active OpenXR runtime. Then steps 3 and 4.

On Linux: Monado or SteamVR as the active runtime (`/etc/xdg/openxr/1/active_runtime.json`, or `XR_RUNTIME_JSON`), the
system's `libopenxr-loader1`, and an X11 session (or SDL on X11: `SDL_VIDEODRIVER=x11`).

`XR_RUNTIME_JSON=FILE` picks a runtime's manifest for one run, on Windows and Linux.

## Where the code is

| What | Where |
| --- | --- |
| The math: quaternions, the eye's projection, the eye's view, the panel, the sky and its cylinder, the cover field of view, the center, the test head, the world's scale | src/client/vrview.h, vrview.c |
| The controllers' mapping: buttons, triggers, grips, the d-pad, the turns, Start and the recenter; the fold of window frames; the test's controls | src/client/vrinput.h, vrinput.c |
| The controllers in OpenXR: the action set, the bindings, the sync, the profiles' log | src/client/vrxr.c (`make_actions`, `read_actions`, `g64_xr_controls`, `g64_xr_recenter`) |
| The controllers in the window's loop, the turn's cut, the scale | weemitt/src/port/platform.c (`vr_controls_window_frame`, `vr_controls_game_frame`) |
| The VR stick, the turn and the eye's height | src/client/firstperson.c (`fp_input_vr`, `g64_fp_turn`, the eye in `g64_fp_view`) |
| The sky's rate from the game, and its cylinder | `G64VRSky` in weemitt/src/game/g64camera.c, `netplay_vr_sky` in netplay.c, `sky_cylinder` in weemitt/src/gfx/gfx_dl.c |
| The menu's rows and their settings | weemitt/src/port/g64launcher.cpp (`R_VR`, `R_VR_TURN`, `R_VR_SCALE`), `port_vr` and the others in platform.c, settings.c |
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
  Step 3 added: the VR stick to the side and back (no turn of the heading), C-left and C-right that reach the game,
  the d-pad as a full stick, a snap that turns the view; the eye's height after a quarter second, equal at 20 and 60
  game frames a second, and a jump taken at once; the sky's cylinder (ahead, a quarter turn, half a turn, the top
  with the pitch, `skyYaw` with a pitched build and a turned head); the scales; the mapping: A, B, X, Y, the triggers'
  and grips' hysteresis, the left stick's dead zone and circle, the d-pad, C-up and C-down, the snap and its rest,
  the larger axis only, the smooth turn, Start on a short press, the recenter on a long one, input that goes away,
  the merge with the window's pad, the fold of window frames and the test's controls.
  `make test-windows` runs it under Wine too and compares the output.
- `make vrtest` runs tests/rom/vr_window.py: a game alone in Atlantis 1, without VR, with `--vr-test`, and with the
  head held for the draw. The hashes at frame 300 are equal. The window shows two eyes. They differ by a small shift:
  the right eye sees the near ground further left. As the head turns left, the picture moves right by about the
  head's turn. With the head held for the draw, the picture stays while the built view turns. Then, with the test
  head held ahead and the controllers fed by `G64_VR_TEST_PAD` through the same mapping as a headset's:
  - A, the left stick up and the right trigger give the same hash as A, the stick up and Z from the window's pad
    (`G64_TEST_INPUT`). Both differ from a game with no input.
  - A snap to the right first: another hash. A snap right and one back left: the walk's hash again.
  - The menu button held 2 seconds: the log says it recentered, and the hash is the one with no input (no Start).
  - Pirates 1 with the head held 2.6 radians to the left and 0.4 up: the sky's clouds reach the eye's left edge.
    Without the cylinder that part of the eye was one flat color.

  `G64_VR_TEST_PAD=FROM-TO:BUTTONS:LX:LY:RX:RY:LT:RT:LG:RG;...` feeds the controllers by game frame. BUTTONS is a
  string of A, B, X, Y and M (the menu button), or `-`. It works with `--vr-test` and with `--vr`.
- `make vrxr` runs tests/rom/vr_xr.py: a game alone in Atlantis 1, without VR, then with `--vr`:
  - With no runtime (`XR_RUNTIME_JSON` names a missing file): one line names the failed step, the game is drawn flat,
    and its hash is the same.
  - Under Monado, with `monado-service`, its simulated headset (`SIMULATED_ENABLE=1`) and its null compositor
    (`XRT_COMPOSITOR_NULL=1`), in its own `XDG_RUNTIME_DIR`. The service quits when its standard input closes, so it
    gets a pipe. The log names the runtime, the system, the extension, the formats, the swapchains (sRGB) and LOCAL.
    The session runs, 100 frames and more are submitted, and no step fails. The mirror shows the level in both eyes,
    and they differ. The hash at frame 300 is the same. Two simulated simple controllers (`SIMULATED_LEFT=simple`,
    `SIMULATED_RIGHT=simple`): the action set is attached, the runtime takes the bindings of all three profiles,
    the actions sync, and both hands are bound to `khr/simple_controller`. Monado's simulated controllers press
    nothing.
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
- Real controllers: the Touch and Index bindings were never bound by a runtime, and no real button was pressed. Only
  the simple controller's profile was bound (Monado). Whether Meta's runtime or SteamVR keeps a long press of the left
  menu button for itself isn't known.
- How the snap turn, the smooth turn, the eye's low-pass and the scales feel in a headset.
- The walk's direction while C-left or C-right is held (see "C-left and C-right in VR").
- The sky's cylinder in a headset: its seams, its height as the head tilts.

## Left for later

- The start screen and solo in the headset, on a flat panel. Today the session lives only while a game of the
  netplay client runs.
- Haptics: the controllers don't buzz.
- The Esc menu, the Cheats window, the Forge's panel, the name tags and the scripts' texts over the balls
  (`game.ball_text`) draw over the window only. Online menus that the game draws
  (the pause menu with its Settings, the chat) show on the head-locked panel.
- A child backdrop off the game's own screen stays hidden.
- The fade and the star are held to the head. The star's depth follows the wide field of view (overlay.c).
- The renderer's culling (`G_CULLDL`) in the recording pass uses the built view. A list outside it, but seen by an
  eye, is drawn without the blend between game frames.
