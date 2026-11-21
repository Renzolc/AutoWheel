#pragma once

namespace AW::MagicMenuFilter
{
    // SCAFFOLD ONLY (scope waits on Alex): display-only filter for the Magic menu list.
    // Plan: on MagicMenu open / list refresh, drop entries whose formId is in Hidden()
    // from the SkyUI entryList via Scaleform and invalidate the list. Never removes a spell
    // from the actor. Settings::magicFilter stays kOff until the scope is chosen.
    void Install();
    // Form IDs the filter would hide for the current mode (kOnWheel / kAllDetected).
    std::vector<RE::FormID> Hidden();
}
