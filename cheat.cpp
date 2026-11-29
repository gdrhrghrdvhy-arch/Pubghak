#include "shadowhook.h"

// ... все остальные include из прошлого cheat.cpp ...

static EGLBoolean (*orig_swap)(EGLDisplay, EGLSurface) = nullptr;
static void* g_stub = nullptr;

static EGLBoolean hooked_swap(EGLDisplay d, EGLSurface s) {
    esp_tick();
    draw_menu();
    return orig_swap(d, s);
}

extern "C" void cheat_init(const char* ue4_path) {
    // база libUE4
    g_ue4_base = (uint64_t)dlopen(ue4_path, RTLD_NOW | RTLD_NOLOAD);
    if (!g_ue4_base) {
        FILE* f = fopen("/proc/self/maps", "r");
        if (f) {
            char line[512];
            while (fgets(line, sizeof(line), f)) {
                if (strstr(line, "libUE4.so")) { g_ue4_base = strtoull(line, NULL, 16); break; }
            }
            fclose(f);
        }
    }
    LOGI("cheat init, libUE4 base = %p", (void*)g_ue4_base);

    // инициализация ShadowHook
    shadowhook_init(SHADOWHOOK_MODE_SHARED, false);

    // хук eglSwapBuffers
    void* sym = shadowhook_dlsym(SHADOWHOOK_DLOPEN_MODE_NORMAL, "libEGL.so", "eglSwapBuffers");
    if (!sym) { LOGE("eglSwapBuffers not found"); return; }

    g_stub = shadowhook_hook_sym_addr(sym, (void*)hooked_swap, (void**)&orig_swap);
    if (g_stub) LOGI("eglSwapBuffers hooked via ShadowHook");
    else LOGE("hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
}
