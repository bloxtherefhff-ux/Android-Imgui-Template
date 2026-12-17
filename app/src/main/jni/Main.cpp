#include <jni.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <mutex>
#include <thread>
#include <atomic>

#include "AnAn/Call_Me.h"
#include "Headers.h"

#include "SaveLoadMenu.h"
#include "Global.h"
#include "Logo.h"
#include "Login.h"

#define TARGET_LIB oxorany("libil2cpp.so")

static bool IsTargetProcess() {
    FILE* f = fopen("/proc/self/cmdline", "r");
    if (!f) return false;
    char buf[256] = {0};
    fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    return strstr(buf, "com.innersloth.spacemafia") != nullptr;
}

static bool g_UnlockCosmetics = false;

/////////////////////////////////////////////////////////////////////////////
// Login / session state (file-scope)                                      //
/////////////////////////////////////////////////////////////////////////////
static bool  isLogin              = true;
static bool  showLoginSuccess     = false;

static bool  attemptedAutoLogin   = false; 

void ShowLoginSuccess() {
    static float animProgress = 0.0f;
    static bool  closing      = false;
    static bool  wasShowing   = false;

    ImGuiIO& io = ImGui::GetIO();

    if (showLoginSuccess && !wasShowing) {
        animProgress = 0.0f;
        closing      = false;
    }
    wasShowing = showLoginSuccess;

    const float openSpeed  = 2.8f;
    const float closeSpeed = 3.5f;

    if (!closing) {
        animProgress += io.DeltaTime * openSpeed;
        if (animProgress > 1.0f) animProgress = 1.0f;
    } else {
        animProgress -= io.DeltaTime * closeSpeed;
        if (animProgress <= 0.0f) {
            animProgress     = 0.0f;
            closing          = false;
            wasShowing       = false;
            showLoginSuccess = false;
            return;
        }
    }

    if (animProgress <= 0.0f) return;

    float t = animProgress * animProgress * (3.0f - 2.0f * animProgress);

    const float fullW = 400.0f;
    const float fullH = 180.0f;
    const float kBW   = 100.0f;
    const float kBH   = 40.0f;

    ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    ImVec2 wPos(center.x - fullW * 0.5f, center.y - fullH * 0.5f);
    ImVec2 wEnd(wPos.x + fullW, wPos.y + fullH);

    float halfVisible = (fullW * 0.5f) * t;
    float clipX0 = center.x - halfVisible;
    float clipX1 = center.x + halfVisible;

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->PushClipRect(ImVec2(clipX0, wPos.y), ImVec2(clipX1, wEnd.y), false);

    dl->AddRectFilled(wPos, wEnd,
        ImGui::GetColorU32(ImVec4(0.1f, 0.1f, 0.15f, 0.95f)), 10.0f);
    dl->AddRect(wPos, wEnd,
        ImGui::GetColorU32(ImVec4(0.3f, 0.3f, 0.5f, 1.0f)), 10.0f, 0, 2.0f);

    if (t > 0.4f) {
        float alpha = (t - 0.4f) / 0.6f;
        if (alpha > 1.0f) alpha = 1.0f;

        const char* msg = OBFUSCATE("Login successful!");
        ImVec2 mSz = ImGui::CalcTextSize(msg);
        dl->AddText(ImVec2(wPos.x + (fullW - mSz.x) * 0.5f, wPos.y + 28.0f),
            ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, alpha)), msg);

        const char* title = OBFUSCATE("Welcom to Menu Mod");
        ImVec2 tSz = ImGui::CalcTextSize(title);
        dl->AddText(ImVec2(wPos.x + (fullW - tSz.x) * 0.5f, wPos.y + 76.0f),
            ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, alpha)), title);

        ImVec2 btnMin(center.x - kBW * 0.5f, wPos.y + 128.0f);
        ImVec2 btnMax(btnMin.x + kBW, btnMin.y + kBH);

        bool hovered = ImGui::IsMouseHoveringRect(btnMin, btnMax, false);
        ImVec4 btnCol = hovered
            ? ImVec4(0.35f, 0.35f, 0.6f, alpha)
            : ImVec4(0.25f, 0.25f, 0.45f, alpha);
        dl->AddRectFilled(btnMin, btnMax, ImGui::GetColorU32(btnCol), 6.0f);
        dl->AddRect(btnMin, btnMax,
            ImGui::GetColorU32(ImVec4(0.5f, 0.5f, 0.8f, alpha)), 6.0f, 0, 1.5f);

        const char* okLabel = OBFUSCATE("OK");
        ImVec2 okSz = ImGui::CalcTextSize(okLabel);
        dl->AddText(
            ImVec2(btnMin.x + (kBW - okSz.x) * 0.5f, btnMin.y + (kBH - okSz.y) * 0.5f),
            ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, alpha)), okLabel);
    }

    dl->PopClipRect();

    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin(OBFUSCATE("##LoginSuccessHitArea"), nullptr,
        ImGuiWindowFlags_NoTitleBar      | ImGuiWindowFlags_NoResize       |
        ImGuiWindowFlags_NoMove          | ImGuiWindowFlags_NoCollapse      |
        ImGuiWindowFlags_NoScrollbar     | ImGuiWindowFlags_NoScrollWithMouse |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoInputs * (t <= 0.4f)); 
    if (t > 0.4f) {
        ImVec2 btnMin(center.x - kBW * 0.5f, wPos.y + 128.0f);
        ImGui::SetCursorScreenPos(btnMin);
        if (ImGui::InvisibleButton(OBFUSCATE("##OKBtn"), ImVec2(kBW, kBH)))
            closing = true;
    }

    ImGui::End();
}

void* Init_Thread(void*);

EGLBoolean (*orig_eglSwapBuffers)(EGLDisplay dpy, EGLSurface surface);

EGLBoolean _eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {

    static int isTarget = -1;
    if (isTarget == -1) isTarget = IsTargetProcess() ? 1 : 0;
    if (!isTarget)
        return orig_eglSwapBuffers ? orig_eglSwapBuffers(dpy, surface) : EGL_FALSE;

    static bool initStarted = false;
    if (!initStarted) {
        initStarted = true;
        pthread_t initThread;
        if (pthread_create(&initThread, nullptr, Init_Thread, nullptr) == 0)
            pthread_detach(initThread);
    }

    /* Update drawable dimensions each frame */
    eglQuerySurface(dpy, surface, EGL_WIDTH,  &glWidth);
    eglQuerySurface(dpy, surface, EGL_HEIGHT, &glHeight);
    if (glWidth > 0 && glHeight > 0) {
        if (Width  == 0) Width  = glWidth;
        if (Height == 0) Height = glHeight;
    }

    /////////////////////////////////////////////////////////////////////////
    // One-time ImGui setup                                                //
    /////////////////////////////////////////////////////////////////////////
    if (!setup) {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        DrawImGuiStyle();

        io.Fonts->AddFontFromMemoryTTF(
            const_cast<std::uint8_t*>(Custom), sizeof(Custom),
            25.f, NULL, io.Fonts->GetGlyphRangesVietnamese());

        static const ImWchar fa5_ranges[] = {0xe000, 0xf8ff, 0};
        ImFontConfig fa5_config;
        fa5_config.MergeMode   = true;
        fa5_config.PixelSnapH  = true;
        fa5_config.OversampleH = 2.3f;
        fa5_config.OversampleV = 2.3f;
        io.Fonts->AddFontFromMemoryCompressedTTF(
            font_awesome_data, font_awesome_size, 25.f, &fa5_config, fa5_ranges);

        static const ImWchar fa7_ranges[] = {ICON_MIN_FA7, ICON_MAX_FA7, 0};
        ImFontConfig fa7_config;
        fa7_config.MergeMode   = true;
        fa7_config.PixelSnapH  = true;
        fa7_config.OversampleH = 2.3f;
        fa7_config.OversampleV = 2.3f;
        io.Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char*>(fa7_solid_data), fa7_solid_data_size,
            25.f, &fa7_config, fa7_ranges);

        io.KeyMap[ImGuiKey_UpArrow]    = 19;
        io.KeyMap[ImGuiKey_DownArrow]  = 20;
        io.KeyMap[ImGuiKey_LeftArrow]
