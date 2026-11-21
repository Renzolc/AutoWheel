#pragma once

namespace AW
{
    enum class LayoutScope : std::uint8_t { kGlobal, kPerSave };
    // Scaffold only: which entries the Magic menu display filter hides. Stays kOff until Alex picks a scope.
    enum class MagicFilterMode : std::uint8_t { kOff, kOnWheel, kAllDetected };

    // Global settings. Stored under My Games so in-game changes never touch the Vortex-managed Data folder.
    struct Settings
    {
        // Ring
        int   slots{ 12 };          // 1..20 entries per ring page
        float radius{ 230.0f };     // outer radius, pixels at 1440p
        float thickness{ 95.0f };
        float openAnimMs{ 120.0f };
        bool  colorByMod{ true };
        float mouseSensitivity{ 1.0f };
        bool  invertMouseY{ false };

        // Detection
        bool includeShouts{ true };
        bool includeGreaterPowers{ true };
        bool includeLesserPowers{ true };
        bool includeSpells{ false };

        // Favorites (0.2.2): items / magic from the vanilla Favorites menu
        bool includeFavorites{ false };  // off by default; turn on in the options page or the SMF page
        bool favoritesMagic{ true };     // favorited spells, powers, shouts
        bool favoritesItems{ true };     // favorited weapons, armour, potions, food, scrolls, ammo, torches
        bool favoritesDedupe{ true };    // skip favorites already on the wheel from detection
        bool favoritesFirst{ true };     // Favorites group before (true) or after (false) the mod groups
        int  favoritesHand{ 0 };         // weapons / scrolls / favorited spells: 0 right, 1 left, 2 both (spells only)

        // Casting
        bool autoCastGreaterPowers{ false };  // off until Alex decides; uses the engine's own once-a-day list

        // Input (rebindable from the settings page)
        std::uint32_t openKey{ 0x2F };       // DIK_V
        std::uint32_t gamepadKey{ 0x0020 };  // XINPUT_GAMEPAD_BACK
        float         gamepadHoldMs{ 400.0f };
        float         tapMs{ 200.0f };
        // Open the options menu. 0 = unbound (default): the player picks a key on the SMF page or in the menu.
        std::uint32_t optionsKey{ 0 };         // keyboard scancode
        std::uint32_t optionsGamepadKey{ 0 };  // gamepad button mask

        // Cast safety (0.2.1): one AutoWheel cast at a time, never in unsafe actor states.
        float castDebounceMs{ 400.0f };
        bool  blockMidair{ true };    // jumping / falling
        bool  blockSwimming{ false };
        bool  blockMounted{ true };
        bool  blockSitting{ true };   // sitting, furniture, sleeping
        bool  blockAttacking{ true }; // attack, cast or shout animation in progress
        bool  animatedShouts{ true }; // shouts through the engine's shout animation path; false = direct cast (0.2.0 behaviour)
        bool  restoreVoiceSlot{ true };  // put back the previous power/shout after an animated shout

        // HUD widget
        bool  hudEnabled{ true };
        float hudX{ 0.86f };  // fraction of screen width (widget centre)
        float hudY{ 0.82f };  // fraction of screen height
        float hudScale{ 1.0f };
        float hudOpacity{ 0.9f };
        float hudFadeSec{ 4.0f };  // 0 = never fade
        bool  hudShowCooldown{ true };

        // Persistence
        LayoutScope layoutScope{ LayoutScope::kGlobal };

        // Magic menu filter (scaffold)
        MagicFilterMode magicFilter{ MagicFilterMode::kOff };

        static Settings&             Get();
        static std::filesystem::path Dir();
        void                         Load();
        void                         Save() const;
        nlohmann::json               ToJson() const;
        void                         FromJson(const nlohmann::json& a_j);  // clamps every value
    };
}
