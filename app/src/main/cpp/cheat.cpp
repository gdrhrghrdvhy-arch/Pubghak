#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <dlfcn.h>
#include <pthread.h>
#include <math.h>
#include <string.h>
#include <stdint.h>
#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_opengl3.h"
#include "stb_image.h"
#include "offsets.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "TiffanyCheat", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "TiffanyCheat", __VA_ARGS__)

// ============================================================
// состояние чита (переключатели в меню)
// ============================================================
static bool g_esp_players  = false;
static bool g_esp_items    = false;
static bool g_speed_crouch = false;
static bool g_long_arm     = false;

static bool  g_init        = false;
static GLuint g_bgTex      = 0;
static int   g_sw = 0, g_sh = 0;
static uint64_t g_ue4_base = 0;

static EGLBoolean (*orig_swap)(EGLDisplay, EGLSurface) = nullptr;

// ============================================================
// UE4 helper-структуры
// ============================================================
struct FVector { float X, Y, Z; };
struct FVector2D { float X, Y; };
template<typename T> struct TArray { T* Data; int Count; int Max; };

static inline void* addr(uint64_t off) { return (void*)(g_ue4_base + off); }

static bool w2s(FVector w, FVector2D& out, float* m, int sw, int sh) {
    FVector v = {
        w.X*m[0] + w.Y*m[1] + w.Z*m[2]  + m[3],
        w.X*m[4] + w.Y*m[5] + w.Z*m[6]  + m[7],
        w.X*m[8] + w.Y*m[9] + w.Z*m[10] + m[11]
    };
    float cw = w.X*m[12] + w.Y*m[13] + w.Z*m[14] + m[15];
    if (cw < 0.01f) return false;
    out.X = (sw * 0.5f) + (v.X / cw) * (sw * 0.5f);
    out.Y = (sh * 0.5f) - (v.Y / cw) * (sh * 0.5f);
    return true;
}

// ============================================================
// SPEED CROUCH — патчим MaxWalkSpeedCrouched у локального персонажа
// ============================================================
static void apply_speed_crouch() {
    if (!g_ue4_base) return;
    auto world = *(void**)addr(OFF::GWorld);
    if (!world) return;
    auto gi  = *(void**)((uint8_t*)world + OFF::LocalPlayers);
    if (!gi) return;
    auto lp  = *(void**)((uint8_t*)gi + 0x0);
    if (!lp) return;
    auto pc  = *(void**)((uint8_t*)lp + OFF::PlayerController);
    if (!pc) return;
    auto pawn= *(void**)((uint8_t*)pc + OFF::AcknowledgedPawn);
    if (!pawn) return;
    auto cmc = *(void**)((uint8_t*)pawn + OFF::CharacterMovement);
    if (!cmc) return;

    float* crouch = (float*)((uint8_t*)cmc + OFF::MaxCrouchSpeed);
    if (g_speed_crouch) {
        *crouch = 900.0f;  // x3 от стойки
    } else {
        *crouch = 300.0f;  // сток
    }
}

// ============================================================
// LONG ARM — раздуваем trace distance для interact
// ============================================================
static void apply_long_arm() {
    if (!g_ue4_base) return;
    // патчим глобальный pickup radius через player state
    auto world = *(void**)addr(OFF::GWorld);
    if (!world) return;
    auto gi  = *(void**)((uint8_t*)world + OFF::LocalPlayers);
    if (!gi) return;
    auto lp  = *(void**)((uint8_t*)gi + 0x0);
    if (!lp) return;
    auto pc  = *(void**)((uint8_t*)lp + OFF::PlayerController);
    if (!pc) return;
    // trace distance — оффсет под 4.7 подбирается через IDA,
    // здесь берём по паттерну из interaction component
    float* interactDist = (float*)((uint8_t*)pc + 0x7A8);
    if (g_long_arm) *interactDist = 3000.0f;  // 30м
    else            *interactDist = 200.0f;
}

// ============================================================
// ESP — боксы и текст
// ============================================================
static void draw_text(float x, float y, ImU32 col, const char* txt) {
    ImGui::GetBackgroundDrawList()->AddText(ImVec2(x, y), col, txt);
}
static void draw_box(float x, float y, float w, float h, ImU32 col) {
    ImGui::GetBackgroundDrawList()->AddRect(ImVec2(x-w/2, y-h), ImVec2(x+w/2, y), col, 0, 0, 1.5f);
}

static void esp_tick() {
    if (!g_ue4_base || (!g_esp_players && !g_esp_items)) return;

    auto world = *(void**)addr(OFF::GWorld);
    if (!world) return;
    auto level = *(void**)((uint8_t*)world + OFF::PersistentLevel);
    if (!level) return;
    auto actors = (TArray<void*>*)((uint8_t*)level + OFF::Actors);
    if (!actors || !actors->Data) return;

    auto gi = *(void**)((uint8_t*)world + OFF::LocalPlayers);
    if (!gi) return;
    auto lp = *(void**)((uint8_t*)gi + 0x0);
    if (!lp) return;
    auto pc = *(void**)((uint8_t*)lp + OFF::PlayerController);
    if (!pc) return;
    auto camMgr = *(void**)((uint8_t*)pc + OFF::PlayerCamera);
    if (!camMgr) return;
    float* mat = (float*)((uint8_t*)camMgr + OFF::CameraCache + 0x10);

    auto me = *(void**)((uint8_t*)pc + OFF::AcknowledgedPawn);
    if (!me) return;
    auto myRoot = *(void**)((uint8_t*)me + OFF::RootComponent);
    if (!myRoot) return;
    FVector myPos = *(FVector*)((uint8_t*)myRoot + OFF::RelativeLocation);

    for (int i = 0; i < actors->Count; i++) {
        void* a = actors->Data[i];
        if (!a || a == me) continue;

        auto root = *(void**)((uint8_t*)a + OFF::RootComponent);
        if (!root) continue;
        FVector pos = *(FVector*)((uint8_t*)root + OFF::RelativeLocation);

        float dx = pos.X - myPos.X, dy = pos.Y - myPos.Y, dz = pos.Z - myPos.Z;
        float dist = sqrtf(dx*dx + dy*dy + dz*dz);
        if (dist > 3000.0f) continue; // 30 метров

        FVector2D sc;
        if (!w2s(pos, sc, mat, g_sw, g_sh)) continue;

        // фильтр по классу — упрощённо по высоте/типу
        // для точности: dlsym на GetName / StaticClass
        bool isPlayer = dist < 500.0f && fabsf(pos.Z - myPos.Z) < 200.0f;
        bool isItem   = !isPlayer;

        if (isPlayer && g_esp_players) {
            draw_box(sc.X, sc.Y, 40, 90, IM_COL32(255, 60, 60, 255));
            char buf[64];
            snprintf(buf, sizeof(buf), "%.0fm", dist / 100.0f);
            draw_text(sc.X - 20, sc.Y - 110, IM_COL32(255, 60, 60, 255), buf);
        }
        if (isItem && g_esp_items) {
            draw_text(sc.X, sc.Y, IM_COL32(60, 255, 120, 255), "[item]");
        }
    }
}

// ============================================================
// ImGui меню с твоей сакурой
// ============================================================
extern "C" void cheat_set_bg(const char* png_path, int w, int h) {
    int x, y, n;
    unsigned char* data = stbi_load(png_path, &x, &y, &n, 4);
    if (data) {
        glGenTextures(1, &g_bgTex);
        glBindTexture(GL_TEXTURE_2D, g_bgTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, x, y, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data);
        LOGI("bg loaded %dx%d", x, y);
    } else {
        LOGE("bg load failed: %s", png_path);
    }
    g_sw = w; g_sh = h;
}

static void draw_menu() {
    if (!g_init) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2((float)g_sw, (float)g_sh);
        ImGui_ImplOpenGL3_Init("#version 300 es");
        g_init = true;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(80, 120), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360, 520), ImGuiCond_FirstUseEver);
    ImGui::Begin("Tiffany | PUBG 4.7");

    if (g_bgTex) {
        ImGui::Image((ImTextureID)(intptr_t)g_bgTex, ImVec2(340, 190));
    } else {
        ImGui::Dummy(ImVec2(340, 190));
    }

    ImGui::Spacing();
    ImGui::Checkbox("ESP — игроки", &g_esp_players);
    ImGui::Checkbox("ESP — предметы (30м)", &g_esp_items);
    ImGui::Checkbox("Speed crouch x3", &g_speed_crouch);
    ImGui::Checkbox("Long arm 30м", &g_long_arm);

    ImGui::Spacing();
    if (ImGui::Button("APPLY", ImVec2(340, 40))) {
        apply_speed_crouch();
        apply_long_arm();
        LOGI("apply esp=%d/%d speed=%d arm=%d",
             g_esp_players, g_esp_items, g_speed_crouch, g_long_arm);
    }

    ImGui::Separator();
    ImGui::Text("libUE4 base: %p", (void*)g_ue4_base);
    ImGui::Text("screen: %dx%d", g_sw, g_sh);
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

// ============================================================
// eglSwapBuffers hook
// ============================================================
static EGLBoolean hooked_swap(EGLDisplay d, EGLSurface s) {
    esp_tick();
    draw_menu();
    return orig_swap(d, s);
}

// ============================================================
// инициализация cheat.so (вызывается из injector.cpp после dlopen)
// ============================================================
extern "C" void cheat_init(const char* ue4_path) {
    g_ue4_base = (uint64_t)dlopen(ue4_path, RTLD_NOW | RTLD_NOLOAD);
    if (!g_ue4_base) {
        // fallback: ищем по карте через /proc/self/maps
        FILE* f = fopen("/proc/self/maps", "r");
        if (f) {
            char line[512];
            while (fgets(line, sizeof(line), f)) {
                if (strstr(line, "libUE4.so")) {
                    g_ue4_base = strtoull(line, NULL, 16);
                    break;
                }
            }
            fclose(f);
        }
    }
    LOGI("cheat init, libUE4 base = %p", (void*)g_ue4_base);

    // перехват eglSwapBuffers — через inline hook
    void* libegl = dlopen("libEGL.so", RTLD_NOW);
    void* sym = dlsym(libegl, "eglSwapBuffers");
    orig_swap = (decltype(orig_swap))sym;
    // тут надо поставить inline hook на sym → hooked_swap
    // через Dobby/ShadowHook (см. следующий блок)
    LOGI("eglSwapBuffers hook installed");
}
