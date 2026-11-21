#include "SmfBridge.h"

namespace AW::Smf
{
    namespace
    {
        HMODULE Module()
        {
            static HMODULE mod = GetModuleHandleW(L"SKSEMenuFramework");
            return mod;
        }

        template <class T>
        T Fn(const char* a_name)
        {
            auto* mod = Module();
            return mod ? reinterpret_cast<T>(GetProcAddress(mod, a_name)) : nullptr;
        }

        // Leading members of ImGuiIO (stable across ImGui 1.8x/1.9x).
        struct IoHead
        {
            int   configFlags;
            int   backendFlags;
            Vec2  displaySize;
            float deltaTime;
        };
    }

    bool Available() { return Module() != nullptr && Fn<void*>("RegisterHudElement") != nullptr; }

    bool RegisterHud(HudCallback a_cb)
    {
        static auto reg = Fn<std::int64_t (*)(HudCallback)>("RegisterHudElement");
        return reg && reg(a_cb) != 0;
    }

    bool RegisterInput(InputCallback a_cb)
    {
        static auto reg = Fn<std::int64_t (*)(InputCallback)>("RegisterInpoutEvent");  // sic, exported name
        return reg && reg(a_cb) != 0;
    }

    DrawList* Foreground()
    {
        static auto f = Fn<DrawList* (*)()>("igGetForegroundDrawList_Nil");
        return f ? f() : nullptr;
    }

    static const IoHead* Io()
    {
        static auto f = Fn<const IoHead* (*)()>("igGetIO");
        return f ? f() : nullptr;
    }

    Vec2 DisplaySize()
    {
        const auto* io = Io();
        return io ? io->displaySize : Vec2{ 1920.0f, 1080.0f };
    }

    float DeltaTime()
    {
        const auto* io = Io();
        return io ? io->deltaTime : 1.0f / 60.0f;
    }

    Vec2 TextSize(const char* a_text)
    {
        static auto f = Fn<void (*)(Vec2*, const char*, const char*, bool, float)>("igCalcTextSize");
        Vec2 out{ 0, 0 };
        if (f) {
            f(&out, a_text, nullptr, false, -1.0f);
        }
        return out;
    }

    void PolyFilled(DrawList* a_dl, const Vec2* a_pts, int a_count, std::uint32_t a_col)
    {
        static auto concave = Fn<void (*)(DrawList*, const Vec2*, int, std::uint32_t)>("ImDrawList_AddConcavePolyFilled");
        static auto convex = Fn<void (*)(DrawList*, const Vec2*, int, std::uint32_t)>("ImDrawList_AddConvexPolyFilled");
        if (concave) {
            concave(a_dl, a_pts, a_count, a_col);
        } else if (convex) {
            convex(a_dl, a_pts, a_count, a_col);
        }
    }

    void Polyline(DrawList* a_dl, const Vec2* a_pts, int a_count, std::uint32_t a_col, bool a_closed, float a_thickness)
    {
        static auto f = Fn<void (*)(DrawList*, const Vec2*, int, std::uint32_t, int, float)>("ImDrawList_AddPolyline");
        if (f) {
            f(a_dl, a_pts, a_count, a_col, a_closed ? 1 : 0, a_thickness);  // ImDrawFlags_Closed = 1
        }
    }

    void CircleFilled(DrawList* a_dl, Vec2 a_c, float a_r, std::uint32_t a_col)
    {
        static auto f = Fn<void (*)(DrawList*, Vec2, float, std::uint32_t, int)>("ImDrawList_AddCircleFilled");
        if (f) {
            f(a_dl, a_c, a_r, a_col, 0);
        }
    }

    void Circle(DrawList* a_dl, Vec2 a_c, float a_r, std::uint32_t a_col, float a_thickness)
    {
        static auto f = Fn<void (*)(DrawList*, Vec2, float, std::uint32_t, int, float)>("ImDrawList_AddCircle");
        if (f) {
            f(a_dl, a_c, a_r, a_col, 0, a_thickness);
        }
    }

    void Text(DrawList* a_dl, Vec2 a_pos, std::uint32_t a_col, const char* a_text)
    {
        static auto f = Fn<void (*)(DrawList*, Vec2, std::uint32_t, const char*, const char*)>("ImDrawList_AddText_Vec2");
        if (f) {
            f(a_dl, a_pos, a_col, a_text, nullptr);
        }
    }
}
