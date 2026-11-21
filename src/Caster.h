#pragma once
#include "Detection.h"

namespace AW::Caster
{
    // Must run on the main thread (queued through SKSE's task interface).
    void Use(RE::FormID a_formID, Kind a_kind);
    // True while a blocking game menu is open or the game is paused: never cast then.
    bool GameplayBlocked();
}
