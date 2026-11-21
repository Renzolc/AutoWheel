#include "Settings.h"

namespace AW
{
    Settings& Settings::Get()
    {
        static Settings s;
        return s;
    }

    std::filesystem::path Settings::Path()
    {
        auto dir = SKSE::log::log_directory();  // My Games/Skyrim Special Edition/SKSE
        std::filesystem::path p = dir ? *dir : std::filesystem::path("Data/SKSE/Plugins");
        return p / "Renzo-AutoWheel" / "settings.json";
    }

    void Settings::Load()
    {
        const auto path = Path();
        std::error_code ec;
        if (!std::filesystem::exists(path, ec)) {
            Save();
            return;
        }
        try {
            std::ifstream in(path);
            const auto j = nlohmann::json::parse(in, nullptr, true, true);
            slots = std::clamp(j.value("slots", slots), 1, 20);
            radius = std::clamp(j.value("radius", radius), 80.0f, 600.0f);
            thickness = std::clamp(j.value("thickness", thickness), 20.0f, 300.0f);
            openAnimMs = std::clamp(j.value("openAnimMs", openAnimMs), 0.0f, 1000.0f);
            colorByMod = j.value("colorByMod", colorByMod);
            includeShouts = j.value("includeShouts", includeShouts);
            includeGreaterPowers = j.value("includeGreaterPowers", includeGreaterPowers);
            includeLesserPowers = j.value("includeLesserPowers", includeLesserPowers);
            includeSpells = j.value("includeSpells", includeSpells);
            openKey = j.value("openKey", openKey);
            gamepadKey = j.value("gamepadKey", gamepadKey);
            gamepadHoldMs = std::clamp(j.value("gamepadHoldMs", gamepadHoldMs), 100.0f, 2000.0f);
            tapMs = std::clamp(j.value("tapMs", tapMs), 50.0f, 1000.0f);
            logger::info("settings loaded from {}", path.string());
        } catch (const std::exception& e) {
            logger::warn("settings.json unreadable ({}); using defaults", e.what());
        }
    }

    void Settings::Save() const
    {
        const auto path = Path();
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        nlohmann::json j{
            { "slots", slots }, { "radius", radius }, { "thickness", thickness }, { "openAnimMs", openAnimMs },
            { "colorByMod", colorByMod }, { "includeShouts", includeShouts }, { "includeGreaterPowers", includeGreaterPowers },
            { "includeLesserPowers", includeLesserPowers }, { "includeSpells", includeSpells }, { "openKey", openKey },
            { "gamepadKey", gamepadKey }, { "gamepadHoldMs", gamepadHoldMs }, { "tapMs", tapMs }
        };
        std::ofstream out(path, std::ios::trunc);
        out << j.dump(2);
    }
}
