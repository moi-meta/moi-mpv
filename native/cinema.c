// File playback with libmpv. The SDL thread owns the player and texture.
// A render worker composites video and subtitles into a pair of frame buffers.
#include "moi_playback.h"

static const MoiPlaybackHostV1 *host;
void moi_cinema_keys(void *handle);
bool moi_cinema_key_event(const SDL_Event *event);
#include <mpv/client.h>
#include <mpv/render.h>
#include <mpv/stream_cb.h>
#if defined(MOI_LINUX) || defined(MOI_MACOS)
#include "engine.h"
#endif

static mpv_handle *player;
static mpv_render_context *context;
static SDL_Thread *worker;
static SDL_Semaphore *wake;
static SDL_Mutex *lock;
static SDL_AtomicInt quit;
#ifndef MOI_PLUGIN_REDRAW_WAKE
static SDL_AtomicInt repaint;
#endif
static bool changed;
static char action[32];
static int key_mode;
static double radius;

static void set_radius(double value) { radius = value; }

#ifndef MOI_PLUGIN_REDRAW_WAKE
bool moi_cinema_redraw(void) {
    return SDL_SetAtomicInt(&repaint, 0) != 0;
}
#endif
static SDL_Texture *texture;
static char *filename;
static int status, width, height;

struct frame {
    int w, h;
    size_t stride;
    void *data;
};
static struct frame front, back;
static bool dirty;

// Restrict the custom protocol to the current selection. Android's scoped
// document URIs and desktop UTF-8 filenames both go through SDL.
static int64_t read_stream(void *file, char *bytes, uint64_t count) {
    size_t n = SDL_ReadIO(file, bytes, (size_t)count);
    return n || SDL_GetIOStatus(file) != SDL_IO_STATUS_ERROR ? (int64_t)n : -1;
}
static int64_t seek_stream(void *file, int64_t position) {
    return SDL_SeekIO(file, position, SDL_IO_SEEK_SET);
}
static int64_t size_stream(void *file) { return SDL_GetIOSize(file); }
static void close_stream(void *file) { SDL_CloseIO(file); }
static int open_stream(void *name, char *uri, mpv_stream_cb_info *info) {
    if (SDL_strcmp(uri, "moi://selection")) return MPV_ERROR_LOADING_FAILED;
    SDL_IOStream *file = SDL_IOFromFile(name, "rb");
    if (!file) return MPV_ERROR_LOADING_FAILED;
    info->cookie = file;
    info->read_fn = read_stream;
    info->close_fn = close_stream;
    if (SDL_GetIOSize(file) >= 0 && SDL_SeekIO(file, 0, SDL_IO_SEEK_SET) == 0) {
        info->size_fn = size_stream;
        info->seek_fn = seek_stream;
    }
    return 0;
}

static void request_frame(void *unused) {
    (void)unused;
    SDL_SignalSemaphore(wake);
}

static bool allocate_frame(int w, int h) {
    if (back.data && back.w == w && back.h == h) return true;
    SDL_aligned_free(back.data);
    back.w = w;
    back.h = h;
    back.stride = (w * 4 + 63) & ~63u;
    back.data = SDL_aligned_alloc(64, back.stride * h);
    return back.data != NULL;
}

// No blocking player API calls on this thread. mpv wakes us for new frames
// (including a paused seek). Keep the last published frame for UI repaints.
static int SDLCALL draw_frames(void *unused) {
    (void)unused;
    int last_w = 0, last_h = 0;
    for (;;) {
        SDL_WaitSemaphore(wake);
        if (SDL_GetAtomicInt(&quit)) return 0;
        uint64_t flags = mpv_render_context_update(context);
        SDL_LockMutex(lock);
        int w = width, h = height;
        SDL_UnlockMutex(lock);
        if (w <= 0 || h <= 0) continue;
        if (!(flags & MPV_RENDER_UPDATE_FRAME) && last_w == w && last_h == h) continue;
        double scale = SDL_min(1.0, SDL_min(1920.0 / w, 1080.0 / h));
        int size[] = { SDL_max(1, (int)(w * scale)), SDL_max(1, (int)(h * scale)) };
        if (!allocate_frame(size[0], size[1])) continue;
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_SW_SIZE, size},
            {MPV_RENDER_PARAM_SW_FORMAT, "bgr0"},
            {MPV_RENDER_PARAM_SW_STRIDE, &back.stride},
            {MPV_RENDER_PARAM_SW_POINTER, back.data},
            {MPV_RENDER_PARAM_INVALID, NULL}
        };
        if (mpv_render_context_render(context, params) < 0) continue;
        last_w = w; last_h = h;
        SDL_LockMutex(lock);
        struct frame old = front;
        front = back;
        back = old;
        dirty = true;
        SDL_UnlockMutex(lock);
#ifdef MOI_PLUGIN_REDRAW_WAKE
        moi_plugin_request_redraw();
#else
        SDL_SetAtomicInt(&repaint, 1);
#endif
    }
}

void moi_cinema_reset(void) {
    if (texture) SDL_DestroyTexture(texture);
    texture = NULL;
}
// Tessellate just the visible surface. Texture coordinates stay in picture
// space, including the soft inner pixel at the edge. Never draw outside it.
static bool rounded_frame(SDL_Renderer *renderer, const SDL_FRect *box, float gain) {
    enum { steps = 10, count = 4 * (steps + 1) };
    SDL_Vertex vertices[1 + count * 2];
    int indices[9 * count], n = 0;
    float scale = 1.0f;
    SDL_GetRenderScale(renderer, &scale, NULL);
    float r = (float)SDL_min(radius, 0.5 * SDL_min(box->w, box->h));
    float edge = SDL_min(r, 1.0f / SDL_max(0.01f, scale));
    SDL_FColor tint = { gain, gain, gain, 1 };
    vertices[0] = (SDL_Vertex){{ box->x + box->w / 2, box->y + box->h / 2 }, tint, {0.5f, 0.5f}};
    for (int i = 0; i < count; ++i) {
        int corner = i / (steps + 1);
        float cx = (corner == 0 || corner == 3) ? box->w - r : r;
        float cy = corner < 2 ? box->h - r : r;
        float angle = (corner + (i % (steps + 1)) / (float)steps) * 1.570796327f;
        float dx = SDL_cosf(angle), dy = SDL_sinf(angle);
        int a = 1 + 2 * i, b = 1 + 2 * ((i + 1) % count);
        for (int j = 0; j < 2; ++j) {
            float size = j ? r : r - edge;
            float x = SDL_clamp(cx + dx * size, 0.0f, box->w);
            float y = SDL_clamp(cy + dy * size, 0.0f, box->h);
            SDL_Vertex *v = &vertices[a + j];
            v->position = (SDL_FPoint){ box->x + x, box->y + y };
            v->tex_coord = (SDL_FPoint){ x / box->w, y / box->h };
            v->color = tint;
            if (j) v->color.a = 0;
        }
        int triangles[] = {0, a, b, a, a+1, b, b, a+1, b+1};
        SDL_memcpy(indices + n, triangles, sizeof(triangles));
        n += 9;
    }
    return SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND) &&
           SDL_RenderGeometry(renderer, texture, vertices, SDL_arraysize(vertices), indices, n);
}

int moi_cinema_display(SDL_Renderer *renderer, const SDL_FRect *rect) {
    if (!worker || rect->w <= 0 || rect->h <= 0) return 0;
    SDL_LockMutex(lock);
    if (front.data && (dirty || !texture)) {
        if (texture && (texture->w != front.w || texture->h != front.h)) moi_cinema_reset();
        if (!texture) texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888,
                                                 SDL_TEXTUREACCESS_STREAMING, front.w, front.h);
        if (texture) dirty = !SDL_UpdateTexture(texture, NULL, front.data, (int)front.stride);
    }
    SDL_UnlockMutex(lock);
    if (!texture) return 0;
    float gain = 1.0f;
#ifndef __ANDROID__
    gain = host->gain();
#endif
    if (radius > 0) return rounded_frame(renderer, rect, gain);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    SDL_SetTextureColorModFloat(texture, gain, gain, gain);
    return SDL_RenderTexture(renderer, texture, NULL, rect);
}

void moi_cinema_close(void) {
    moi_cinema_keys(NULL);
    key_mode = 0;
    *action = 0;
    changed = false;
    if (worker) {
        mpv_render_context_set_update_callback(context, NULL, NULL);
        SDL_SetAtomicInt(&quit, 1);
        SDL_SignalSemaphore(wake);
        SDL_WaitThread(worker, NULL);
        worker = NULL;
    }
    if (context) { mpv_render_context_free(context); context = NULL; }
    if (player) { mpv_terminate_destroy(player); player = NULL; }
    if (wake) { SDL_DestroySemaphore(wake); wake = NULL; }
    if (lock) { SDL_DestroyMutex(lock); lock = NULL; }
    moi_cinema_reset();
    SDL_aligned_free(front.data); SDL_aligned_free(back.data);
    SDL_zero(front); SDL_zero(back);
    SDL_free(filename); filename = NULL;
    width = height = 0;
    dirty = false;
    status = MOI_PLAYBACK_EMPTY;
}

static bool load(const char *path, bool asset) {
#ifdef _WIN32
    if (SDL_strncmp(path, "\\\\", 2) &&
        (!SDL_isalpha(path[0]) || path[1] != ':' || (path[2] != '\\' && path[2] != '/'))) return false;
#elif defined(__ANDROID__)
    if (!asset && *path != '/' && SDL_strncmp(path, "content://", 10)) return false;
    extern void moi_cinema_android_init(void);
    moi_cinema_android_init();
#else
    if (*path != '/' || !moi_mpv_open()) return false;
#endif
    filename = SDL_strdup(path);
    lock = SDL_CreateMutex();
    wake = SDL_CreateSemaphore(0);
    player = mpv_create();
    if (!filename || !lock || !wake || !player) return false;
#ifdef __ANDROID__
    extern void moi_cinema_android_fonts(mpv_handle *);
    moi_cinema_android_fonts(player);
#endif
    const char *options[][2] = {
        {"config", "no"},
        {"access-references", "no"}, {"sub-auto", "no"}, {"audio-file-auto", "no"},
        {"audio-display", "no"}, {"osd-level", "1"}, {"osd-bar-align-y", "0.36"},
        {"input-default-bindings", "yes"},
        {"input-builtin-bindings", "yes"}, {"volume-max", "100"}, {"keep-open", "yes"},
        {"vo", "libmpv"}, {"pause", "yes"}, {"idle", "yes"},
#ifdef _WIN32
        {"hwdec", "d3d11va-copy"},
#elif defined(__ANDROID__)
        {"hwdec", "mediacodec-copy"},
#elif defined(MOI_MACOS)
        {"ao", "coreaudio"}, {"hwdec", "videotoolbox-copy"},
#else
        // WSLg and PipeWire desktops expose PulseAudio. A bare ALSA device is the fallback.
        {"ao", "pulse,alsa"}, {"hwdec", "auto-copy"},
#endif
    };
    for (int i = 0; i < SDL_arraysize(options); ++i) {
        if (mpv_set_option_string(player, options[i][0], options[i][1]) < 0) {
            SDL_Log("moi: unsupported mpv option %s", options[i][0]);
            return false;
        }
    }
    // Script-free builds omit these options entirely. Keep scripts disabled where present.
    const char *scripts[][2] = {
        {"load-scripts", "no"}, {"ytdl", "no"}, {"osc", "no"}, {"load-stats-overlay", "yes"}
    };
    for (int i = 0; i < SDL_arraysize(scripts); ++i) {
        int result = mpv_set_option_string(player, scripts[i][0], scripts[i][1]);
        if (result < 0 && result != MPV_ERROR_OPTION_NOT_FOUND) return false;
    }
    if (mpv_initialize(player) < 0 ||
        mpv_stream_cb_add_ro(player, "moi", filename, open_stream) < 0) return false;
#ifdef MOI_SERVICE_PROBE
    char *version = mpv_get_property_string(player, "mpv-version");
    SDL_Log("moi: playback engine %s", version ? version : "unknown");
    mpv_free(version);
#endif
    const char *observe[] = {"volume", "mute", "speed", "pause"};
    for (int i = 0; i < SDL_arraysize(observe); i++)
        mpv_observe_property(player, i, observe[i], MPV_FORMAT_NONE);
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, MPV_RENDER_API_TYPE_SW},
        {MPV_RENDER_PARAM_INVALID, NULL}
    };
    if (mpv_render_context_create(&context, player, params) < 0) return false;
    SDL_SetAtomicInt(&quit, 0);
    worker = SDL_CreateThread(draw_frames, "moi-video", NULL);
    if (!worker) return false;
    mpv_render_context_set_update_callback(context, request_frame, NULL);
    const char *args[] = {"loadfile", "moi://selection", "replace", NULL};
    return mpv_command(player, args) >= 0;
}

static int flag(const char *key) {
    int value = 0;
    return mpv_get_property(player, key, MPV_FORMAT_FLAG, &value) >= 0 && value;
}
static int integer(const char *key) {
    int64_t value = -1;
    return mpv_get_property(player, key, MPV_FORMAT_INT64, &value) >= 0 ? (int)value : -1;
}
static double seconds(const char *key) {
    double value = 0;
    return mpv_get_property(player, key, MPV_FORMAT_DOUBLE, &value) >= 0 ? value : 0;
}
static void video_size(void) {
    int w = integer("dwidth"), h = integer("dheight");
    if (w <= 0 || h <= 0 || (w == width && h == height)) return;
    SDL_LockMutex(lock);
    width = w;
    height = h;
    SDL_UnlockMutex(lock);
    request_frame(NULL);
}
static void drain_events(void) {
    if (!player) return;
    for (;;) {
        mpv_event *ev = mpv_wait_event(player, 0);
        if (ev->event_id == MPV_EVENT_NONE) break;
        switch (ev->event_id) {
        case MPV_EVENT_CLIENT_MESSAGE: {
            mpv_event_client_message *msg = ev->data;
            if (msg->num_args == 2 && !SDL_strcmp(msg->args[0], "moi"))
                SDL_strlcpy(action, msg->args[1], sizeof(action));
            break;
        }
        case MPV_EVENT_PROPERTY_CHANGE: case MPV_EVENT_SEEK:
            changed = true;
            break;
        case MPV_EVENT_SHUTDOWN:
            SDL_strlcpy(action, "quit", sizeof(action));
            break;
        case MPV_EVENT_VIDEO_RECONFIG: video_size(); break;
        case MPV_EVENT_PLAYBACK_RESTART:
            changed = true;
            video_size();
            status = MOI_PLAYBACK_PAUSED;
            break;
        case MPV_EVENT_END_FILE:
            status = ((mpv_event_end_file *)ev->data)->reason == MPV_END_FILE_REASON_EOF
                ? MOI_PLAYBACK_ENDED : MOI_PLAYBACK_FAILED;
            break;
        default: break;
        }
    }
}
static int state(void) {
    drain_events();
    if (!player || status == MOI_PLAYBACK_LOADING || status == MOI_PLAYBACK_FAILED || status == MOI_PLAYBACK_ENDED) return status;
    if (flag("eof-reached")) return MOI_PLAYBACK_ENDED;
    return flag("pause") ? MOI_PLAYBACK_PAUSED : MOI_PLAYBACK_PLAYING;
}

static int select_track(const char *key, int64_t id) {
    if (id < 0) return mpv_set_property_string(player, key, "no") >= 0;
    return mpv_set_property(player, key, MPV_FORMAT_INT64, &id) >= 0;
}
double moi_cinema_command(int op, const char *path, double value) {
    if (op == MOI_PLAYBACK_STOP) { moi_cinema_close(); return 1; }
    if (op == MOI_PLAYBACK_LOAD) {
        if (!load(path, value != 0)) {
            moi_cinema_close();
            status = MOI_PLAYBACK_FAILED;
            return 0;
        }
        status = MOI_PLAYBACK_LOADING;
        return 1;
    }
    if (op == MOI_PLAYBACK_STATE) return state();
    if (!player) return 0;
    switch (op) {
    case MOI_PLAYBACK_PLAY: case MOI_PLAYBACK_PAUSE: {
        int pause = op == MOI_PLAYBACK_PAUSE;
        return mpv_set_property(player, "pause", MPV_FORMAT_FLAG, &pause) >= 0;
    }
    case MOI_PLAYBACK_SEEK: return mpv_set_property(player, "time-pos", MPV_FORMAT_DOUBLE, &value) >= 0;
    case MOI_PLAYBACK_VOLUME:
        mpv_set_property_string(player, "mute", "no");
        value *= 100;
        return mpv_set_property(player, "volume", MPV_FORMAT_DOUBLE, &value) >= 0;
    case MOI_PLAYBACK_RATE: return mpv_set_property(player, "speed", MPV_FORMAT_DOUBLE, &value) >= 0;
    case MOI_PLAYBACK_POSITION: return seconds("time-pos");
    case MOI_PLAYBACK_DURATION: return seconds("duration");
    case MOI_PLAYBACK_WIDTH: return width;
    case MOI_PLAYBACK_HEIGHT: return height;
    case 19: return seconds("volume") / 100;
    case 20: return seconds("speed");
    case 21: return flag("mute");
    case 22: return mpv_set_property_string(player, "mute", value ? "yes" : "no") >= 0;
    case 13: return integer("aid");
    case 14: return flag("sub-visibility") ? integer("sid") : -1;
    case 15: return select_track("aid", (int64_t)value);
    case 16:
        if (value >= 0) mpv_set_property_string(player, "sub-visibility", "yes");
        return select_track("sid", (int64_t)value);
    case 17: {
        const char *args[] = {"sub-add", path, "select", "External file", NULL};
        if (SDL_strncmp(path, "file:///", 8) || mpv_command(player, args) < 0) return 0;
        return mpv_set_property_string(player, "sub-visibility", "yes") >= 0;
    }
    default: return 0;
    }
}

static const char *track_info(int audio, int index, int *id) {
    static char name[1024];
    if (!player || index < 0) return NULL;
    int count = integer("track-list/count");
    for (int i = 0; i < count; ++i) {
        char key[64];
        SDL_snprintf(key, sizeof(key), "track-list/%d/type", i);
        char *type = mpv_get_property_string(player, key);
        bool match = type && !SDL_strcmp(type, audio ? "audio" : "sub");
        mpv_free(type);
        if (!match || index-- > 0) continue;
        SDL_snprintf(key, sizeof(key), "track-list/%d/id", i);
        *id = integer(key);
        SDL_snprintf(key, sizeof(key), "track-list/%d/title", i);
        char *title = mpv_get_property_string(player, key);
        SDL_snprintf(key, sizeof(key), "track-list/%d/lang", i);
        char *lang = mpv_get_property_string(player, key);
        const char *label = lang;
        if (lang && (!SDL_strcasecmp(lang, "eng") || !SDL_strcasecmp(lang, "en"))) label = "English";
        if (lang && (!SDL_strcasecmp(lang, "per") || !SDL_strcasecmp(lang, "fas") ||
                     !SDL_strcasecmp(lang, "fa"))) label = "Persian";
        if (lang && (!SDL_strcasecmp(lang, "fra") || !SDL_strcasecmp(lang, "fre") ||
                     !SDL_strcasecmp(lang, "fr"))) label = "French";
        if (label && *label && title && *title && SDL_strcasecmp(label, title))
            SDL_snprintf(name, sizeof(name), "%s - %s", label, title);
        else SDL_utf8strlcpy(name, label && *label ? label : title && *title ? title : "Track", sizeof(name));
        mpv_free(title); mpv_free(lang);
        return name;
    }
    return NULL;
}

// The Scheme caller owns both buffers for the duration of a worker job.
static int document(int mode, const char *path, Uint8 *data, int capacity) {
    if (!path || !data || capacity < 1 || capacity > 4 * 1024 * 1024) return -1;
    SDL_IOStream *file = SDL_IOFromFile(path, mode == 1 ? "wb" : "rb");
    if (!file) return -1;
    int result = -1;
    if (mode == 1) {
        if (SDL_WriteIO(file, data, capacity) == capacity) result = capacity;
    } else if (mode == 2 && capacity == 16) {
        // OpenSubtitles hash, including the full 64-bit length for large MKVs.
        Sint64 size = SDL_GetIOSize(file);
        Uint64 sum = (Uint64)size;
        Uint64 block[8192];
        for (int i = 0; i < 2; i++) {
            if (size < 131072 || (i && SDL_SeekIO(file, size - 65536, SDL_IO_SEEK_SET) < 0) ||
                SDL_ReadIO(file, block, sizeof(block)) != sizeof(block)) goto done;
            for (int j = 0; j < 8192; j++) sum += SDL_Swap64LE(block[j]);
        }
        char hash[17];
        SDL_snprintf(hash, sizeof(hash), "%016" SDL_PRIx64, sum);
        SDL_memcpy(data, hash, 16);
        result = 16;
    } else if (mode == 0) {
        int n = (int)SDL_ReadIO(file, data, capacity);
        Uint8 more;
        if (!SDL_ReadIO(file, &more, 1) && SDL_GetIOStatus(file) == SDL_IO_STATUS_EOF) result = n;
    }
done:
    return SDL_CloseIO(file) ? result : -1;
}

static void enable_keys(int enabled) {
    if (enabled != key_mode) *action = 0;
    key_mode = enabled;
    moi_cinema_keys(enabled == 1 ? player : NULL);
}
static bool handle_input(const SDL_Event *event) {
    if (key_mode != 2) return moi_cinema_key_event(event);
    if (!player || event->type != SDL_EVENT_KEY_DOWN || event->key.key != SDLK_F ||
        event->key.repeat || (event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
        return false;
    SDL_Window *window = SDL_GetWindowFromID(event->key.windowID);
    if (!window || SDL_TextInputActive(window)) return false;
    SDL_strlcpy(action, "fullscreen", sizeof(action));
    return true;
}
static const char *poll_action(void) {
    static char result[sizeof(action)];
    if (key_mode != 2) drain_events();
    if (*action) {
        SDL_strlcpy(result, action, sizeof(result));
        *action = 0;
        return result;
    }
    if (key_mode == 2 || !changed) return NULL;
    changed = false;
    return "sync";
}
static void start(SDL_Window *window) {
    (void)window;
    host = moi_provider_find("moi.playback.host", 1, sizeof(*host));
    if (!host) return;
    moi_plugin_bind("moi_cinema_picker", (void *)host->pick);
    moi_plugin_bind("moi_cinema_copy", (void *)SDL_memcpy);
    moi_plugin_bind("moi_cinema_window", (void *)host->window);
    moi_plugin_bind("moi_cinema_extension", (void *)host->extension);
    if (host->resolve) moi_plugin_bind("moi_cinema_resolve", (void *)host->resolve);
#ifdef MOI_SERVICE_PROBE
    extern int moi_cinema_test_key(const char *, int, int);
    moi_plugin_bind("moi_cinema_test_key", (void *)moi_cinema_test_key);
#endif
    moi_plugin_bind("moi_cinema_keys", (void *)enable_keys);
    moi_plugin_bind("moi_cinema_radius", (void *)set_radius);
    moi_plugin_bind("moi_cinema_action", (void *)poll_action);
    moi_plugin_bind("moi_cinema_document", (void *)document);
    moi_plugin_bind("moi_cinema_track", (void *)track_info);
}

static const MoiPlaybackV1 backend = { moi_cinema_command, moi_cinema_display, moi_cinema_close };
static const MoiProvider providers[] = { MOI_PROVIDER("moi.playback", 1, backend) };
const MoiPluginV2 moi_moi_mpv_plugin = {
    .init = start, .event = handle_input,
#ifndef MOI_PLUGIN_REDRAW_WAKE
    .redraw = moi_cinema_redraw,
#endif
    .reset = moi_cinema_reset, .providers = providers, .provider_count = SDL_arraysize(providers)
};
