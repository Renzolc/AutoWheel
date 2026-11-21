#pragma once

// Minimal, independently written bridge to SKSE Menu Framework's exported C ABI
// (HUD element + input callbacks) and the cimgui draw-list exports it ships.
// Only symbol names and C signatures are used; no SMF source is included.
namespace AW::Smf
{
    struct Vec2
    {
        float x, y;
    };
    struct DrawList;  // opaque ImDrawList

    using HudCallback = void(__stdcall*)();
    using InputCallback = bool(__stdcall*)(RE::InputEvent*);  // return true = consume

    bool Available();
    bool RegisterHud(HudCallback a_cb);
    bool RegisterInput(InputCallback a_cb);

    // Per-frame draw helpers (render thread, inside the HUD callback only).
    DrawList* Foreground();
    Vec2      DisplaySize();
    float     DeltaTime();
    Vec2      TextSize(const char* a_text);
    void      PolyFilled(DrawList* a_dl, const Vec2* a_pts, int a_count, std::uint32_t a_col);
    void      Polyline(DrawList* a_dl, const Vec2* a_pts, int a_count, std::uint32_t a_col, bool a_closed, float a_thickness);
    void      CircleFilled(DrawList* a_dl, Vec2 a_c, float a_r, std::uint32_t a_col);
    void      Circle(DrawList* a_dl, Vec2 a_c, float a_r, std::uint32_t a_col, float a_thickness);
    void      Text(DrawList* a_dl, Vec2 a_pos, std::uint32_t a_col, const char* a_text);
}
