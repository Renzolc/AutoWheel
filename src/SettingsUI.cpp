#include "SettingsUI.h"
#include "Detection.h"
#include "Layout.h"
#include "Settings.h"
#include "Wheel.h"

#include "MagelightUI_Mod.h"

namespace AW::SettingsUI
{
    namespace
    {
        constexpr const char* kModId = "Renzo-AutoWheel";
        MAGELIGHT_API::MagelightMod g_mod;
        MAGELIGHT_API::ViewId       g_view = 0;
        std::atomic<bool>           g_ready{ false };

        std::string PagePath()
        {
            wchar_t buf[MAX_PATH]{};
            GetModuleFileNameW(nullptr, buf, MAX_PATH);
            const auto p = std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"Renzo-AutoWheel" / L"settings" / L"index.html";
            const auto u = p.u8string();
            return std::string(reinterpret_cast<const char*>(u.data()), u.size());
        }

        // Game thread: everything the page needs to render.
        nlohmann::json State()
        {
            Detector::Get().Rescan();
            const auto entries = Detector::Get().Snapshot();
            nlohmann::json list = nlohmann::json::array();
            std::scoped_lock l(Layouts::Lock());
            const Layout& lay = Layouts::Active();
            for (const auto& e : entries) {
                const auto ref = FormRef::From(e.form);
                const int pinIdx = ref ? static_cast<int>(std::ranges::find(lay.pinned, *ref) - lay.pinned.begin()) : -1;
                list.push_back({
                    { "name", e.name }, { "kind", KindName(e.kind) }, { "plugin", e.plugin },
                    { "id", ref ? std::format("{:06X}", ref->localID) : "" },
                    { "color", std::format("#{:02X}{:02X}{:02X}", e.color & 0xFF, (e.color >> 8) & 0xFF, (e.color >> 16) & 0xFF) },
                    { "pinned", ref && pinIdx < static_cast<int>(lay.pinned.size()) ? pinIdx : -1 },
                    { "excluded", ref && std::ranges::find(lay.excluded, *ref) != lay.excluded.end() },
                });
            }
            return { { "settings", Settings::Get().ToJson() }, { "layout", lay.ToJson() }, { "entries", list }, { "version", "0.2.0" } };
        }

        void Push(const nlohmann::json& a_state, const char* a_toast)
        {
            if (!g_view || !g_mod) {
                return;
            }
            const std::string js = std::format("window.AutoWheel&&window.AutoWheel.load({},{});", a_state.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                nlohmann::json(a_toast ? a_toast : "").dump());
            g_mod.v4()->InvokeJS(g_view, js.c_str());
        }

        // Render-thread listeners: copy the argument and hop to the game thread.
        void Post(void (*a_fn)(std::string&), const char* a_arg)
        {
            struct Job { void (*fn)(std::string&); std::string arg; };
            auto* job = new Job{ a_fn, a_arg ? a_arg : "" };
            g_mod.v4()->PostGameTask([](void* u) {
                std::unique_ptr<Job> j(static_cast<Job*>(u));
                try {
                    j->fn(j->arg);
                } catch (const std::exception& e) {
                    logger::error("settings page: {}", e.what());
                }
            }, job);
        }

        void OnReady(std::string&) { Push(State(), nullptr); }

        void OnSave(std::string& a_arg)
        {
            const auto j = nlohmann::json::parse(a_arg);
            const auto oldScope = Settings::Get().layoutScope;
            Settings::Get().FromJson(j.value("settings", nlohmann::json::object()));
            Settings::Get().Save();
            if (Settings::Get().layoutScope == oldScope && j.contains("layout")) {
                std::scoped_lock l(Layouts::Lock());
                Layouts::Active().FromJson(j["layout"]);
            }
            Layouts::SaveActive();
            const bool perSave = Settings::Get().layoutScope == LayoutScope::kPerSave;
            Push(State(), perSave ? "Saved. The per-save layout is written with your next game save." : "Saved.");
        }

        void OnDefaults(std::string&)
        {
            const auto scope = Settings::Get().layoutScope;
            Settings::Get() = Settings{};
            Settings::Get().layoutScope = scope;
            Settings::Get().Save();
            Push(State(), "Settings reset to defaults (layout kept).");
        }

        void OnClose(std::string&)
        {
            if (g_mod) {
                g_mod.v4()->ReleaseUIMode(g_mod.id());
                g_mod.v4()->ShowView(g_view, false);
            }
        }

        struct V2
        {
            float x, y;  // ImVec2 ABI
        };

        void __stdcall SmfPage()
        {
            using Text_t = void (*)(const char*, const char*);
            using ButtonVec_t = bool (*)(const char*, V2);
            static auto mod = GetModuleHandleW(L"SKSEMenuFramework");
            static auto text = mod ? reinterpret_cast<Text_t>(GetProcAddress(mod, "igTextUnformatted")) : nullptr;
            static auto btn = mod ? reinterpret_cast<ButtonVec_t>(GetProcAddress(mod, "igButton")) : nullptr;
            if (text) {
                text(g_mod ? "AutoWheel settings open in their own window (mouse)." : "Magelight UI 1.1+ is needed for the AutoWheel settings page.", nullptr);
            }
            if (g_mod && btn && btn("Open AutoWheel settings", { 0.0f, 0.0f })) {
                SKSE::GetTaskInterface()->AddTask([]() { Open(); });
            }
        }
    }

    void Open()
    {
        if (!g_mod || !g_view) {
            RE::SendHUDMessage::ShowHUDMessage("AutoWheel settings need Magelight UI 1.1 or newer", nullptr, true);
            return;
        }
        Wheel::Close();
        const auto r = g_mod.v4()->RequestUIMode(g_view, MAGELIGHT_API::kUIModeFlagQueue);
        if (r != MAGELIGHT_API::Result::Ok) {
            logger::warn("settings page: RequestUIMode refused ({})", static_cast<int>(r));
        }
        if (g_ready) {
            Push(State(), nullptr);
        }
    }

    void Install()
    {
        // SMF entry point (no hotkey of our own).
        if (auto* mod = GetModuleHandleW(L"SKSEMenuFramework")) {
            using Add_t = void (*)(const char*, void(__stdcall*)());
            if (auto add = reinterpret_cast<Add_t>(GetProcAddress(mod, "AddSectionItem"))) {
                add("Renzo-AutoWheel/Settings", SmfPage);
            }
        }
        if (!g_mod.acquire(kModId, "AutoWheel", 1, 1, 0)) {
            logger::warn("Magelight UI 1.1+ not found: settings page disabled (wheel still works; edit settings.json)");
            return;
        }
        if (g_mod.v4()->hostVersionNumber < 3001) {
            logger::warn("Magelight UI too old for PostGameTask; settings page disabled");
            g_mod.release();
            return;
        }
        const auto page = PagePath();
        MAGELIGHT_API::MagelightMod::ViewOpts opts{};
        opts.fullscreen = true;
        opts.onDomReady = [](MAGELIGHT_API::ViewId) { g_ready = true; };
        g_view = g_mod.createView("settings", page.c_str(), MAGELIGHT_API::Layer::Panel, opts);
        if (!g_view) {
            logger::error("settings page: view refused - {}", g_mod.v4()->GetLastErrorMessage(g_mod.id()));
            return;
        }
        auto* v4 = g_mod.v4();
        v4->RegisterJSListenerEx(g_view, "aw_ready", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnReady, a); }, nullptr);
        v4->RegisterJSListenerEx(g_view, "aw_save", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnSave, a); }, nullptr);
        v4->RegisterJSListenerEx(g_view, "aw_defaults", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnDefaults, a); }, nullptr);
        v4->RegisterJSListenerEx(g_view, "aw_close", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnClose, a); }, nullptr);
        logger::info("settings page ready (Magelight host {})", v4->hostVersionNumber);
    }
}
