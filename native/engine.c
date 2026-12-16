#if defined(MOI_LINUX) || defined(MOI_MACOS)
#define _GNU_SOURCE
#define MOI_MPV_LOADER
#include <dlfcn.h>
#include "moi_plugin.h"
#include "engine.h"

#define DEFINE(name) __typeof__(&name) moi_##name;
MOI_MPV_FUNCTIONS(DEFINE)
#undef DEFINE

// Called on the SDL thread. Keep one handle for the life of the application,
// just like a linked library. Individual players can be torn down and reopened.
bool moi_mpv_open(void) {
    static void *engine;
    if (engine) return true;
#ifdef MOI_MACOS
    // Release bundles use Frameworks. The development launcher uses a local lib directory.
    void *lib = dlopen("@executable_path/../Frameworks/libmpv.dylib", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("@executable_path/lib/libmpv.dylib", RTLD_NOW | RTLD_LOCAL);
#else
    const char *base = SDL_GetBasePath();
    char *path = NULL;
    if (!base || SDL_asprintf(&path, "%slib/libmpv.so.2", base) < 0) return false;
    int flags = RTLD_NOW | RTLD_LOCAL;
#ifdef RTLD_DEEPBIND
    flags |= RTLD_DEEPBIND;
#endif
    void *lib = dlopen(path, flags);
    SDL_free(path);
#endif
    if (!lib) {
        SDL_Log("moi: cannot load libmpv: %s", dlerror());
        return false;
    }
#define RESOLVE(name) if (!(moi_##name = dlsym(lib, #name))) goto missing;
    MOI_MPV_FUNCTIONS(RESOLVE)
#undef RESOLVE
    engine = lib;
    return true;
missing:
    SDL_Log("moi: missing libmpv function: %s", dlerror());
    dlclose(lib);
    return false;
}
#endif
