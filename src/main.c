/* bomberman-recomp: the recompiled w_bombermen module, on SDL3.
 *
 *   bomberman [data-dir]                      play
 *   bomberman [data-dir] --headless SECONDS   no window, no sound: run, print a
 *                                             report, write shot_NN.ppm a second
 *             [--script "T:BUTTONS,..."]      press BUTTONS (START+CROSS...) at
 *                                             T seconds, for a tenth of a second
 *             [--seconds N]                   quit a windowed run after N seconds
 *
 * data-dir holds disc/ (the extracted ISO) and boot.img (BOOT.BIN relocated to
 * BASE), both written by setup.sh; saves go to data-dir/ms/. Without one it is
 * "data" beside the working directory or the executable; on Android, data/
 * packed into the APK and unpacked to internal storage on first start.
 *
 * Keys: arrows, Z cross, X circle, A square, S triangle, Q/W L/R, Enter start,
 * Backspace select, F11 or Alt+Enter fullscreen, Esc quit. Any SDL gamepad
 * works; on a touch screen an overlay appears at the first touch. */

#include <psprecomp/cpu.h>
#include <psprecomp/dispatch.h>
#include <psprecomp/hle.h>
#include <psprecomp/mem.h>
#include <psprecomp/module.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void psp_recomp_register(void);   /* generated: gen/bomberman_register.c */
const psp_atrac_codec *bomberman_atrac_codec(void);   /* src/atrac_codec.cpp */

/* setup.sh relocates and emits at this base; keep the two in step. */
#define BASE        0x08804000u
#define ENTRY       0x00000128u   /* e_entry of BOOT.BIN */
#define MODULE_INFO 0x0013A154u   /* .rodata.sceModuleInfo; $gp is at +32 */

#define W 480
#define H 272

/* PSP button bits (SceCtrlData.Buttons). */
enum {
    B_SELECT = 0x0001, B_START = 0x0008,
    B_UP = 0x0010, B_RIGHT = 0x0020, B_DOWN = 0x0040, B_LEFT = 0x0080,
    B_L = 0x0100, B_R = 0x0200,
    B_TRIANGLE = 0x1000, B_CIRCLE = 0x2000, B_CROSS = 0x4000, B_SQUARE = 0x8000
};

static const struct { const char *name; uint32_t bit; } NAMES[] = {
    { "SELECT", B_SELECT }, { "START", B_START }, { "UP", B_UP }, { "RIGHT", B_RIGHT },
    { "DOWN", B_DOWN }, { "LEFT", B_LEFT }, { "L", B_L }, { "R", B_R },
    { "TRIANGLE", B_TRIANGLE }, { "CIRCLE", B_CIRCLE }, { "CROSS", B_CROSS }, { "SQUARE", B_SQUARE },
};

/* ---- loading ---------------------------------------------------------------- */

static int load(const char *data, psp_module *m) {
    char path[1024];
    snprintf(path, sizeof path, "%s/boot.img", data);
    size_t n = 0;
    void *img = SDL_LoadFile(path, &n);
    if (!img) {
        SDL_Log("cannot open %s -- run setup.sh and copy data/ there", path);
        return -1;
    }
    if (psp_mem_init() != 0 || psp_mem_write_block(BASE, img, (uint32_t)n) != 0) {
        SDL_Log("cannot place %s at 0x%08X", path, BASE);
        SDL_free(img);
        return -1;
    }
    SDL_free(img);
    psp_cpu_reset();
    psp_hle_init();
    psp_atrac_set_codec(bomberman_atrac_codec());
    psp_io_set_root(data);
    psp_recomp_register();
    /* Bring-up: BOMBERMAN_WATCH=0x... names every function that writes it. */
    if (SDL_getenv("BOMBERMAN_WATCH")) psp_mem_watch_write((uint32_t)SDL_strtoul(SDL_getenv("BOMBERMAN_WATCH"), NULL, 0));
    /* No ctors: module_start's thread runs .init, which runs .ctors itself. */
    *m = (psp_module){
        .base = BASE, .image_end = BASE + (uint32_t)n,
        .entry = BASE + ENTRY, .gp = psp_read32(BASE + MODULE_INFO + 32),
    };
    return 0;
}

#ifdef SDL_PLATFORM_ANDROID
/* The APK carries data/ as assets (android/app/build.gradle). The game reads
 * files with fopen, which cannot see assets, so on first start -- or when the
 * APK's file list changed -- they are copied to internal storage. files.txt
 * is written last, so an interrupted copy is redone. */
static int android_unpack(const char *dir) {
    size_t n = 0;
    char *list = SDL_LoadFile("files.txt", &n);
    if (!list) return -1;
    char path[1024];
    snprintf(path, sizeof path, "%s/files.txt", dir);
    size_t have_n = 0;
    char *have = SDL_LoadFile(path, &have_n);
    const int same = have && have_n == n && !memcmp(have, list, n);
    SDL_free(have);
    if (same) { SDL_free(list); return 0; }
    SDL_Log("unpacking game data to %s", dir);
    int ok = 1;
    for (char *line = list, *next; ok && line < list + n && *line; line = next) {
        next = line + strcspn(line, "\n");
        if (*next) *next++ = '\0';
        if (!*line) continue;
        snprintf(path, sizeof path, "%s/%s", dir, line);
        char *slash = strrchr(path, '/');
        *slash = '\0';
        SDL_CreateDirectory(path);
        *slash = '/';
        size_t len = 0;
        void *data = SDL_LoadFile(line, &len);
        ok = data && SDL_SaveFile(path, data, len);
        if (!ok) SDL_Log("cannot unpack %s: %s", line, SDL_GetError());
        SDL_free(data);
    }
    SDL_free(list);
    if (!ok) return -1;
    list = SDL_LoadFile("files.txt", &n);
    snprintf(path, sizeof path, "%s/files.txt", dir);
    SDL_SaveFile(path, list, n);
    SDL_free(list);
    return 0;
}
#endif

static const char *find_data(int argc, char **argv) {
    static char buf[1024];
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-') return argv[i];
        if (!strcmp(argv[i], "--headless") || !strcmp(argv[i], "--script") || !strcmp(argv[i], "--seconds")) i++;
    }
#ifdef SDL_PLATFORM_ANDROID
    const char *in = SDL_GetAndroidInternalStoragePath();
    snprintf(buf, sizeof buf, "%s/data", in ? in : ".");
    android_unpack(buf);
    return buf;
#else
    if (SDL_GetPathInfo("data/boot.img", NULL)) return "data";
    snprintf(buf, sizeof buf, "%sdata", SDL_GetBasePath() ? SDL_GetBasePath() : "");
    return buf;
#endif
}

/* ---- audio ------------------------------------------------------------------ */

/* One stream per PSP channel; SDL mixes them. The guest paces its own output
 * against the host clock, so a queue that grows past a quarter second means
 * the device stalled, and the backlog is dropped rather than heard late. */
static SDL_AudioStream *g_stream[8];

static uint64_t g_audible[8];   /* per channel: blocks with any nonzero sample */

static void audio_sink(int ch, const int16_t *stereo, uint32_t frames) {
    if (ch < 0 || ch >= 8) return;
    for (uint32_t i = 0; i < frames * 2; i++) if (stereo[i]) { g_audible[ch]++; break; }
    if (!g_stream[ch]) return;
    if (SDL_GetAudioStreamQueued(g_stream[ch]) > 44100 * 4 / 4) SDL_ClearAudioStream(g_stream[ch]);
    SDL_PutAudioStreamData(g_stream[ch], stereo, (int)(frames * 4));
}

static void audio_open(void) {
    const SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, 44100 };
    SDL_AudioDeviceID dev = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    if (!dev) { SDL_Log("no audio: %s", SDL_GetError()); return; }
    for (int i = 0; i < 8; i++) {
        g_stream[i] = SDL_CreateAudioStream(&spec, &spec);
        if (g_stream[i]) SDL_BindAudioStream(dev, g_stream[i]);
    }
    psp_audio_set_sink(audio_sink);
}

/* ---- input ------------------------------------------------------------------ */

typedef struct { float x, y, r; uint32_t bit; const char *label; } touch_button;

static SDL_Gamepad *g_pad;
static int g_touch_seen;
static struct { SDL_FingerID id; float x, y; int down; } g_finger[10];

/* The overlay, in window pixels: d-pad on the left, face buttons on the right,
 * shoulders on top, start/select at the bottom -- around the letterboxed
 * picture on a wide phone screen. */
static int overlay(int w, int h, touch_button *out) {
    const float u = (float)(w < h ? w : h);
    const float lx = w * 0.12f, rx = w * 0.88f, cy = h * 0.62f, d = u * 0.12f, r = u * 0.07f;
    const touch_button b[] = {
        { lx, cy - d, r, B_UP, "^" }, { lx, cy + d, r, B_DOWN, "v" },
        { lx - d, cy, r, B_LEFT, "<" }, { lx + d, cy, r, B_RIGHT, ">" },
        { rx, cy - d, r, B_TRIANGLE, "/\\" }, { rx, cy + d, r, B_CROSS, "X" },
        { rx - d, cy, r, B_SQUARE, "[]" }, { rx + d, cy, r, B_CIRCLE, "O" },
        { w * 0.07f, h * 0.12f, r, B_L, "L" }, { w * 0.93f, h * 0.12f, r, B_R, "R" },
        { w * 0.40f, h * 0.93f, r * 0.7f, B_SELECT, "SEL" }, { w * 0.60f, h * 0.93f, r * 0.7f, B_START, "START" },
    };
    memcpy(out, b, sizeof b);
    return (int)(sizeof b / sizeof b[0]);
}

static uint32_t touch_buttons(int w, int h) {
    touch_button b[16];
    const int n = overlay(w, h, b);
    uint32_t bits = 0;
    for (int f = 0; f < 10; f++) {
        if (!g_finger[f].down) continue;
        const float fx = g_finger[f].x * w, fy = g_finger[f].y * h;
        for (int i = 0; i < n; i++) {
            const float dx = fx - b[i].x, dy = fy - b[i].y, hit = b[i].r * 1.25f;
            if (dx * dx + dy * dy < hit * hit) bits |= b[i].bit;
        }
    }
    return bits;
}

static void finger(const SDL_TouchFingerEvent *e, int down) {
    int slot = -1;
    for (int f = 0; f < 10; f++)
        if (g_finger[f].down && g_finger[f].id == e->fingerID) slot = f;
    if (slot < 0 && down)
        for (int f = 0; f < 10 && slot < 0; f++) if (!g_finger[f].down) slot = f;
    if (slot < 0) return;
    g_finger[slot].id = e->fingerID;
    g_finger[slot].x = e->x;
    g_finger[slot].y = e->y;
    g_finger[slot].down = down;
    g_touch_seen = 1;
}

static uint32_t keyboard(void) {
    static const struct { SDL_Scancode k; uint32_t bit; } K[] = {
        { SDL_SCANCODE_UP, B_UP }, { SDL_SCANCODE_RIGHT, B_RIGHT },
        { SDL_SCANCODE_DOWN, B_DOWN }, { SDL_SCANCODE_LEFT, B_LEFT },
        { SDL_SCANCODE_Z, B_CROSS }, { SDL_SCANCODE_X, B_CIRCLE },
        { SDL_SCANCODE_A, B_SQUARE }, { SDL_SCANCODE_S, B_TRIANGLE },
        { SDL_SCANCODE_Q, B_L }, { SDL_SCANCODE_W, B_R },
        { SDL_SCANCODE_RETURN, B_START }, { SDL_SCANCODE_BACKSPACE, B_SELECT },
    };
    const bool *ks = SDL_GetKeyboardState(NULL);
    uint32_t b = 0;
    for (size_t i = 0; i < sizeof K / sizeof K[0]; i++) if (ks[K[i].k]) b |= K[i].bit;
    return b;
}

static uint32_t gamepad(uint8_t *ax, uint8_t *ay) {
    static const struct { SDL_GamepadButton g; uint32_t bit; } P[] = {
        { SDL_GAMEPAD_BUTTON_DPAD_UP, B_UP }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, B_RIGHT },
        { SDL_GAMEPAD_BUTTON_DPAD_DOWN, B_DOWN }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, B_LEFT },
        { SDL_GAMEPAD_BUTTON_SOUTH, B_CROSS }, { SDL_GAMEPAD_BUTTON_EAST, B_CIRCLE },
        { SDL_GAMEPAD_BUTTON_WEST, B_SQUARE }, { SDL_GAMEPAD_BUTTON_NORTH, B_TRIANGLE },
        { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, B_L }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, B_R },
        { SDL_GAMEPAD_BUTTON_START, B_START }, { SDL_GAMEPAD_BUTTON_BACK, B_SELECT },
    };
    if (!g_pad) return 0;
    uint32_t b = 0;
    for (size_t i = 0; i < sizeof P / sizeof P[0]; i++) if (SDL_GetGamepadButton(g_pad, P[i].g)) b |= P[i].bit;
    if (SDL_GetGamepadAxis(g_pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16000) b |= B_L;
    if (SDL_GetGamepadAxis(g_pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000) b |= B_R;
    /* The PSP stick is 0..255 with 128 at rest and y growing downwards, as SDL's. */
    const int x = SDL_GetGamepadAxis(g_pad, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(g_pad, SDL_GAMEPAD_AXIS_LEFTY);
    if (x * x + y * y > 8000 * 8000) { *ax = (uint8_t)((x + 32768) >> 8); *ay = (uint8_t)((y + 32768) >> 8); }
    /* Bomberman moves on the d-pad only, so the stick drives it too. */
    if (x < -16000) b |= B_LEFT;
    if (x > 16000) b |= B_RIGHT;
    if (y < -16000) b |= B_UP;
    if (y > 16000) b |= B_DOWN;
    return b;
}

/* "T:BUTTONS,..." -- each press lasts a tenth of a second. */
static uint32_t scripted(const char *script, double t) {
    uint32_t b = 0;
    for (const char *p = script; p && *p;) {
        char *end;
        const double at = strtod(p, &end);
        if (end == p || *end != ':') break;
        p = end + 1;
        const size_t len = strcspn(p, ",");
        if (t >= at && t < at + 0.1)
            for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0]; i++) {
                const char *hit = strstr(p, NAMES[i].name);
                if (hit && hit < p + len && (hit == p || hit[-1] == '+' || hit[-1] == ':') &&
                    (hit[strlen(NAMES[i].name)] == '+' || hit + strlen(NAMES[i].name) == p + len))
                    b |= NAMES[i].bit;
            }
        p += len;
        if (*p == ',') p++;
    }
    return b;
}

/* ---- drawing ---------------------------------------------------------------- */

static void draw_overlay(SDL_Renderer *ren, int w, int h, uint32_t held) {
    touch_button b[16];
    const int n = overlay(w, h, b);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < n; i++) {
        const SDL_FRect r = { b[i].x - b[i].r, b[i].y - b[i].r, 2 * b[i].r, 2 * b[i].r };
        SDL_SetRenderDrawColor(ren, 255, 255, 255, (held & b[i].bit) ? 120 : 48);
        SDL_RenderFillRect(ren, &r);
        SDL_SetRenderDrawColor(ren, 255, 255, 255, 200);
        SDL_RenderDebugText(ren, b[i].x - 4.0f * (float)strlen(b[i].label), b[i].y - 4, b[i].label);
    }
}

/* ---- the loop --------------------------------------------------------------- */

static void report(void) {
    printf("\nvblanks %llu, GE commands %llu, threads %llu/%llu started, "
           "unimplemented calls %llu, bad accesses %llu, audio blocks %llu\n",
           (unsigned long long)psp_display_vblanks(), (unsigned long long)psp_ge_command_count(),
           (unsigned long long)psp_threadman_started(), (unsigned long long)psp_threadman_created(),
           (unsigned long long)psp_hle_unimplemented_calls(), (unsigned long long)psp_mem_bad_access,
           (unsigned long long)psp_audio_blocks());
    printf("audible blocks per channel:");
    for (int i = 0; i < 8; i++) printf(" %llu", (unsigned long long)g_audible[i]);
    printf("\n");
    psp_hle_dump_counts(stdout, 25);
    psp_ge_dump_stats(stdout);
    fflush(stdout);
}

int main(int argc, char **argv) {
    double headless = 0, seconds = 0;
    const char *script = NULL;
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], "--headless")) headless = atof(argv[i + 1]);
        if (!strcmp(argv[i], "--script")) script = argv[i + 1];
        if (!strcmp(argv[i], "--seconds")) seconds = atof(argv[i + 1]);
    }
    const char *data = find_data(argc, argv);

    SDL_SetHint(SDL_HINT_APP_NAME, "Bomberman");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    if (!SDL_Init(headless ? 0 : SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    psp_module m;
    if (load(data, &m) != 0) {
        if (!headless) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bomberman",
            "Game data not found. Run setup.sh with your disc image, and copy its data/ "
            "folder next to the game (on Android: Android/data/<app>/files/data).", NULL);
        return 1;
    }

    SDL_Window *win = NULL;
    SDL_Renderer *ren = NULL;
    SDL_Texture *tex = NULL;
    if (!headless) {
        if (!SDL_CreateWindowAndRenderer("Bomberman", W * 2, H * 2,
                                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &win, &ren)) {
            SDL_Log("window: %s", SDL_GetError());
            return 1;
        }
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, W, H);
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
        SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
        SDL_SetRenderVSync(ren, 0);   /* presenting must not hold the CPU baton for a frame */
#ifdef SDL_PLATFORM_ANDROID
        SDL_SetWindowFullscreen(win, true);
#endif
        audio_open();
        psp_display_set_pacing(1);
    }

    if (headless) psp_audio_set_sink(audio_sink);   /* measured, not played */
    printf("w_bombermen at 0x%08X, %u functions, data %s\n", BASE, psp_dispatch_count(), data);
    psp_module_start(&m);

    static uint32_t px[W * H];
    const Uint64 t0 = SDL_GetTicksNS();
    Uint64 next_frame = t0;
    int shot = -1, running = 1;
    while (running && !psp_exit_requested()) {
        psp_threadman_yield();
        const Uint64 now = SDL_GetTicksNS();
        if (now < next_frame) continue;
        next_frame = now + SDL_NS_PER_SECOND / 60;
        const double t = (double)(now - t0) / SDL_NS_PER_SECOND;

        uint8_t ax = 128, ay = 128;
        uint32_t held = scripted(script, t);
        if (headless) {
            if (t >= headless) break;
            if ((int)t != shot) {
                char name[32];
                shot = (int)t;
                snprintf(name, sizeof name, "shot_%02d.ppm", shot);
                psp_display_capture(name);
            }
            psp_ctrl_set(held, ax, ay);
            continue;
        }

        if (seconds > 0 && t >= seconds) {   /* what the window shows, for checking */
            SDL_Surface *shot = SDL_RenderReadPixels(ren, NULL);
            if (shot) { SDL_SaveBMP(shot, "window.bmp"); SDL_DestroySurface(shot); }
            break;
        }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_EVENT_QUIT: running = 0; break;
            case SDL_EVENT_GAMEPAD_ADDED: if (!g_pad) g_pad = SDL_OpenGamepad(e.gdevice.which); break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                if (g_pad && SDL_GetGamepadID(g_pad) == e.gdevice.which) { SDL_CloseGamepad(g_pad); g_pad = NULL; }
                break;
            case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: finger(&e.tfinger, 1); break;
            case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: finger(&e.tfinger, 0); break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.key == SDLK_ESCAPE) running = 0;
                if (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT)))
                    SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
                if (e.key.key == SDLK_F12) psp_display_capture("screenshot.ppm");
                break;
            default: break;
            }
        }
        int w, h;
        SDL_GetCurrentRenderOutputSize(ren, &w, &h);
        held |= keyboard() | gamepad(&ax, &ay);
        if (g_touch_seen) held |= touch_buttons(w, h);
        if (SDL_GetModState() & SDL_KMOD_ALT) held &= ~B_START;   /* Alt+Enter is fullscreen */
        psp_ctrl_set(held, ax, ay);

        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        if (psp_display_read(px) == 0) {
            SDL_UpdateTexture(tex, NULL, px, W * 4);
            float s = (float)w / W < (float)h / H ? (float)w / W : (float)h / H;
            const SDL_FRect dst = { (w - W * s) / 2, (h - H * s) / 2, W * s, H * s };
            SDL_RenderTexture(ren, tex, NULL, &dst);
        }
        if (g_touch_seen) draw_overlay(ren, w, h, held);
        SDL_RenderPresent(ren);
    }

    report();
    printf("%.1f guest frames a second\n",
           (double)psp_display_vblanks() * SDL_NS_PER_SECOND / (double)(SDL_GetTicksNS() - t0));
    fflush(stdout);
    _Exit(0);   /* guest threads are still live; ThreadMan reset would refuse */
}
