/*
 * baseos-hwtest -- Dynamic ARM64 runtime verification tool for Pocket AIS (RK3562).
 *
 * Uses dlopen() against libSDL2-2.0.so.0, libGLESv2.so.2, and libasound.so.2
 * inside usr-lib.sqfs (zero build-time -dev headers required) to prove:
 *   1. Dynamic linker (/lib/ld-linux-aarch64.so.1) & glibc work
 *   2. SDL2 KMS/DRM + Mali-G52 Bifrost EGL/GLES2 hardware rendering works
 *   3. ALSA + RK817 audio playback works
 *
 * Usage:
 *   baseos-hwtest --gpu [--seconds N]
 *   baseos-hwtest --audio
 *   baseos-hwtest --all [--seconds N]
 */
#define _POSIX_C_SOURCE 200809L
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Minimal SDL2 constants & function pointer types */
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_WINDOW_OPENGL 0x00000002u
#define SDL_WINDOW_FULLSCREEN_DESKTOP 0x00001001u
#define SDL_GL_CONTEXT_PROFILE_MASK 21
#define SDL_GL_CONTEXT_PROFILE_ES 0x0004
#define SDL_GL_CONTEXT_MAJOR_VERSION 17
#define SDL_GL_CONTEXT_MINOR_VERSION 18
#define SDL_GL_DOUBLEBUFFER 5

typedef int (*pfn_SDL_Init)(uint32_t);
typedef void (*pfn_SDL_Quit)(void);
typedef const char *(*pfn_SDL_GetError)(void);
typedef int (*pfn_SDL_GL_SetAttribute)(int, int);
typedef void *(*pfn_SDL_CreateWindow)(const char *, int, int, int, int, uint32_t);
typedef void (*pfn_SDL_DestroyWindow)(void *);
typedef void *(*pfn_SDL_GL_CreateContext)(void *);
typedef void (*pfn_SDL_GL_DeleteContext)(void *);
typedef void (*pfn_SDL_GL_SwapWindow)(void *);
typedef int (*pfn_SDL_GL_SetSwapInterval)(int);
typedef void (*pfn_SDL_GetWindowSize)(void *, int *, int *);
typedef void (*pfn_SDL_PumpEvents)(void);

/* Minimal GLES2 constants & function pointer types */
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef char GLchar;

#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_TRIANGLES 0x0004
#define GL_FLOAT 0x1406
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82

typedef const unsigned char *(*pfn_glGetString)(GLenum);
typedef void (*pfn_glViewport)(GLint, GLint, GLsizei, GLsizei);
typedef void (*pfn_glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
typedef void (*pfn_glClear)(unsigned int);
typedef GLuint (*pfn_glCreateShader)(GLenum);
typedef void (*pfn_glShaderSource)(GLuint, GLsizei, const GLchar **, const GLint *);
typedef void (*pfn_glCompileShader)(GLuint);
typedef void (*pfn_glGetShaderiv)(GLuint, GLenum, GLint *);
typedef GLuint (*pfn_glCreateProgram)(void);
typedef void (*pfn_glAttachShader)(GLuint, GLuint);
typedef void (*pfn_glLinkProgram)(GLuint);
typedef void (*pfn_glGetProgramiv)(GLuint, GLenum, GLint *);
typedef void (*pfn_glUseProgram)(GLuint);
typedef GLint (*pfn_glGetAttribLocation)(GLuint, const GLchar *);
typedef GLint (*pfn_glGetUniformLocation)(GLuint, const GLchar *);
typedef void (*pfn_glUniform1f)(GLint, GLfloat);
typedef void (*pfn_glEnableVertexAttribArray)(GLuint);
typedef void (*pfn_glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
typedef void (*pfn_glDrawArrays)(GLenum, GLint, GLsizei);

/* Minimal ALSA constants & function pointer types */
#define SND_PCM_STREAM_PLAYBACK 0
#define SND_PCM_FORMAT_S16_LE 2
#define SND_PCM_ACCESS_RW_INTERLEAVED 3

typedef int (*pfn_snd_pcm_open)(void **, const char *, int, int);
typedef int (*pfn_snd_pcm_set_params)(void *, int, int, unsigned int, unsigned int, int, unsigned int);
typedef long (*pfn_snd_pcm_writei)(void *, const void *, unsigned long);
typedef int (*pfn_snd_pcm_prepare)(void *);
typedef int (*pfn_snd_pcm_drain)(void *);
typedef int (*pfn_snd_pcm_close)(void *);
typedef const char *(*pfn_snd_strerror)(int);

static double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int run_gpu_test(int seconds)
{
    setenv("SDL_VIDEODRIVER", "kmsdrm", 0);

    void *sdl = dlopen("libSDL2-2.0.so.0", RTLD_NOW);
    if (!sdl) {
        fprintf(stderr, "GPU_FAIL: dlopen libSDL2-2.0.so.0 failed: %s\n", dlerror());
        return 1;
    }
    void *gles = dlopen("libGLESv2.so.2", RTLD_NOW);
    if (!gles) {
        fprintf(stderr, "GPU_FAIL: dlopen libGLESv2.so.2 failed: %s\n", dlerror());
        dlclose(sdl);
        return 1;
    }

    pfn_SDL_Init pSDL_Init = (pfn_SDL_Init)dlsym(sdl, "SDL_Init");
    pfn_SDL_Quit pSDL_Quit = (pfn_SDL_Quit)dlsym(sdl, "SDL_Quit");
    pfn_SDL_GetError pSDL_GetError = (pfn_SDL_GetError)dlsym(sdl, "SDL_GetError");
    pfn_SDL_GL_SetAttribute pSDL_GL_SetAttribute = (pfn_SDL_GL_SetAttribute)dlsym(sdl, "SDL_GL_SetAttribute");
    pfn_SDL_CreateWindow pSDL_CreateWindow = (pfn_SDL_CreateWindow)dlsym(sdl, "SDL_CreateWindow");
    pfn_SDL_DestroyWindow pSDL_DestroyWindow = (pfn_SDL_DestroyWindow)dlsym(sdl, "SDL_DestroyWindow");
    pfn_SDL_GL_CreateContext pSDL_GL_CreateContext = (pfn_SDL_GL_CreateContext)dlsym(sdl, "SDL_GL_CreateContext");
    pfn_SDL_GL_DeleteContext pSDL_GL_DeleteContext = (pfn_SDL_GL_DeleteContext)dlsym(sdl, "SDL_GL_DeleteContext");
    pfn_SDL_GL_SwapWindow pSDL_GL_SwapWindow = (pfn_SDL_GL_SwapWindow)dlsym(sdl, "SDL_GL_SwapWindow");
    pfn_SDL_GL_SetSwapInterval pSDL_GL_SetSwapInterval = (pfn_SDL_GL_SetSwapInterval)dlsym(sdl, "SDL_GL_SetSwapInterval");
    pfn_SDL_GetWindowSize pSDL_GetWindowSize = (pfn_SDL_GetWindowSize)dlsym(sdl, "SDL_GetWindowSize");
    pfn_SDL_PumpEvents pSDL_PumpEvents = (pfn_SDL_PumpEvents)dlsym(sdl, "SDL_PumpEvents");

    pfn_glGetString pglGetString = (pfn_glGetString)dlsym(gles, "glGetString");
    pfn_glViewport pglViewport = (pfn_glViewport)dlsym(gles, "glViewport");
    pfn_glClearColor pglClearColor = (pfn_glClearColor)dlsym(gles, "glClearColor");
    pfn_glClear pglClear = (pfn_glClear)dlsym(gles, "glClear");
    pfn_glCreateShader pglCreateShader = (pfn_glCreateShader)dlsym(gles, "glCreateShader");
    pfn_glShaderSource pglShaderSource = (pfn_glShaderSource)dlsym(gles, "glShaderSource");
    pfn_glCompileShader pglCompileShader = (pfn_glCompileShader)dlsym(gles, "glCompileShader");
    pfn_glGetShaderiv pglGetShaderiv = (pfn_glGetShaderiv)dlsym(gles, "glGetShaderiv");
    pfn_glCreateProgram pglCreateProgram = (pfn_glCreateProgram)dlsym(gles, "glCreateProgram");
    pfn_glAttachShader pglAttachShader = (pfn_glAttachShader)dlsym(gles, "glAttachShader");
    pfn_glLinkProgram pglLinkProgram = (pfn_glLinkProgram)dlsym(gles, "glLinkProgram");
    pfn_glGetProgramiv pglGetProgramiv = (pfn_glGetProgramiv)dlsym(gles, "glGetProgramiv");
    pfn_glUseProgram pglUseProgram = (pfn_glUseProgram)dlsym(gles, "glUseProgram");
    pfn_glGetAttribLocation pglGetAttribLocation = (pfn_glGetAttribLocation)dlsym(gles, "glGetAttribLocation");
    pfn_glGetUniformLocation pglGetUniformLocation = (pfn_glGetUniformLocation)dlsym(gles, "glGetUniformLocation");
    pfn_glUniform1f pglUniform1f = (pfn_glUniform1f)dlsym(gles, "glUniform1f");
    pfn_glEnableVertexAttribArray pglEnableVertexAttribArray = (pfn_glEnableVertexAttribArray)dlsym(gles, "glEnableVertexAttribArray");
    pfn_glVertexAttribPointer pglVertexAttribPointer = (pfn_glVertexAttribPointer)dlsym(gles, "glVertexAttribPointer");
    pfn_glDrawArrays pglDrawArrays = (pfn_glDrawArrays)dlsym(gles, "glDrawArrays");

    if (!pSDL_Init || !pSDL_CreateWindow || !pSDL_GL_CreateContext || !pglGetString) {
        fprintf(stderr, "GPU_FAIL: missing required SDL2/GLES2 symbols\n");
        dlclose(gles);
        dlclose(sdl);
        return 1;
    }

    if (pSDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "GPU_FAIL: SDL_Init(VIDEO) failed: %s\n", pSDL_GetError());
        dlclose(gles);
        dlclose(sdl);
        return 1;
    }

    pSDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    pSDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    pSDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    pSDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    void *win = pSDL_CreateWindow("BaseOS GPU Test", 0, 0, 1024, 768,
                                  SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) {
        fprintf(stderr, "GPU_FAIL: SDL_CreateWindow failed: %s\n", pSDL_GetError());
        pSDL_Quit();
        dlclose(gles);
        dlclose(sdl);
        return 1;
    }

    void *ctx = pSDL_GL_CreateContext(win);
    if (!ctx) {
        fprintf(stderr, "GPU_FAIL: SDL_GL_CreateContext failed: %s\n", pSDL_GetError());
        pSDL_DestroyWindow(win);
        pSDL_Quit();
        dlclose(gles);
        dlclose(sdl);
        return 1;
    }

    if (pSDL_GL_SetSwapInterval) pSDL_GL_SetSwapInterval(1);

    int w = 1024, h = 768;
    if (pSDL_GetWindowSize) pSDL_GetWindowSize(win, &w, &h);
    pglViewport(0, 0, w, h);

    const char *vendor = (const char *)pglGetString(GL_VENDOR);
    const char *renderer = (const char *)pglGetString(GL_RENDERER);
    const char *version = (const char *)pglGetString(GL_VERSION);
    printf("GL_VENDOR=%s\n", vendor ? vendor : "unknown");
    printf("GL_RENDERER=%s\n", renderer ? renderer : "unknown");
    printf("GL_VERSION=%s\n", version ? version : "unknown");
    printf("GL_RESOLUTION=%dx%d\n", w, h);
    fflush(stdout);

    /* Compile minimal spinning RGB triangle shader */
    const char *vsrc =
        "attribute vec2 a_pos;\n"
        "attribute vec3 a_col;\n"
        "uniform float u_ang;\n"
        "varying vec3 v_col;\n"
        "void main() {\n"
        "  float c = cos(u_ang), s = sin(u_ang);\n"
        "  vec2 p = vec2(a_pos.x * c - a_pos.y * s, a_pos.x * s + a_pos.y * c);\n"
        "  gl_Position = vec4(p, 0.0, 1.0);\n"
        "  v_col = a_col;\n"
        "}\n";
    const char *fsrc =
        "precision mediump float;\n"
        "varying vec3 v_col;\n"
        "void main() { gl_FragColor = vec4(v_col, 1.0); }\n";

    GLuint vs = pglCreateShader(GL_VERTEX_SHADER);
    pglShaderSource(vs, 1, &vsrc, NULL);
    pglCompileShader(vs);
    GLint ok = 0;
    pglGetShaderiv(vs, GL_COMPILE_STATUS, &ok);

    GLuint fs = pglCreateShader(GL_FRAGMENT_SHADER);
    pglShaderSource(fs, 1, &fsrc, NULL);
    pglCompileShader(fs);
    GLint ok2 = 0;
    pglGetShaderiv(fs, GL_COMPILE_STATUS, &ok2);

    GLuint prog = pglCreateProgram();
    if (ok && ok2) {
        pglAttachShader(prog, vs);
        pglAttachShader(prog, fs);
        pglLinkProgram(prog);
        pglGetProgramiv(prog, GL_LINK_STATUS, &ok);
    }

    static const GLfloat verts[] = {
         0.0f,  0.65f,  0.25f, 0.88f, 0.76f,
        -0.58f, -0.45f, 0.96f, 0.76f, 0.35f,
         0.58f, -0.45f, 0.35f, 0.56f, 0.96f,
    };

    GLint loc_pos = ok ? pglGetAttribLocation(prog, "a_pos") : -1;
    GLint loc_col = ok ? pglGetAttribLocation(prog, "a_col") : -1;
    GLint loc_ang = ok ? pglGetUniformLocation(prog, "u_ang") : -1;

    double t0 = now_sec();
    double t_end = t0 + (double)(seconds > 0 ? seconds : 2);
    int frames = 0;
    while (now_sec() < t_end) {
        double dt = now_sec() - t0;
        if (pSDL_PumpEvents) pSDL_PumpEvents();
        pglClearColor(0.05f, 0.09f, 0.14f, 1.0f);
        pglClear(GL_COLOR_BUFFER_BIT);
        if (ok && loc_pos >= 0 && loc_col >= 0) {
            pglUseProgram(prog);
            if (loc_ang >= 0) pglUniform1f(loc_ang, (GLfloat)(dt * 2.4));
            pglEnableVertexAttribArray((GLuint)loc_pos);
            pglEnableVertexAttribArray((GLuint)loc_col);
            pglVertexAttribPointer((GLuint)loc_pos, 2, GL_FLOAT, 0, 5 * sizeof(GLfloat), verts);
            pglVertexAttribPointer((GLuint)loc_col, 3, GL_FLOAT, 0, 5 * sizeof(GLfloat), verts + 2);
            pglDrawArrays(GL_TRIANGLES, 0, 3);
        }
        pSDL_GL_SwapWindow(win);
        frames++;
    }
    double elapsed = now_sec() - t0;
    double fps = elapsed > 0.0 ? (double)frames / elapsed : 0.0;
    printf("GL_FRAMES=%d\n", frames);
    printf("GL_FPS=%.1f\n", fps);
    fflush(stdout);

    pSDL_GL_DeleteContext(ctx);
    pSDL_DestroyWindow(win);
    pSDL_Quit();
    dlclose(gles);
    dlclose(sdl);
    return frames > 0 ? 0 : 1;
}

static int run_audio_test(void)
{
    void *alsa = dlopen("libasound.so.2", RTLD_NOW);
    if (!alsa) {
        fprintf(stderr, "AUDIO_FAIL: dlopen libasound.so.2 failed: %s\n", dlerror());
        return 1;
    }

    pfn_snd_pcm_open psnd_pcm_open = (pfn_snd_pcm_open)dlsym(alsa, "snd_pcm_open");
    pfn_snd_pcm_set_params psnd_pcm_set_params = (pfn_snd_pcm_set_params)dlsym(alsa, "snd_pcm_set_params");
    pfn_snd_pcm_writei psnd_pcm_writei = (pfn_snd_pcm_writei)dlsym(alsa, "snd_pcm_writei");
    pfn_snd_pcm_prepare psnd_pcm_prepare = (pfn_snd_pcm_prepare)dlsym(alsa, "snd_pcm_prepare");
    pfn_snd_pcm_drain psnd_pcm_drain = (pfn_snd_pcm_drain)dlsym(alsa, "snd_pcm_drain");
    pfn_snd_pcm_close psnd_pcm_close = (pfn_snd_pcm_close)dlsym(alsa, "snd_pcm_close");
    pfn_snd_strerror psnd_strerror = (pfn_snd_strerror)dlsym(alsa, "snd_strerror");

    if (!psnd_pcm_open || !psnd_pcm_set_params || !psnd_pcm_writei || !psnd_pcm_close) {
        fprintf(stderr, "AUDIO_FAIL: missing ALSA symbols\n");
        dlclose(alsa);
        return 1;
    }

    const char *devs[] = {"default", "plughw:0,0", "hw:0,0", NULL};
    void *pcm = NULL;
    const char *opened = NULL;
    int err = -1;
    for (int i = 0; devs[i]; i++) {
        err = psnd_pcm_open(&pcm, devs[i], SND_PCM_STREAM_PLAYBACK, 0);
        if (err == 0) {
            opened = devs[i];
            break;
        }
    }
    if (!opened) {
        fprintf(stderr, "AUDIO_FAIL: snd_pcm_open failed: %s\n",
                psnd_strerror ? psnd_strerror(err) : "unknown");
        dlclose(alsa);
        return 1;
    }

    const unsigned int rate = 48000;
    err = psnd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE,
                              SND_PCM_ACCESS_RW_INTERLEAVED,
                              2, rate, 1, 100000);
    if (err < 0) {
        fprintf(stderr, "AUDIO_FAIL: snd_pcm_set_params(%s) failed: %s\n",
                opened, psnd_strerror ? psnd_strerror(err) : "unknown");
        psnd_pcm_close(pcm);
        dlclose(alsa);
        return 1;
    }

    /* 0.5s gentle two-note chime: 440 Hz (0.22s) + 660 Hz (0.28s) */
    const unsigned long total_frames = rate / 2;
    int16_t *buf = (int16_t *)malloc(total_frames * 2 * sizeof(int16_t));
    if (!buf) {
        psnd_pcm_close(pcm);
        dlclose(alsa);
        return 1;
    }
    for (unsigned long i = 0; i < total_frames; i++) {
        double t = (double)i / (double)rate;
        double freq = (i < (rate * 22) / 100) ? 440.0 : 660.0;
        double env = 1.0;
        if (i < 480) env = (double)i / 480.0;
        else if (i > total_frames - 2400) env = (double)(total_frames - i) / 2400.0;
        int16_t s = (int16_t)(sin(2.0 * 3.14159265358979323846 * freq * t) * 1200.0 * env);
        buf[i * 2] = s;
        buf[i * 2 + 1] = s;
    }

    unsigned long written = 0;
    int retries = 0;
    while (written < total_frames) {
        long n = psnd_pcm_writei(pcm, buf + written * 2, total_frames - written);
        if (n < 0) {
            if (retries < 5 && psnd_pcm_prepare && psnd_pcm_prepare(pcm) == 0) {
                retries++;
                continue;
            }
            fprintf(stderr, "AUDIO_FAIL: snd_pcm_writei failed: %s\n",
                    psnd_strerror ? psnd_strerror((int)n) : "unknown");
            free(buf);
            psnd_pcm_close(pcm);
            dlclose(alsa);
            return 1;
        }
        if (n == 0) {
            if (retries++ >= 5) {
                fprintf(stderr, "AUDIO_FAIL: snd_pcm_writei stalled\n");
                free(buf);
                psnd_pcm_close(pcm);
                dlclose(alsa);
                return 1;
            }
            continue;
        }
        retries = 0;
        written += (unsigned long)n;
    }

    if (psnd_pcm_drain) psnd_pcm_drain(pcm);
    psnd_pcm_close(pcm);
    free(buf);
    dlclose(alsa);
    printf("AUDIO_DEVICE=%s\n", opened);
    printf("AUDIO_RATE=%u\n", rate);
    return 0;
}

int main(int argc, char **argv)
{
    int do_gpu = 0, do_audio = 0, seconds = 3;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--gpu") == 0) do_gpu = 1;
        else if (strcmp(argv[i], "--audio") == 0) do_audio = 1;
        else if (strcmp(argv[i], "--all") == 0) { do_gpu = 1; do_audio = 1; }
        else if (strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) {
            seconds = atoi(argv[++i]);
        }
    }
    if (!do_gpu && !do_audio) {
        do_gpu = 1;
        do_audio = 1;
    }

    int rc = 0;
    if (do_audio && run_audio_test() != 0) rc |= 2;
    if (do_gpu && run_gpu_test(seconds) != 0) rc |= 1;
    return rc;
}
