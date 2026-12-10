/**
 * Shared FMV player: Media Foundation decode onto a D3D8 texture.
 *
 * For a title whose video is a container Windows can already decode, the
 * decoder does not have to be emulated for the video to be watchable. The
 * recompiled title still decides when: it opens the file as its own logic
 * dictates, and the runtime plays the file it opened.
 */

#ifndef XBOXRECOMP_VIDEO_PLAYER_H
#define XBOXRECOMP_VIDEO_PLAYER_H

#include <stdint.h>

/* Initialize/shutdown Media Foundation (call once at app start/end) */
int  video_init(void);
void video_shutdown(void);

/* Open a video file for playback. Returns 0 on success. */
int  video_open(const char *path);

/* Advance playback by dt seconds, decode next frame if needed.
 * Returns 1 if a new frame is ready, 0 if unchanged, -1 if finished. */
int  video_update(float dt);

/* Render the current video frame as a fullscreen quad.
 * Call between BeginScene/EndScene. */
void video_render(void);

/* Check if the video has finished playing. */
int  video_is_finished(void);

/* Close the current video and release resources. */
void video_close(void);

/* === Boot sequence state machine === */

/* Boot phases */

/* Get current boot phase */

/* Advance boot state machine. Call once per frame.
 * skip=1 if user pressed a button to skip current video.
 * Returns the new phase. */

/* Render current boot phase (video frame or press-start screen). */


/* Play one video file, start to finish, in its own window on its own thread.
 * Returns 0 if the pump started. Blocking work happens on that thread, so the
 * guest carries on running while the video plays. */
int  xbox_VideoPlayFile(const char *host_path);
int  xbox_VideoIsPlaying(void);

/* Write the current decoded frame to a 24-bit BMP -- evidence that real
 * pixels reached the renderer, which a log line cannot give. */
int  video_dump_frame_bmp(const char *path);

/* Show the guest framebuffer in its own window (RECOMP_FB_WINDOW). Whatever
 * the title renders into guest RAM appears there; nothing else scans it out. */
void xbox_FramebufferWindowStart(void);
void xbox_FramebufferWindowSet(uint32_t fb_va, uint32_t pitch);
/* Rows per displayed row: 2 for a 2x2 anti-aliased surface, else 1. */
void xbox_FramebufferWindowSetAA(uint32_t sy);
/* Convolution kernel the title resolves its 2x1 surface with: 0 none, 1 quincunx. */
void xbox_FramebufferWindowSetAAKernel(uint32_t kernel);
/* A render back end that draws at a multiple of the title's resolution
 * (guest memory still gets the title's size) hands the window the larger
 * frame on the GPU: given the buffer flipped to, the function copies that
 * surface into a D3D11 texture shared with the window -- a shared handle with
 * a keyed mutex, both sides using key 0 -- and returns 1 with the handle and
 * the factor; else 0, and the window shows guest memory. Called on the thread
 * that flips, right after the back end's flip. Only one texture of the
 * handles given out is written at a time, never the one given out last. */
typedef struct {
    void    *handle;            /* IDXGIResource::GetSharedHandle */
    uint32_t scale;             /* the texture is the surface times this ... */
    uint32_t scale_x;           /* ... across this, if not 0 (else scale too) */
    float    fx, fy;            /* the exact factors, if not 0 (a monitor's size
                                 * need not be a whole multiple) */
    uint32_t flags;             /* XBOX_GPU_FRAME_* */
} XboxFramebufferGpuFrame;
/* The texture holds the surface without its anti-aliasing samples, drawn
 * at the shown size: shown as it is, not resolved. */
#define XBOX_GPU_FRAME_RESOLVED 1u
typedef int (*XboxFramebufferGpu)(uint32_t fb_va, uint32_t pitch,
                                  XboxFramebufferGpuFrame *out);
void xbox_FramebufferWindowSetGpu(XboxFramebufferGpu fn);
/* The shape (width / height) the frame about to be presented is shown at, for
 * a back end that knows it frame by frame -- a title drawing its game for a
 * widescreen TV and its menus for 4:3, say. Called on the thread that flips,
 * before the frame is presented; 0 goes back to RECOMP_DISPLAY_ASPECT or the
 * frame's own shape. A PVIDEO frame is always shown at the frame's shape. */
void xbox_FramebufferWindowSetFrameAspect(float aspect);
/* The pointer over the window, in the frame's pixels (640 x 480 for a
 * 640 x 480 frame) as the frame is shown, borders left out. Returns 1 while
 * it is over the picture. */
int  xbox_FramebufferWindowPointer(int *x, int *y);
/* The TV encoder's flicker filter, 0 (off) to 5, as the title set it. */
void xbox_FramebufferWindowSetFlicker(uint32_t level);
/* The level the title set, again: after RECOMP_FLICKER_FILTER changed. */
void xbox_FramebufferWindowFlickerAgain(void);
/* Settings changed while running (a game's own settings page): vsync on or
 * off from the next frame, as RECOMP_PRESENT_VSYNC at the start; the window
 * in borderless fullscreen or not, as F11 switches it. */
void xbox_FramebufferWindowSetVsync(int on);
void xbox_FramebufferWindowSetFullscreen(int on);
/* An outline, for ms milliseconds, of where a picture of shape aspect
 * (width / height) reaches in the window (D3D11 presentation). */
void xbox_FramebufferWindowShowOutline(float aspect, uint32_t ms);
/* The gamma ramp the console's DAC puts every scanned-out pixel through, as
 * the title wrote it into the palette registers: 256 red values, then 256
 * green, then 256 blue. The window shows the frame through it (D3D11
 * presentation); identity until a title sets one. */
void xbox_FramebufferWindowSetGamma(const uint8_t ramp[768]);
/* The levels the console's video output gives the picture after the ramp,
 * as measured on a capture of it: every channel becomes (value - black) *
 * gain, clamped to 0..255. Identity (0, 1) until a title sets them. */
void xbox_FramebufferWindowSetLevels(float black, float gain);
int  xbox_FramebufferDumpBmp(const char *path);
/* Title bar: "<XBE title> | FPS: n | draws: n". The name is the certificate's
 * UTF-16 title (40 chars max); the stats come from each flip. */
void xbox_FramebufferWindowSetTitle(const uint16_t *name, int max_chars);
void xbox_FramebufferWindowFrameStats(uint32_t draws);

#if !defined(_WIN32)
/* POSIX hosts: the framebuffer window needs the process main thread (AppKit
 * on macOS), so a title that wants it calls this from main() with its boot
 * sequence. With RECOMP_FB_WINDOW set it opens the window, runs guest_main on
 * a pthread and pumps events until guest_main returns (its value is returned)
 * or the window is closed (the process exits). Otherwise, or headless, it
 * just calls guest_main. */
int  xbox_HostWindowMain(int (*guest_main)(void));
#endif

#endif /* BURNOUT3_VIDEO_PLAYER_H */
