/* The OpenXR layer of the VR mode (vrxr.h, docs/vr.md). Written from the OpenXR 1.0 specification and the Khronos
 * headers in third_party/openxr. */
#include "vrxr.h"
#include "vrinput.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <SDL.h>
#include <SDL_syswm.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <unknwn.h> /* openxr_platform.h names IUnknown for Win32 */
#define XR_USE_PLATFORM_WIN32
#define G64_GLAPI __stdcall
#else
#include <X11/Xlib.h>
#include <GL/glx.h>
#define XR_USE_PLATFORM_XLIB
#define G64_GLAPI
#endif
#define XR_USE_GRAPHICS_API_OPENGL
#define XR_NO_PROTOTYPES
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_reflection.h>

void plog_printf(const char *fmt, ...);

/* The OpenGL names this file uses. */
#define G64_GL_FRAMEBUFFER 0x8D40
#define G64_GL_READ_FRAMEBUFFER 0x8CA8
#define G64_GL_DRAW_FRAMEBUFFER 0x8CA9
#define G64_GL_FRAMEBUFFER_BINDING 0x8CA6
#define G64_GL_COLOR_ATTACHMENT0 0x8CE0
#define G64_GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define G64_GL_TEXTURE_2D 0x0DE1
#define G64_GL_COLOR_BUFFER_BIT 0x4000
#define G64_GL_NEAREST 0x2600
#define G64_GL_SCISSOR_TEST 0x0C11
#define G64_GL_FRAMEBUFFER_SRGB 0x8DB9
#define G64_GL_SRGB8_ALPHA8 0x8C43
#define G64_GL_RGBA8 0x8058
#define G64_GL_VERSION 0x1F02

static struct {
    void (G64_GLAPI *GenFramebuffers)(int, unsigned int *);
    void (G64_GLAPI *DeleteFramebuffers)(int, const unsigned int *);
    void (G64_GLAPI *BindFramebuffer)(unsigned int, unsigned int);
    void (G64_GLAPI *FramebufferTexture2D)(unsigned int, unsigned int, unsigned int, unsigned int, int);
    unsigned int (G64_GLAPI *CheckFramebufferStatus)(unsigned int);
    void (G64_GLAPI *BlitFramebuffer)(int, int, int, int, int, int, int, int, unsigned int, unsigned int);
    void (G64_GLAPI *GetIntegerv)(unsigned int, int *);
    void (G64_GLAPI *Enable)(unsigned int);
    void (G64_GLAPI *Disable)(unsigned int);
    unsigned char (G64_GLAPI *IsEnabled)(unsigned int);
    const unsigned char *(G64_GLAPI *GetString)(unsigned int);
    unsigned int (G64_GLAPI *GetError)(void);
} gl;

/* The OpenXR functions, all through xrGetInstanceProcAddr. */
#define G64_XR_FUNCS(F)                                                                                                \
    F(xrDestroyInstance)                                                                                               \
    F(xrGetInstanceProperties)                                                                                         \
    F(xrGetSystem)                                                                                                     \
    F(xrGetSystemProperties)                                                                                           \
    F(xrEnumerateViewConfigurations)                                                                                   \
    F(xrEnumerateViewConfigurationViews)                                                                               \
    F(xrCreateSession)                                                                                                 \
    F(xrDestroySession)                                                                                                \
    F(xrBeginSession)                                                                                                  \
    F(xrEndSession)                                                                                                    \
    F(xrRequestExitSession)                                                                                            \
    F(xrEnumerateReferenceSpaces)                                                                                      \
    F(xrCreateReferenceSpace)                                                                                          \
    F(xrDestroySpace)                                                                                                  \
    F(xrLocateSpace)                                                                                                   \
    F(xrLocateViews)                                                                                                   \
    F(xrEnumerateSwapchainFormats)                                                                                     \
    F(xrCreateSwapchain)                                                                                               \
    F(xrDestroySwapchain)                                                                                              \
    F(xrEnumerateSwapchainImages)                                                                                      \
    F(xrAcquireSwapchainImage)                                                                                         \
    F(xrWaitSwapchainImage)                                                                                            \
    F(xrReleaseSwapchainImage)                                                                                         \
    F(xrWaitFrame)                                                                                                     \
    F(xrBeginFrame)                                                                                                    \
    F(xrEndFrame)                                                                                                      \
    F(xrPollEvent)                                                                                                     \
    F(xrGetOpenGLGraphicsRequirementsKHR)                                                                              \
    F(xrStringToPath)                                                                                                  \
    F(xrPathToString)                                                                                                  \
    F(xrCreateActionSet)                                                                                               \
    F(xrDestroyActionSet)                                                                                              \
    F(xrCreateAction)                                                                                                  \
    F(xrSuggestInteractionProfileBindings)                                                                             \
    F(xrAttachSessionActionSets)                                                                                       \
    F(xrSyncActions)                                                                                                   \
    F(xrGetActionStateBoolean)                                                                                         \
    F(xrGetActionStateFloat)                                                                                           \
    F(xrGetActionStateVector2f)                                                                                        \
    F(xrGetCurrentInteractionProfile)

#define G64_XR_DECLARE(name) static PFN_##name p_##name;
G64_XR_FUNCS(G64_XR_DECLARE)
static PFN_xrGetInstanceProcAddr p_xrGetInstanceProcAddr;
static PFN_xrEnumerateInstanceExtensionProperties p_xrEnumerateInstanceExtensionProperties;
static PFN_xrCreateInstance p_xrCreateInstance;

#define G64_XR_MAX_IMAGES 8

/* The controllers' actions (vrinput.h). */
enum {
    ACT_MOVE, ACT_TURN, ACT_A, ACT_B, ACT_X, ACT_Y, ACT_START, ACT_Z, ACT_L, ACT_R, ACT_DPAD, G64_XR_ACTIONS
};

static struct {
    void *loader;
    XrInstance instance;
    XrSystemId system;
    XrSession session;
    XrSpace space;     /* LOCAL, or STAGE */
    XrSpace viewSpace; /* VIEW: the head */
    XrSwapchain swapchain[2];
    unsigned int imageFbo[2][G64_XR_MAX_IMAGES];
    uint32_t imageCount[2];
    int eyeW, eyeH;
    XrSessionState state;
    int running;       /* between xrBeginSession and xrEndSession */
    int lost;          /* the runtime ended the session: the layer goes down at the next frame */
    int exiting;       /* g64_xr_stop asked the runtime to end the session */
    int began;         /* a frame began (xrBeginFrame) and waits for xrEndFrame */
    XrFrameState frame;
    long submitted;    /* frames sent with a projection layer */
    int periodLogged;
    /* The head and eyes. */
    int located;
    int recenter;      /* the next located head sets the center */
    g64_vr_pose center;      /* the head's yaw and place at the center, in the reference space */
    float lastPos[3];        /* the head's last valid place, in the reference space */
    int glChecked;     /* the first copy into the swapchains was checked for an OpenGL error */
    g64_vr_pose head;
    g64_vr_eye eyes[2];
    XrView views[2];   /* the eyes in the reference space at the frame's time: the projection layer's poses */
    int viewsValid;
    /* The controllers (vrinput.h): one action set, attached to the session. */
    XrActionSet actionSet;
    XrAction actions[G64_XR_ACTIONS];
    int actionsOn;     /* the set is attached: the actions are read each frame */
    int syncLogged;    /* a failed xrSyncActions was logged */
    g64_vr_controls controls;
} xr;

static const char *result_name(XrResult r) {
#define G64_XR_RESULT_CASE(name, value)                                                                                \
    case name:                                                                                                         \
        return #name;
    switch (r) {
        XR_LIST_ENUM_XrResult(G64_XR_RESULT_CASE)
    default:
        return "an unknown XrResult";
    }
#undef G64_XR_RESULT_CASE
}

static const char *state_name(XrSessionState s) {
#define G64_XR_STATE_CASE(name, value)                                                                                 \
    case name:                                                                                                         \
        return #name + 17; /* without XR_SESSION_STATE_ */
    switch (s) {
        XR_LIST_ENUM_XrSessionState(G64_XR_STATE_CASE)
    default:
        return "UNKNOWN";
    }
#undef G64_XR_STATE_CASE
}

/* One line for a failed step. The caller then stops the layer. */
static int fail(const char *step, XrResult r) {
    plog_printf("g64coopdx: vr: OpenXR: %s failed: %s (%d); the game is drawn flat", step, result_name(r), (int)r);
    return 0;
}

static int load_gl(void) {
#define G64_GL_LOAD(field, name)                                                                                       \
    if ((*(void **)&gl.field = SDL_GL_GetProcAddress(name)) == NULL)                                                   \
        return 0;
    G64_GL_LOAD(GenFramebuffers, "glGenFramebuffers")
    G64_GL_LOAD(DeleteFramebuffers, "glDeleteFramebuffers")
    G64_GL_LOAD(BindFramebuffer, "glBindFramebuffer")
    G64_GL_LOAD(FramebufferTexture2D, "glFramebufferTexture2D")
    G64_GL_LOAD(CheckFramebufferStatus, "glCheckFramebufferStatus")
    G64_GL_LOAD(BlitFramebuffer, "glBlitFramebuffer")
    G64_GL_LOAD(GetIntegerv, "glGetIntegerv")
    G64_GL_LOAD(Enable, "glEnable")
    G64_GL_LOAD(Disable, "glDisable")
    G64_GL_LOAD(IsEnabled, "glIsEnabled")
    G64_GL_LOAD(GetString, "glGetString")
    G64_GL_LOAD(GetError, "glGetError")
#undef G64_GL_LOAD
    return 1;
}

static int load_loader(void) {
#ifdef _WIN32
    static const char *const names[] = {"openxr_loader.dll"};
#else
    static const char *const names[] = {"libopenxr_loader.so.1", "libopenxr_loader.so"};
#endif
    size_t i;
    const char *err = "";

    for (i = 0; i < sizeof names / sizeof names[0] && xr.loader == NULL; i++) {
        xr.loader = SDL_LoadObject(names[i]);
        if (xr.loader == NULL) {
            err = SDL_GetError();
        }
    }
    if (xr.loader == NULL) {
        plog_printf("g64coopdx: vr: OpenXR: the loader %s wasn't found (%s); the game is drawn flat", names[0], err);
        return 0;
    }
    *(void **)&p_xrGetInstanceProcAddr = SDL_LoadFunction(xr.loader, "xrGetInstanceProcAddr");
    if (p_xrGetInstanceProcAddr == NULL) {
        plog_printf("g64coopdx: vr: OpenXR: the loader has no xrGetInstanceProcAddr; the game is drawn flat");
        return 0;
    }
    if (XR_FAILED(p_xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties",
                                          (PFN_xrVoidFunction *)&p_xrEnumerateInstanceExtensionProperties)) ||
        XR_FAILED(p_xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrCreateInstance",
                                          (PFN_xrVoidFunction *)&p_xrCreateInstance)) ||
        p_xrEnumerateInstanceExtensionProperties == NULL || p_xrCreateInstance == NULL) {
        plog_printf("g64coopdx: vr: OpenXR: the loader gives no xrCreateInstance; the game is drawn flat");
        return 0;
    }
    return 1;
}

static int load_instance_funcs(void) {
    XrResult r;
#define G64_XR_LOAD(name)                                                                                              \
    r = p_xrGetInstanceProcAddr(xr.instance, #name, (PFN_xrVoidFunction *)&p_##name);                                  \
    if (XR_FAILED(r) || p_##name == NULL)                                                                              \
        return fail("xrGetInstanceProcAddr(" #name ")", XR_FAILED(r) ? r : XR_ERROR_FUNCTION_UNSUPPORTED);
    G64_XR_FUNCS(G64_XR_LOAD)
#undef G64_XR_LOAD
    return 1;
}

/* 1 when the runtime offers the extension. Logs it. */
static int has_opengl_extension(void) {
    uint32_t n = 0, i;
    XrExtensionProperties props[256];
    XrResult r = p_xrEnumerateInstanceExtensionProperties(NULL, 0, &n, NULL);
    int found = 0;

    if (XR_FAILED(r)) {
        return fail("xrEnumerateInstanceExtensionProperties", r);
    }
    if (n > 256) {
        n = 256;
    }
    for (i = 0; i < n; i++) {
        props[i].type = XR_TYPE_EXTENSION_PROPERTIES;
        props[i].next = NULL;
    }
    r = p_xrEnumerateInstanceExtensionProperties(NULL, n, &n, props);
    if (XR_FAILED(r)) {
        return fail("xrEnumerateInstanceExtensionProperties", r);
    }
    for (i = 0; i < n; i++) {
        if (!strcmp(props[i].extensionName, XR_KHR_OPENGL_ENABLE_EXTENSION_NAME)) {
            found = 1;
        }
    }
    plog_printf("g64coopdx: vr: %s: %s (%u extensions offered)", XR_KHR_OPENGL_ENABLE_EXTENSION_NAME,
                found ? "offered" : "not offered", (unsigned)n);
    if (!found) {
        plog_printf("g64coopdx: vr: OpenXR: the runtime doesn't draw OpenGL; the game is drawn flat");
    }
    return found;
}

static const char *format_name(int64_t f) {
    switch (f) {
    case G64_GL_SRGB8_ALPHA8:
        return "GL_SRGB8_ALPHA8";
    case G64_GL_RGBA8:
        return "GL_RGBA8";
    case 0x8C41:
        return "GL_SRGB8";
    case 0x8051:
        return "GL_RGB8";
    case 0x805B:
        return "GL_RGBA16";
    case 0x881A:
        return "GL_RGBA16F";
    case 0x8059:
        return "GL_RGB10_A2";
    case 0x8C3A:
        return "GL_R11F_G11F_B10F";
    case 0x81A5:
        return "GL_DEPTH_COMPONENT16";
    case 0x81A6:
        return "GL_DEPTH_COMPONENT24";
    case 0x8CAC:
        return "GL_DEPTH_COMPONENT32F";
    case 0x88F0:
        return "GL_DEPTH24_STENCIL8";
    case 0x8CAD:
        return "GL_DEPTH32F_STENCIL8";
    default:
        return NULL;
    }
}

/* The graphics binding: SDL's OpenGL context and its window. */
#ifdef _WIN32
static int make_binding(SDL_Window *window, XrGraphicsBindingOpenGLWin32KHR *b) {
    HMODULE gl32 = GetModuleHandleA("opengl32.dll");
    typedef HDC(WINAPI * GetDC_t)(void);
    typedef HGLRC(WINAPI * GetContext_t)(void);
    GetDC_t getDC = NULL;
    GetContext_t getContext = NULL;

    (void)window;
    if (gl32 != NULL) {
        getDC = (GetDC_t)(void (*)(void))GetProcAddress(gl32, "wglGetCurrentDC");
        getContext = (GetContext_t)(void (*)(void))GetProcAddress(gl32, "wglGetCurrentContext");
    }
    memset(b, 0, sizeof *b);
    b->type = XR_TYPE_GRAPHICS_BINDING_OPENGL_WIN32_KHR;
    b->hDC = getDC != NULL ? getDC() : NULL;
    b->hGLRC = getContext != NULL ? getContext() : NULL;
    if (b->hDC == NULL || b->hGLRC == NULL) {
        plog_printf("g64coopdx: vr: OpenXR: the window has no current WGL context; the game is drawn flat");
        return 0;
    }
    return 1;
}
#else
static int make_binding(SDL_Window *window, XrGraphicsBindingOpenGLXlibKHR *b) {
    SDL_SysWMinfo info;
    Display *(*getDisplay)(void);
    GLXContext (*getContext)(void);
    GLXDrawable (*getDrawable)(void);
    int (*queryContext)(Display *, GLXContext, int, int *);
    GLXFBConfig *(*chooseConfig)(Display *, int, const int *, int *);
    int (*configAttrib)(Display *, GLXFBConfig, int, int *);
    void *x11;
    int (*xFree)(void *) = NULL;
    Display *dpy;
    GLXContext ctx;
    int id = 0, n = 0;
    int attribs[3];
    GLXFBConfig *configs;
    int visual = 0;

    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(window, &info) || info.subsystem != SDL_SYSWM_X11) {
        plog_printf("g64coopdx: vr: OpenXR: the window isn't an X11 window (SDL's video driver is %s); the game is "
                    "drawn flat", SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none");
        return 0;
    }
    *(void **)&getDisplay = SDL_GL_GetProcAddress("glXGetCurrentDisplay");
    *(void **)&getContext = SDL_GL_GetProcAddress("glXGetCurrentContext");
    *(void **)&getDrawable = SDL_GL_GetProcAddress("glXGetCurrentDrawable");
    *(void **)&queryContext = SDL_GL_GetProcAddress("glXQueryContext");
    *(void **)&chooseConfig = SDL_GL_GetProcAddress("glXChooseFBConfig");
    *(void **)&configAttrib = SDL_GL_GetProcAddress("glXGetFBConfigAttrib");
    if (!getDisplay || !getContext || !getDrawable || !queryContext || !chooseConfig || !configAttrib) {
        plog_printf("g64coopdx: vr: OpenXR: the OpenGL context isn't a GLX context; the game is drawn flat");
        return 0;
    }
    dpy = getDisplay();
    ctx = getContext();
    if (dpy == NULL || ctx == NULL) {
        plog_printf("g64coopdx: vr: OpenXR: the window has no current GLX context; the game is drawn flat");
        return 0;
    }
    memset(b, 0, sizeof *b);
    b->type = XR_TYPE_GRAPHICS_BINDING_OPENGL_XLIB_KHR;
    b->xDisplay = dpy;
    b->glxContext = ctx;
    b->glxDrawable = getDrawable();
    /* The context's frame buffer configuration and its visual. */
    if (queryContext(dpy, ctx, GLX_FBCONFIG_ID, &id) == Success) {
        attribs[0] = GLX_FBCONFIG_ID;
        attribs[1] = id;
        attribs[2] = None;
        configs = chooseConfig(dpy, DefaultScreen(dpy), attribs, &n);
        if (configs != NULL && n > 0) {
            b->glxFBConfig = configs[0];
            if (configAttrib(dpy, configs[0], GLX_VISUAL_ID, &visual) == Success) {
                b->visualid = (uint32_t)visual;
            }
        }
        /* The program doesn't link Xlib: its XFree comes from SDL's copy of it. */
        x11 = SDL_LoadObject("libX11.so.6");
        if (x11 != NULL) {
            *(void **)&xFree = SDL_LoadFunction(x11, "XFree");
        }
        if (configs != NULL && xFree != NULL) {
            xFree(configs);
        }
        if (x11 != NULL) {
            SDL_UnloadObject(x11);
        }
    }
    return 1;
}
#endif

static void log_system(void) {
    XrSystemProperties sp;
    XrResult r;

    memset(&sp, 0, sizeof sp);
    sp.type = XR_TYPE_SYSTEM_PROPERTIES;
    r = p_xrGetSystemProperties(xr.instance, xr.system, &sp);
    if (XR_FAILED(r)) {
        plog_printf("g64coopdx: vr: xrGetSystemProperties: %s", result_name(r));
        return;
    }
    plog_printf("g64coopdx: vr: system: %s (vendor %u), swapchains up to %ux%u, %u layers, orientation tracking %s, "
                "position tracking %s", sp.systemName, (unsigned)sp.vendorId,
                (unsigned)sp.graphicsProperties.maxSwapchainImageWidth,
                (unsigned)sp.graphicsProperties.maxSwapchainImageHeight, (unsigned)sp.graphicsProperties.maxLayerCount,
                sp.trackingProperties.orientationTracking ? "on" : "off",
                sp.trackingProperties.positionTracking ? "on" : "off");
}

static int make_space(void) {
    XrReferenceSpaceType types[16];
    uint32_t n = 0, i;
    int local = 0, stage = 0;
    XrReferenceSpaceCreateInfo info;
    XrResult r = p_xrEnumerateReferenceSpaces(xr.session, 16, &n, types);

    if (XR_FAILED(r)) {
        return fail("xrEnumerateReferenceSpaces", r);
    }
    for (i = 0; i < n && i < 16; i++) {
        local |= types[i] == XR_REFERENCE_SPACE_TYPE_LOCAL;
        stage |= types[i] == XR_REFERENCE_SPACE_TYPE_STAGE;
    }
    if (!local && !stage) {
        return fail("the reference space (neither LOCAL nor STAGE is offered)", XR_ERROR_REFERENCE_SPACE_UNSUPPORTED);
    }
    memset(&info, 0, sizeof info);
    info.type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO;
    info.poseInReferenceSpace.orientation.w = 1.0f;
    info.referenceSpaceType = local ? XR_REFERENCE_SPACE_TYPE_LOCAL : XR_REFERENCE_SPACE_TYPE_STAGE;
    r = p_xrCreateReferenceSpace(xr.session, &info, &xr.space);
    if (XR_FAILED(r)) {
        return fail("xrCreateReferenceSpace", r);
    }
    info.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
    r = p_xrCreateReferenceSpace(xr.session, &info, &xr.viewSpace);
    if (XR_FAILED(r)) {
        return fail("xrCreateReferenceSpace(VIEW)", r);
    }
    plog_printf("g64coopdx: vr: reference space: %s", local ? "LOCAL" : "STAGE (LOCAL isn't offered)");
    return 1;
}

static int make_swapchains(void) {
    XrViewConfigurationView views[2];
    int64_t formats[64];
    uint32_t n = 0, i, e;
    int64_t format = 0;
    char list[1024];
    size_t used = 0;
    XrResult r;

    for (e = 0; e < 2; e++) {
        memset(&views[e], 0, sizeof views[e]);
        views[e].type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
    }
    r = p_xrEnumerateViewConfigurationViews(xr.instance, xr.system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &n,
                                            views);
    if (XR_FAILED(r)) {
        return fail("xrEnumerateViewConfigurationViews", r);
    }
    if (n != 2) {
        return fail("the stereo view configuration (not two views)", XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED);
    }
    for (e = 0; e < 2; e++) {
        plog_printf("g64coopdx: vr: eye %u: recommended %ux%u, largest %ux%u, %u samples", (unsigned)e,
                    (unsigned)views[e].recommendedImageRectWidth, (unsigned)views[e].recommendedImageRectHeight,
                    (unsigned)views[e].maxImageRectWidth, (unsigned)views[e].maxImageRectHeight,
                    (unsigned)views[e].recommendedSwapchainSampleCount);
    }
    /* Both eyes are drawn at one size (gfx_draw_frame_eyes): the larger recommended one. */
    xr.eyeW = (int)(views[0].recommendedImageRectWidth > views[1].recommendedImageRectWidth
                        ? views[0].recommendedImageRectWidth : views[1].recommendedImageRectWidth);
    xr.eyeH = (int)(views[0].recommendedImageRectHeight > views[1].recommendedImageRectHeight
                        ? views[0].recommendedImageRectHeight : views[1].recommendedImageRectHeight);
    for (e = 0; e < 2; e++) {
        if (xr.eyeW > (int)views[e].maxImageRectWidth) {
            xr.eyeW = (int)views[e].maxImageRectWidth;
        }
        if (xr.eyeH > (int)views[e].maxImageRectHeight) {
            xr.eyeH = (int)views[e].maxImageRectHeight;
        }
    }
    if (xr.eyeW <= 0 || xr.eyeH <= 0) {
        return fail("the eyes' size", XR_ERROR_SIZE_INSUFFICIENT);
    }

    r = p_xrEnumerateSwapchainFormats(xr.session, 64, &n, formats);
    if (XR_FAILED(r)) {
        return fail("xrEnumerateSwapchainFormats", r);
    }
    list[0] = 0;
    for (i = 0; i < n && i < 64; i++) {
        const char *name = format_name(formats[i]);
        int k = name != NULL ? snprintf(list + used, sizeof list - used, "%s%s", i ? ", " : "", name)
                             : snprintf(list + used, sizeof list - used, "%s0x%llX", i ? ", " : "",
                                        (unsigned long long)formats[i]);
        if (k > 0 && (size_t)k < sizeof list - used) {
            used += (size_t)k;
        }
    }
    plog_printf("g64coopdx: vr: swapchain formats: %s", list);
    /* The renderer's pictures hold the game's colors as the screen shows them (gamma encoded). An sRGB image takes
       them as they are: the copy into it converts nothing while GL_FRAMEBUFFER_SRGB is off. A plain RGBA8 image is
       read as linear, and the picture looks brighter. */
    for (i = 0; i < n && i < 64 && !format; i++) {
        if (formats[i] == G64_GL_SRGB8_ALPHA8) {
            format = formats[i];
        }
    }
    for (i = 0; i < n && i < 64 && !format; i++) {
        if (formats[i] == G64_GL_RGBA8) {
            format = formats[i];
        }
    }
    if (!format) {
        return fail("the swapchain format (neither GL_SRGB8_ALPHA8 nor GL_RGBA8 is offered)",
                    XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED);
    }

    for (e = 0; e < 2; e++) {
        XrSwapchainCreateInfo info;
        XrSwapchainImageOpenGLKHR images[G64_XR_MAX_IMAGES];
        uint32_t count = 0;

        memset(&info, 0, sizeof info);
        info.type = XR_TYPE_SWAPCHAIN_CREATE_INFO;
        info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
        info.format = format;
        info.sampleCount = 1;
        info.width = (uint32_t)xr.eyeW;
        info.height = (uint32_t)xr.eyeH;
        info.faceCount = 1;
        info.arraySize = 1;
        info.mipCount = 1;
        r = p_xrCreateSwapchain(xr.session, &info, &xr.swapchain[e]);
        if (XR_FAILED(r)) {
            return fail("xrCreateSwapchain", r);
        }
        for (i = 0; i < G64_XR_MAX_IMAGES; i++) {
            memset(&images[i], 0, sizeof images[i]);
            images[i].type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR;
        }
        r = p_xrEnumerateSwapchainImages(xr.swapchain[e], 0, &count, NULL);
        if (XR_FAILED(r)) {
            return fail("xrEnumerateSwapchainImages", r);
        }
        if (count == 0 || count > G64_XR_MAX_IMAGES) {
            return fail("xrEnumerateSwapchainImages (too many images)", XR_ERROR_SIZE_INSUFFICIENT);
        }
        r = p_xrEnumerateSwapchainImages(xr.swapchain[e], count, &count, (XrSwapchainImageBaseHeader *)images);
        if (XR_FAILED(r)) {
            return fail("xrEnumerateSwapchainImages", r);
        }
        xr.imageCount[e] = count;
        /* A framebuffer for each image: the eye's picture is copied into it. */
        gl.GenFramebuffers((int)count, xr.imageFbo[e]);
        for (i = 0; i < count; i++) {
            gl.BindFramebuffer(G64_GL_FRAMEBUFFER, xr.imageFbo[e][i]);
            gl.FramebufferTexture2D(G64_GL_FRAMEBUFFER, G64_GL_COLOR_ATTACHMENT0, G64_GL_TEXTURE_2D, images[i].image,
                                    0);
            if (gl.CheckFramebufferStatus(G64_GL_FRAMEBUFFER) != G64_GL_FRAMEBUFFER_COMPLETE) {
                gl.BindFramebuffer(G64_GL_FRAMEBUFFER, 0);
                plog_printf("g64coopdx: vr: OpenXR: a swapchain image can't be drawn into (its framebuffer isn't "
                            "complete); the game is drawn flat");
                return 0;
            }
        }
        gl.BindFramebuffer(G64_GL_FRAMEBUFFER, 0);
    }
    plog_printf("g64coopdx: vr: swapchains: 2 of %dx%d, %s, %u and %u images", xr.eyeW, xr.eyeH, format_name(format),
                (unsigned)xr.imageCount[0], (unsigned)xr.imageCount[1]);
    return 1;
}

static void make_actions(void);

int g64_xr_start(struct SDL_Window *window) {
    XrInstanceCreateInfo ici;
    XrInstanceProperties ip;
    XrSystemGetInfo sgi;
    XrGraphicsRequirementsOpenGLKHR req;
    XrSessionCreateInfo sci;
    XrViewConfigurationType configs[8];
    uint32_t n = 0, i;
    int stereo = 0;
    int major = 0, minor = 0;
    const char *ext = XR_KHR_OPENGL_ENABLE_EXTENSION_NAME;
    const char *version;
#ifdef _WIN32
    XrGraphicsBindingOpenGLWin32KHR binding;
#else
    XrGraphicsBindingOpenGLXlibKHR binding;
#endif
    XrResult r;

    if (xr.instance != XR_NULL_HANDLE) {
        return xr.session != XR_NULL_HANDLE;
    }
    memset(&xr, 0, sizeof xr);
    g64_vr_test_eyes(xr.eyes);
    xr.head.orientation = g64_vr_quat_identity();
    xr.recenter = 1;
    if (!load_gl()) {
        plog_printf("g64coopdx: vr: OpenXR: the OpenGL framebuffer functions are missing; the game is drawn flat");
        return 0;
    }
    if (!load_loader() || !has_opengl_extension()) {
        g64_xr_stop();
        return 0;
    }

    memset(&ici, 0, sizeof ici);
    ici.type = XR_TYPE_INSTANCE_CREATE_INFO;
    snprintf(ici.applicationInfo.applicationName, sizeof ici.applicationInfo.applicationName, "g64coopdx");
    ici.applicationInfo.applicationVersion = 1;
    snprintf(ici.applicationInfo.engineName, sizeof ici.applicationInfo.engineName, "weemitt");
    ici.applicationInfo.engineVersion = 1;
    /* OpenXR 1.0: every runtime takes it, also those of the 1.0 loaders. */
    ici.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
    ici.enabledExtensionCount = 1;
    ici.enabledExtensionNames = &ext;
    r = p_xrCreateInstance(&ici, &xr.instance);
    if (XR_FAILED(r)) {
        xr.instance = XR_NULL_HANDLE;
        fail("xrCreateInstance", r);
        g64_xr_stop();
        return 0;
    }
    if (!load_instance_funcs()) {
        g64_xr_stop();
        return 0;
    }
    memset(&ip, 0, sizeof ip);
    ip.type = XR_TYPE_INSTANCE_PROPERTIES;
    if (XR_SUCCEEDED(p_xrGetInstanceProperties(xr.instance, &ip))) {
        plog_printf("g64coopdx: vr: runtime: %s %u.%u.%u", ip.runtimeName, (unsigned)XR_VERSION_MAJOR(ip.runtimeVersion),
                    (unsigned)XR_VERSION_MINOR(ip.runtimeVersion), (unsigned)XR_VERSION_PATCH(ip.runtimeVersion));
    }

    memset(&sgi, 0, sizeof sgi);
    sgi.type = XR_TYPE_SYSTEM_GET_INFO;
    sgi.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    r = p_xrGetSystem(xr.instance, &sgi, &xr.system);
    if (XR_FAILED(r)) {
        /* XR_ERROR_FORM_FACTOR_UNAVAILABLE: the runtime is there, the headset isn't (not plugged in, or Link is off). */
        fail("xrGetSystem (a head-mounted display)", r);
        g64_xr_stop();
        return 0;
    }
    log_system();
    r = p_xrEnumerateViewConfigurations(xr.instance, xr.system, 8, &n, configs);
    if (XR_FAILED(r)) {
        fail("xrEnumerateViewConfigurations", r);
        g64_xr_stop();
        return 0;
    }
    for (i = 0; i < n && i < 8; i++) {
        stereo |= configs[i] == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    }
    if (!stereo) {
        fail("the view configuration PRIMARY_STEREO", XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED);
        g64_xr_stop();
        return 0;
    }

    /* The runtime must be asked for its OpenGL requirements before the session. */
    memset(&req, 0, sizeof req);
    req.type = XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR;
    r = p_xrGetOpenGLGraphicsRequirementsKHR(xr.instance, xr.system, &req);
    if (XR_FAILED(r)) {
        fail("xrGetOpenGLGraphicsRequirementsKHR", r);
        g64_xr_stop();
        return 0;
    }
    version = (const char *)gl.GetString(G64_GL_VERSION);
    if (version != NULL) {
        sscanf(version, "%d.%d", &major, &minor);
    }
    plog_printf("g64coopdx: vr: OpenGL: the runtime takes %u.%u to %u.%u; the window's context is %s",
                (unsigned)XR_VERSION_MAJOR(req.minApiVersionSupported),
                (unsigned)XR_VERSION_MINOR(req.minApiVersionSupported),
                (unsigned)XR_VERSION_MAJOR(req.maxApiVersionSupported),
                (unsigned)XR_VERSION_MINOR(req.maxApiVersionSupported), version ? version : "unknown");
    if (major > 0 && XR_MAKE_VERSION(major, minor, 0) < XR_MAKE_VERSION(XR_VERSION_MAJOR(req.minApiVersionSupported),
                                                                        XR_VERSION_MINOR(req.minApiVersionSupported), 0)) {
        fail("the OpenGL version (older than the runtime takes)", XR_ERROR_GRAPHICS_DEVICE_INVALID);
        g64_xr_stop();
        return 0;
    }

    if (!make_binding((SDL_Window *)window, &binding)) {
        g64_xr_stop();
        return 0;
    }
    memset(&sci, 0, sizeof sci);
    sci.type = XR_TYPE_SESSION_CREATE_INFO;
    sci.next = &binding;
    sci.systemId = xr.system;
    r = p_xrCreateSession(xr.instance, &sci, &xr.session);
    if (XR_FAILED(r)) {
        xr.session = XR_NULL_HANDLE;
        fail("xrCreateSession", r);
        g64_xr_stop();
        return 0;
    }
    xr.state = XR_SESSION_STATE_UNKNOWN;
    if (!make_space() || !make_swapchains()) {
        g64_xr_stop();
        return 0;
    }
    make_actions();
    plog_printf("g64coopdx: vr: session made; it waits for the runtime's READY");
    return 1;
}

/* The controllers: an action set with the N64's controls, the bindings each controller profile suggests, and the set
   attached to the session. A profile the runtime refuses, or a set it won't attach, writes one line: the game then
   plays with the window's pad and keyboard. */
static const struct {
    const char *name;
    const char *label;
    XrActionType type;
} actionDefs[G64_XR_ACTIONS] = {
    {"move", "Move", XR_ACTION_TYPE_VECTOR2F_INPUT},  {"turn", "Turn and C up and down", XR_ACTION_TYPE_VECTOR2F_INPUT},
    {"a", "A", XR_ACTION_TYPE_BOOLEAN_INPUT},         {"b", "B", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"c_left", "C left", XR_ACTION_TYPE_BOOLEAN_INPUT}, {"c_right", "C right", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"start", "Start", XR_ACTION_TYPE_BOOLEAN_INPUT}, {"z", "Z", XR_ACTION_TYPE_FLOAT_INPUT},
    {"l", "L", XR_ACTION_TYPE_FLOAT_INPUT},           {"r", "R", XR_ACTION_TYPE_FLOAT_INPUT},
    {"dpad", "D-pad", XR_ACTION_TYPE_FLOAT_INPUT},
};

typedef struct {
    int action;
    const char *path;
} binding_def;

static const binding_def touchBindings[] = {
    {ACT_MOVE, "/user/hand/left/input/thumbstick"},    {ACT_TURN, "/user/hand/right/input/thumbstick"},
    {ACT_A, "/user/hand/right/input/a/click"},         {ACT_B, "/user/hand/right/input/b/click"},
    {ACT_X, "/user/hand/left/input/x/click"},          {ACT_Y, "/user/hand/left/input/y/click"},
    {ACT_START, "/user/hand/left/input/menu/click"},   {ACT_Z, "/user/hand/right/input/trigger/value"},
    {ACT_L, "/user/hand/left/input/trigger/value"},    {ACT_R, "/user/hand/right/input/squeeze/value"},
    {ACT_DPAD, "/user/hand/left/input/squeeze/value"},
};
/* The Index controllers have A and B on each hand and no menu button: the left A and B are C-left and C-right, and
   the left stick's click is Start. */
static const binding_def indexBindings[] = {
    {ACT_MOVE, "/user/hand/left/input/thumbstick"},    {ACT_TURN, "/user/hand/right/input/thumbstick"},
    {ACT_A, "/user/hand/right/input/a/click"},         {ACT_B, "/user/hand/right/input/b/click"},
    {ACT_X, "/user/hand/left/input/a/click"},          {ACT_Y, "/user/hand/left/input/b/click"},
    {ACT_START, "/user/hand/left/input/thumbstick/click"}, {ACT_Z, "/user/hand/right/input/trigger/value"},
    {ACT_L, "/user/hand/left/input/trigger/value"},    {ACT_R, "/user/hand/right/input/squeeze/value"},
    {ACT_DPAD, "/user/hand/left/input/squeeze/value"},
};
/* The simple controller has a select and a menu button on each hand: A, B and Start only. */
static const binding_def simpleBindings[] = {
    {ACT_A, "/user/hand/right/input/select/click"},    {ACT_B, "/user/hand/left/input/select/click"},
    {ACT_START, "/user/hand/left/input/menu/click"},   {ACT_START, "/user/hand/right/input/menu/click"},
};

static void suggest(const char *profile, const binding_def *defs, int count) {
    XrActionSuggestedBinding b[16];
    XrInteractionProfileSuggestedBinding s;
    XrPath path;
    XrResult r;
    int i;

    if (XR_FAILED(r = p_xrStringToPath(xr.instance, profile, &path))) {
        plog_printf("g64coopdx: vr: controllers: the profile %s: xrStringToPath: %s", profile, result_name(r));
        return;
    }
    for (i = 0; i < count && i < 16; i++) {
        b[i].action = xr.actions[defs[i].action];
        if (XR_FAILED(r = p_xrStringToPath(xr.instance, defs[i].path, &b[i].binding))) {
            plog_printf("g64coopdx: vr: controllers: %s: xrStringToPath: %s", defs[i].path, result_name(r));
            return;
        }
    }
    memset(&s, 0, sizeof s);
    s.type = XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING;
    s.interactionProfile = path;
    s.countSuggestedBindings = (uint32_t)i;
    s.suggestedBindings = b;
    r = p_xrSuggestInteractionProfileBindings(xr.instance, &s);
    if (XR_FAILED(r)) {
        plog_printf("g64coopdx: vr: controllers: the runtime refused the bindings for %s: %s", profile, result_name(r));
    }
}

static void make_actions(void) {
    XrActionSetCreateInfo si;
    XrActionCreateInfo ai;
    XrSessionActionSetsAttachInfo at;
    XrResult r;
    int i;

    memset(&si, 0, sizeof si);
    si.type = XR_TYPE_ACTION_SET_CREATE_INFO;
    snprintf(si.actionSetName, sizeof si.actionSetName, "gameplay");
    snprintf(si.localizedActionSetName, sizeof si.localizedActionSetName, "Gameplay");
    r = p_xrCreateActionSet(xr.instance, &si, &xr.actionSet);
    if (XR_FAILED(r)) {
        xr.actionSet = XR_NULL_HANDLE;
        plog_printf("g64coopdx: vr: controllers: xrCreateActionSet failed: %s; the window's pad and keyboard play",
                    result_name(r));
        return;
    }
    for (i = 0; i < G64_XR_ACTIONS; i++) {
        memset(&ai, 0, sizeof ai);
        ai.type = XR_TYPE_ACTION_CREATE_INFO;
        ai.actionType = actionDefs[i].type;
        snprintf(ai.actionName, sizeof ai.actionName, "%s", actionDefs[i].name);
        snprintf(ai.localizedActionName, sizeof ai.localizedActionName, "%s", actionDefs[i].label);
        r = p_xrCreateAction(xr.actionSet, &ai, &xr.actions[i]);
        if (XR_FAILED(r)) {
            plog_printf("g64coopdx: vr: controllers: xrCreateAction (%s) failed: %s; the window's pad and keyboard "
                        "play", actionDefs[i].name, result_name(r));
            return;
        }
    }
    suggest("/interaction_profiles/oculus/touch_controller", touchBindings,
            (int)(sizeof touchBindings / sizeof touchBindings[0]));
    suggest("/interaction_profiles/valve/index_controller", indexBindings,
            (int)(sizeof indexBindings / sizeof indexBindings[0]));
    suggest("/interaction_profiles/khr/simple_controller", simpleBindings,
            (int)(sizeof simpleBindings / sizeof simpleBindings[0]));
    memset(&at, 0, sizeof at);
    at.type = XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO;
    at.countActionSets = 1;
    at.actionSets = &xr.actionSet;
    r = p_xrAttachSessionActionSets(xr.session, &at);
    if (XR_FAILED(r)) {
        plog_printf("g64coopdx: vr: controllers: xrAttachSessionActionSets failed: %s; the window's pad and keyboard "
                    "play", result_name(r));
        return;
    }
    xr.actionsOn = 1;
    plog_printf("g64coopdx: vr: controllers: actions ready (Touch, Index and simple controllers)");
}

/* The profile the runtime chose for each hand, after it changed. */
static void log_profiles(void) {
    static const char *const hands[2] = {"/user/hand/left", "/user/hand/right"};
    int h;

    for (h = 0; h < 2; h++) {
        XrPath hand;
        XrInteractionProfileState st;
        char name[XR_MAX_PATH_LENGTH];
        uint32_t n = 0;

        memset(&st, 0, sizeof st);
        st.type = XR_TYPE_INTERACTION_PROFILE_STATE;
        if (XR_FAILED(p_xrStringToPath(xr.instance, hands[h], &hand)) ||
            XR_FAILED(p_xrGetCurrentInteractionProfile(xr.session, hand, &st))) {
            continue;
        }
        if (st.interactionProfile == XR_NULL_PATH ||
            XR_FAILED(p_xrPathToString(xr.instance, st.interactionProfile, sizeof name, &n, name))) {
            plog_printf("g64coopdx: vr: controllers: %s: none", hands[h]);
        } else {
            plog_printf("g64coopdx: vr: controllers: %s: %s", hands[h], name);
        }
    }
}

/* The controllers' states for this frame. Without focus, or for an action no controller gives, they rest. */
static void read_actions(void) {
    XrActiveActionSet active;
    XrActionsSyncInfo si;
    XrActionStateGetInfo gi;
    XrResult r;
    g64_vr_controls c;
    int i;

    memset(&xr.controls, 0, sizeof xr.controls);
    if (!xr.actionsOn) {
        return;
    }
    active.actionSet = xr.actionSet;
    active.subactionPath = XR_NULL_PATH;
    memset(&si, 0, sizeof si);
    si.type = XR_TYPE_ACTIONS_SYNC_INFO;
    si.countActiveActionSets = 1;
    si.activeActionSets = &active;
    r = p_xrSyncActions(xr.session, &si);
    if (XR_FAILED(r)) {
        if (!xr.syncLogged) {
            xr.syncLogged = 1;
            plog_printf("g64coopdx: vr: controllers: xrSyncActions: %s", result_name(r));
        }
        return;
    }
    if (r == XR_SESSION_NOT_FOCUSED) {
        return;
    }
    memset(&c, 0, sizeof c);
    for (i = 0; i < G64_XR_ACTIONS; i++) {
        memset(&gi, 0, sizeof gi);
        gi.type = XR_TYPE_ACTION_STATE_GET_INFO;
        gi.action = xr.actions[i];
        if (actionDefs[i].type == XR_ACTION_TYPE_VECTOR2F_INPUT) {
            XrActionStateVector2f v;
            memset(&v, 0, sizeof v);
            v.type = XR_TYPE_ACTION_STATE_VECTOR2F;
            if (XR_FAILED(p_xrGetActionStateVector2f(xr.session, &gi, &v)) || !v.isActive) {
                continue;
            }
            c.active = 1;
            if (i == ACT_MOVE) {
                c.lx = v.currentState.x;
                c.ly = v.currentState.y;
            } else {
                c.rx = v.currentState.x;
                c.ry = v.currentState.y;
            }
        } else if (actionDefs[i].type == XR_ACTION_TYPE_FLOAT_INPUT) {
            XrActionStateFloat f;
            memset(&f, 0, sizeof f);
            f.type = XR_TYPE_ACTION_STATE_FLOAT;
            if (XR_FAILED(p_xrGetActionStateFloat(xr.session, &gi, &f)) || !f.isActive) {
                continue;
            }
            c.active = 1;
            *(i == ACT_Z ? &c.rt : i == ACT_L ? &c.lt : i == ACT_R ? &c.rg : &c.lg) = f.currentState;
        } else {
            XrActionStateBoolean b;
            memset(&b, 0, sizeof b);
            b.type = XR_TYPE_ACTION_STATE_BOOLEAN;
            if (XR_FAILED(p_xrGetActionStateBoolean(xr.session, &gi, &b)) || !b.isActive) {
                continue;
            }
            c.active = 1;
            *(i == ACT_A ? &c.a : i == ACT_B ? &c.b : i == ACT_X ? &c.x : i == ACT_Y ? &c.y : &c.menu) =
                b.currentState ? 1 : 0;
        }
    }
    xr.controls = c;
}

int g64_xr_controls(g64_vr_controls *c) {
    *c = xr.controls;
    return xr.controls.active;
}

void g64_xr_recenter(void) {
    if (xr.session != XR_NULL_HANDLE) {
        xr.recenter = 1;
    }
}

static void end_session(void) {
    XrResult r = p_xrEndSession(xr.session);
    if (XR_FAILED(r)) {
        plog_printf("g64coopdx: vr: xrEndSession: %s", result_name(r));
    }
    xr.running = 0;
}

static void poll_events(void) {
    XrEventDataBuffer ev;
    int guard;

    for (guard = 0; guard < 64; guard++) {
        XrResult r;

        memset(&ev, 0, sizeof ev);
        ev.type = XR_TYPE_EVENT_DATA_BUFFER;
        r = p_xrPollEvent(xr.instance, &ev);
        if (r != XR_SUCCESS) {
            if (XR_FAILED(r)) {
                plog_printf("g64coopdx: vr: xrPollEvent: %s", result_name(r));
            }
            return;
        }
        switch (ev.type) {
        case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED: {
            const XrEventDataSessionStateChanged *s = (const XrEventDataSessionStateChanged *)&ev;

            xr.state = s->state;
            plog_printf("g64coopdx: vr: session state: %s", state_name(s->state));
            if (s->state == XR_SESSION_STATE_READY && !xr.running) {
                XrSessionBeginInfo bi;

                memset(&bi, 0, sizeof bi);
                bi.type = XR_TYPE_SESSION_BEGIN_INFO;
                bi.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                r = p_xrBeginSession(xr.session, &bi);
                if (XR_FAILED(r)) {
                    fail("xrBeginSession", r);
                    xr.lost = 1;
                } else {
                    xr.running = 1;
                    plog_printf("g64coopdx: vr: session running");
                }
            } else if (s->state == XR_SESSION_STATE_STOPPING && xr.running) {
                end_session();
            } else if ((s->state == XR_SESSION_STATE_EXITING || s->state == XR_SESSION_STATE_LOSS_PENDING) &&
                       !xr.exiting) {
                plog_printf("g64coopdx: vr: the runtime ended the session (%s); the game is drawn flat",
                            state_name(s->state));
                xr.lost = 1;
            }
            break;
        }
        case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING:
            plog_printf("g64coopdx: vr: the runtime is going away (instance loss pending); the game is drawn flat");
            xr.lost = 1;
            break;
        case XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING:
            /* The player recentered in the runtime: the next located head is the new center. */
            xr.recenter = 1;
            break;
        case XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED:
            if (xr.actionsOn) {
                log_profiles();
            }
            break;
        case XR_TYPE_EVENT_DATA_EVENTS_LOST:
            plog_printf("g64coopdx: vr: the runtime lost %u events",
                        (unsigned)((const XrEventDataEventsLost *)&ev)->lostEventCount);
            break;
        default:
            break;
        }
    }
}

int g64_xr_on(void) {
    return xr.session != XR_NULL_HANDLE && !xr.lost;
}

int g64_xr_frame_begin(void) {
    XrFrameWaitInfo wi;
    XrFrameBeginInfo bi;
    XrResult r;

    if (xr.session == XR_NULL_HANDLE || xr.began) {
        return xr.began;
    }
    poll_events();
    if (xr.lost || !xr.running) {
        return 0;
    }
    memset(&wi, 0, sizeof wi);
    wi.type = XR_TYPE_FRAME_WAIT_INFO;
    memset(&xr.frame, 0, sizeof xr.frame);
    xr.frame.type = XR_TYPE_FRAME_STATE;
    r = p_xrWaitFrame(xr.session, &wi, &xr.frame);
    if (XR_FAILED(r)) {
        fail("xrWaitFrame", r);
        xr.lost = 1;
        return 0;
    }
    if (!xr.periodLogged) {
        xr.periodLogged = 1;
        plog_printf("g64coopdx: vr: the headset shows a frame every %.2f ms", xr.frame.predictedDisplayPeriod / 1e6);
    }
    memset(&bi, 0, sizeof bi);
    bi.type = XR_TYPE_FRAME_BEGIN_INFO;
    r = p_xrBeginFrame(xr.session, &bi);
    if (XR_FAILED(r)) {
        fail("xrBeginFrame", r);
        xr.lost = 1;
        return 0;
    }
    xr.began = 1;
    xr.viewsValid = 0;
    read_actions();
    return 1;
}

static g64_vr_pose pose_of(const XrPosef *p) {
    g64_vr_pose out;

    out.orientation.x = p->orientation.x;
    out.orientation.y = p->orientation.y;
    out.orientation.z = p->orientation.z;
    out.orientation.w = p->orientation.w;
    out.position[0] = p->position.x;
    out.position[1] = p->position.y;
    out.position[2] = p->position.z;
    return out;
}

int g64_xr_locate(void) {
    XrSpaceLocation loc;
    XrViewLocateInfo li;
    XrViewState vs;
    XrView views[2];
    uint32_t n = 0;
    int e;
    XrResult r;

    if (!xr.began) {
        return 0;
    }
    /* The head: the VIEW space in the reference space. */
    memset(&loc, 0, sizeof loc);
    loc.type = XR_TYPE_SPACE_LOCATION;
    r = p_xrLocateSpace(xr.viewSpace, xr.space, xr.frame.predictedDisplayTime, &loc);
    if (XR_SUCCEEDED(r) && (loc.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {
        g64_vr_pose raw = pose_of(&loc.pose);

        if (loc.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT) {
            memcpy(xr.lastPos, raw.position, sizeof xr.lastPos);
        } else {
            /* Orientation only: the head stays where it was last. */
            memcpy(raw.position, xr.lastPos, sizeof raw.position);
        }
        if (xr.recenter) {
            float yaw, pitch;

            g64_vr_center_make(&raw, &xr.center);
            g64_vr_yaw_pitch(xr.center.orientation, &yaw, &pitch);
            xr.recenter = 0;
            plog_printf("g64coopdx: vr: centered: yaw %.2f, place %.2f %.2f %.2f m", yaw, raw.position[0],
                        raw.position[1], raw.position[2]);
        }
        g64_vr_center_apply(&xr.center, &raw, &xr.head);
        xr.located = 1;
    } else if (XR_FAILED(r)) {
        plog_printf("g64coopdx: vr: xrLocateSpace: %s", result_name(r));
    }

    /* The eyes in the head: the views in the VIEW space. */
    memset(&li, 0, sizeof li);
    li.type = XR_TYPE_VIEW_LOCATE_INFO;
    li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    li.displayTime = xr.frame.predictedDisplayTime;
    li.space = xr.viewSpace;
    for (e = 0; e < 2; e++) {
        memset(&views[e], 0, sizeof views[e]);
        views[e].type = XR_TYPE_VIEW;
    }
    memset(&vs, 0, sizeof vs);
    vs.type = XR_TYPE_VIEW_STATE;
    r = p_xrLocateViews(xr.session, &li, &vs, 2, &n, views);
    if (XR_SUCCEEDED(r) && n == 2 && (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT)) {
        for (e = 0; e < 2; e++) {
            xr.eyes[e].pose = pose_of(&views[e].pose);
            xr.eyes[e].fov.left = views[e].fov.angleLeft;
            xr.eyes[e].fov.right = views[e].fov.angleRight;
            xr.eyes[e].fov.up = views[e].fov.angleUp;
            xr.eyes[e].fov.down = views[e].fov.angleDown;
        }
    }

    /* The eyes in the reference space: the projection layer says where each picture was seen from. */
    li.space = xr.space;
    for (e = 0; e < 2; e++) {
        memset(&views[e], 0, sizeof views[e]);
        views[e].type = XR_TYPE_VIEW;
    }
    memset(&vs, 0, sizeof vs);
    vs.type = XR_TYPE_VIEW_STATE;
    r = p_xrLocateViews(xr.session, &li, &vs, 2, &n, views);
    if (XR_SUCCEEDED(r) && n == 2 && (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT)) {
        xr.views[0] = views[0];
        xr.views[1] = views[1];
        xr.viewsValid = 1;
    }
    return 1;
}

int g64_xr_pose(g64_vr_pose *head, g64_vr_eye eyes[2]) {
    *head = xr.head;
    eyes[0] = xr.eyes[0];
    eyes[1] = xr.eyes[1];
    return xr.located;
}

int g64_xr_eye_size(int *w, int *h) {
    *w = xr.eyeW;
    *h = xr.eyeH;
    return xr.session != XR_NULL_HANDLE && xr.eyeW > 0;
}

/* Copies the eyes' pictures into the swapchains' next images. Returns 1 when both went. */
static int copy_eyes(const unsigned int fbos[2]) {
    int bound = 0;
    int srgb, scissor;
    int ok = 1;
    int e;

    gl.GetIntegerv(G64_GL_FRAMEBUFFER_BINDING, &bound);
    srgb = gl.IsEnabled(G64_GL_FRAMEBUFFER_SRGB);
    scissor = gl.IsEnabled(G64_GL_SCISSOR_TEST);
    gl.Disable(G64_GL_FRAMEBUFFER_SRGB);
    gl.Disable(G64_GL_SCISSOR_TEST);
    for (e = 0; e < 2; e++) {
        XrSwapchainImageAcquireInfo ai;
        XrSwapchainImageWaitInfo wi;
        XrSwapchainImageReleaseInfo ri;
        uint32_t index = 0;
        XrResult r;

        memset(&ai, 0, sizeof ai);
        ai.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO;
        r = p_xrAcquireSwapchainImage(xr.swapchain[e], &ai, &index);
        if (XR_FAILED(r) || index >= xr.imageCount[e]) {
            fail("xrAcquireSwapchainImage", XR_FAILED(r) ? r : XR_ERROR_RUNTIME_FAILURE);
            xr.lost = 1;
            ok = 0;
            break;
        }
        memset(&wi, 0, sizeof wi);
        wi.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO;
        wi.timeout = XR_INFINITE_DURATION;
        r = p_xrWaitSwapchainImage(xr.swapchain[e], &wi);
        if (XR_SUCCEEDED(r)) {
            if (!xr.glChecked && e == 0) {
                while (gl.GetError() != 0) {
                }
            }
            gl.BindFramebuffer(G64_GL_READ_FRAMEBUFFER, fbos[e]);
            gl.BindFramebuffer(G64_GL_DRAW_FRAMEBUFFER, xr.imageFbo[e][index]);
            gl.BlitFramebuffer(0, 0, xr.eyeW, xr.eyeH, 0, 0, xr.eyeW, xr.eyeH, G64_GL_COLOR_BUFFER_BIT,
                               G64_GL_NEAREST);
            if (!xr.glChecked && e == 1) {
                /* The first copy only: an error here would leave the headset dark with a good log. */
                unsigned int err = gl.GetError();
                xr.glChecked = 1;
                if (err != 0) {
                    plog_printf("g64coopdx: vr: OpenGL error 0x%04X in the copy into the swapchains", err);
                } else {
                    plog_printf("g64coopdx: vr: the first copy into the swapchains is done");
                }
            }
        } else {
            fail("xrWaitSwapchainImage", r);
            xr.lost = 1;
            ok = 0;
        }
        memset(&ri, 0, sizeof ri);
        ri.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO;
        r = p_xrReleaseSwapchainImage(xr.swapchain[e], &ri);
        if (XR_FAILED(r)) {
            fail("xrReleaseSwapchainImage", r);
            xr.lost = 1;
            ok = 0;
        }
        if (!ok) {
            break;
        }
    }
    gl.BindFramebuffer(G64_GL_FRAMEBUFFER, (unsigned int)bound);
    if (srgb) {
        gl.Enable(G64_GL_FRAMEBUFFER_SRGB);
    }
    if (scissor) {
        gl.Enable(G64_GL_SCISSOR_TEST);
    }
    return ok;
}

void g64_xr_frame_end(const unsigned int fbos[2]) {
    XrCompositionLayerProjectionView pv[2];
    XrCompositionLayerProjection layer;
    const XrCompositionLayerBaseHeader *layers[1];
    XrFrameEndInfo ei;
    int send;
    int e;
    XrResult r;

    if (!xr.began) {
        return;
    }
    xr.began = 0;
    send = fbos != NULL && xr.frame.shouldRender && xr.viewsValid && !xr.lost && copy_eyes(fbos);
    memset(&ei, 0, sizeof ei);
    ei.type = XR_TYPE_FRAME_END_INFO;
    ei.displayTime = xr.frame.predictedDisplayTime;
    ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    if (send) {
        for (e = 0; e < 2; e++) {
            memset(&pv[e], 0, sizeof pv[e]);
            pv[e].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
            pv[e].pose = xr.views[e].pose;
            pv[e].fov = xr.views[e].fov;
            pv[e].subImage.swapchain = xr.swapchain[e];
            pv[e].subImage.imageRect.extent.width = xr.eyeW;
            pv[e].subImage.imageRect.extent.height = xr.eyeH;
        }
        memset(&layer, 0, sizeof layer);
        layer.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION;
        layer.space = xr.space;
        layer.viewCount = 2;
        layer.views = pv;
        layers[0] = (const XrCompositionLayerBaseHeader *)&layer;
        ei.layerCount = 1;
        ei.layers = layers;
    }
    r = p_xrEndFrame(xr.session, &ei);
    if (XR_FAILED(r)) {
        fail("xrEndFrame", r);
        xr.lost = 1;
        return;
    }
    if (send) {
        xr.submitted++;
        if (xr.submitted == 1) {
            plog_printf("g64coopdx: vr: 1 frame submitted");
        } else if (xr.submitted == 10 || xr.submitted == 100 || xr.submitted % 1000 == 0) {
            plog_printf("g64coopdx: vr: %ld frames submitted", xr.submitted);
        }
    }
}

void g64_xr_stop(void) {
    int e;
    uint32_t i;

    if (xr.session != XR_NULL_HANDLE) {
        g64_xr_frame_end(NULL);
        if (xr.running && !xr.lost) {
            /* Ask the runtime to stop the session, and keep its frames going until it says STOPPING. */
            Uint32 until = SDL_GetTicks() + 3000;

            xr.exiting = 1;
            if (XR_SUCCEEDED(p_xrRequestExitSession(xr.session))) {
                while (xr.running && !xr.lost && SDL_GetTicks() < until) {
                    if (g64_xr_frame_begin()) {
                        g64_xr_frame_end(NULL);
                    } else {
                        SDL_Delay(5);
                    }
                }
            }
        }
        if (xr.running) {
            end_session();
        }
        for (e = 0; e < 2; e++) {
            if (xr.swapchain[e] != XR_NULL_HANDLE) {
                p_xrDestroySwapchain(xr.swapchain[e]);
            }
            for (i = 0; i < xr.imageCount[e]; i++) {
                if (xr.imageFbo[e][i]) {
                    gl.DeleteFramebuffers(1, &xr.imageFbo[e][i]);
                }
            }
        }
        if (xr.actionSet != XR_NULL_HANDLE) {
            p_xrDestroyActionSet(xr.actionSet);
        }
        if (xr.viewSpace != XR_NULL_HANDLE) {
            p_xrDestroySpace(xr.viewSpace);
        }
        if (xr.space != XR_NULL_HANDLE) {
            p_xrDestroySpace(xr.space);
        }
        p_xrDestroySession(xr.session);
        plog_printf("g64coopdx: vr: session ended; %ld frames submitted", xr.submitted);
    }
    if (xr.instance != XR_NULL_HANDLE && p_xrDestroyInstance != NULL) {
        p_xrDestroyInstance(xr.instance);
    }
    if (xr.loader != NULL) {
        SDL_UnloadObject(xr.loader);
    }
    memset(&xr, 0, sizeof xr);
}
