#pragma once

namespace AW
{
    // Global (not per-save) settings. Stored under My Games so in-game changes never
    // touch the Vortex-managed Data folder.
    struct Settings
    {
        // Ring
        int   slots{ 12 };          // 1..20 entries per ring page
        float radius{ 230.0f };     // outer radius, pixels at 1440p
        float thickness{ 95.0f };   // ring thickness
        float openAnimMs{ 120.0f }; // ease-out open animation
        bool  colorByMod{ true };

        // Detection
        bool includeShouts{ true };
        bool includeGreaterPowers{ true };
        bool includeLesserPowers{ true };
        bool includeSpells{ false };

        // Input (rebindable; Magelight settings page will edit these)
        std::uint32_t openKey{ 0x2F };       // DIK_V
        std::uint32_t gamepadKey{ 0x0020 };  // XINPUT_GAMEPAD_BACK
        float         gamepadHoldMs{ 400.0f };
        float         tapMs{ 200.0f };       // keyboard: shorter press = sticky open

        static Settings& Get();
        void             Load();
        void             Save() const;
        static std::filesystem::path Path();
    };
}
