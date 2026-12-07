/* The OpenXR layer of the VR mode (docs/vr.md, step 2): a headset's session, its head and eyes, and the pictures sent
 * to it.
 *
 * The OpenXR loader is loaded at run time (openxr_loader.dll on Windows, libopenxr_loader.so.1 on Linux). Every
 * other function comes through its xrGetInstanceProcAddr. When a step fails, one log line names the step and the
 * XrResult, the layer stops, and the game is drawn flat.
 *
 * The renderer is OpenGL 3.3 in SDL's window: the session takes SDL's context (XR_KHR_opengl_enable). Call these
 * with that context current, from the thread that draws.
 *
 * A window frame with a running session:
 *   g64_xr_frame_begin()      xrPollEvent, then xrWaitFrame and xrBeginFrame: the headset paces the frame
 *   g64_xr_locate()           the head and the eyes at the frame's predicted display time
 *   ... the game's frames, the eyes drawn into the caller's framebuffers ...
 *   g64_xr_frame_end(fbos)    the pictures copied into the swapchains' images, xrEndFrame with a projection layer
 *
 * Without a running session (the headset is off, or the runtime hasn't made the session ready), g64_xr_frame_begin
 * only polls the events and returns 0; the window's own pacing applies. */
#ifndef G64_VRXR_H
#define G64_VRXR_H

#include "vrinput.h"
#include "vrview.h"

struct SDL_Window;

/* Starts the layer for the window: the loader, the instance, the head-mounted display, the session, the reference
   space and one swapchain per eye. Logs what the runtime offers. Returns 1 when the session is made; 0 after one log
   line that says which step failed. */
int g64_xr_start(struct SDL_Window *window);
/* Ends the session (it asks the runtime to stop it first) and frees all the layer made. */
void g64_xr_stop(void);
/* 1 while the layer is up. It goes down by itself when the runtime ends the session (EXITING, LOSS_PENDING). */
int g64_xr_on(void);
/* Polls the runtime's events. While the session runs, waits for the headset's next frame and begins it. Returns 1
   when a frame began: g64_xr_frame_end must follow in the same window frame. */
int g64_xr_frame_begin(void);
/* Locates the head and the eyes at the begun frame's predicted display time. The head is in the space where the
   game's camera looks ahead: the head's yaw and place when the session started (or at the runtime's last
   recentering) are taken away. Returns 1 when a frame began. */
int g64_xr_locate(void);
/* The latest head and eyes. Returns 0 until the runtime located them once; the eyes are then a stand-in. */
int g64_xr_pose(g64_vr_pose *head, g64_vr_eye eyes[2]);
/* The size of each eye's picture. Returns 0 while the layer is down. */
int g64_xr_eye_size(int *w, int *h);
/* The controllers as the begun frame read them (xrSyncActions). Returns 0, with the controls at rest, while the runtime
   gives no input: no controller, no focus, or no action set. */
int g64_xr_controls(g64_vr_controls *c);
/* The next located head sets the center again: where it looks is ahead. */
void g64_xr_recenter(void);
/* Ends the begun frame. With fbos (two framebuffers of the eye size, color single-sampled), their pictures are copied
   into the swapchains' images and sent as a projection layer, when the runtime wants a picture; with NULL, the frame
   ends without one. Does nothing when no frame began. */
void g64_xr_frame_end(const unsigned int fbos[2]);

#endif
