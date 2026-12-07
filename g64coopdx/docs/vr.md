# VR

This page is for developers. It says how the VR mode draws the game for a headset, where its code is, and what is
tested. The VR mode is built in steps:

1. Stereo drawing without a headset. Done: this page.
2. The OpenXR layer, on Windows and Linux, tested with Monado's simulated headset.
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
`vr_test_draw`). Without `--vr-test`, none of it runs, and the renderer draws as before.

## Where the code is

| What | Where |
| --- | --- |
| The math: quaternions, the eye's projection, the eye's view, the panel, the sky, the cover field of view, the test head | src/client/vrview.h, vrview.c |
| The VR heading and pitch of the first-person view | src/client/firstperson.h (`vr`, `headYaw`, `headPitch`), firstperson.c |
| The view built for VR | src/client/netplay.c (`netplay_set_vr`, `netplay_vr_built`, the view in `netplay_frame`) |
| The wide field of view on the view's copy | `G64SetVRView` in weemitt/src/game/g64camera.c |
| The projection override, the panel, the sprites, the backdrops | weemitt/src/gfx/gfx_dl.c (`eye_projection`, `sprite_to_eye`, `screen_vertex`) |
| The eyes' drawing and the mirror | weemitt/src/gfx/gfx.c (`gfx_draw_frame_eyes`, `gfx_draw_mirror`, `gfx_eye_targets`); `GfxEye` in gfx.h |
| `--vr-test` | weemitt/src/port/platform.c |

## What is tested

- `make test` runs tests/net/vrview_test.c: the eye's projection from its angles, symmetric and not; the yaw's sign
  and the axes; the eye's view, with the head turned or moved after the build; the cover field of view; the panel and
  the sky; the inverse and the slerp; the first-person view's VR heading and pitch, and the stick that walks that way.
  `make test-windows` runs it under Wine too and compares the output.
- `make vrtest` runs tests/rom/vr_window.py: a game alone in Atlantis 1, without VR, with `--vr-test`, and with the
  head held for the draw. The hashes at frame 300 are equal. The window shows two eyes. They differ by a small shift:
  the right eye sees the near ground further left. As the head turns left, the picture moves right by about the
  head's turn. With the head held for the draw, the picture stays while the built view turns.
- `make regress` shows 0 differences. A game without `--vr-test` draws the same pictures as before.

## Left for later

- Step 2: OpenXR. It gives the head's pose, the eyes and their swapchain images. `gfx_draw_frame_eyes` draws into
  their framebuffers. The session's start, its frame timing and the recentering are step 2's.
- Step 3: the Touch controllers' mapping, a snap turn, smoothing, and the world's scale (`G64_VR_UNITS_PER_METER`).
  The stick pulled back still turns the heading round at once, as in the First Person packs.
- The backdrops cover only the part of the eye that the game's own view would show. A sky all round needs its own
  drawing.
- The fade and the star are held to the head. The star's depth follows the wide field of view (overlay.c).
- The renderer's culling (`G_CULLDL`) in the recording pass uses the built view. A list outside it, but seen by an
  eye, is drawn without the blend between game frames.
