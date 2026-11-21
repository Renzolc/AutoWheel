#pragma once

namespace AW
{
    enum class Kind : std::uint8_t
    {
        kShout,
        kGreaterPower,
        kLesserPower,
        kSpell,
        kItem  // favorited inventory item (equip / use)
    };

    struct Entry
    {
        RE::FormID    formID{ 0 };
        RE::TESForm*  form{ nullptr };
        Kind          kind{ Kind::kLesserPower };
        std::string   name;
        std::string   plugin;  // originating plugin (first file that defines the form)
        std::uint32_t color{ 0xFFFFFFFF };  // ImGui ABGR
        int           pluginRank{ 0 };
        bool          favorite{ false };  // came from the Favorites menu (own group)
        std::string   label;              // type shown on the wheel / options page ("Shout", "Favorite: Weapon", ...)
    };

    // Finds every power / shout / spell the player currently has, from any mod.
    // Runs on the main thread; the wheel reads an immutable snapshot.
    class Detector
    {
    public:
        static Detector& Get();

        // Returns true when the set changed since the last scan.
        bool               Rescan();
        std::vector<Entry> Snapshot() const;

    private:
        mutable std::mutex m_lock;
        std::vector<Entry> m_entries;
        std::uint64_t      m_signature{ 0 };
    };

    const char* KindName(Kind a_kind);
}
