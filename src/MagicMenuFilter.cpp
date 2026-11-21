#include "MagicMenuFilter.h"
#include "Detection.h"
#include "Layout.h"
#include "Settings.h"

namespace AW::MagicMenuFilter
{
    std::vector<RE::FormID> Hidden()
    {
        std::vector<RE::FormID> out;
        const auto mode = Settings::Get().magicFilter;
        if (mode == MagicFilterMode::kOff) {
            return out;
        }
        auto entries = Detector::Get().Snapshot();
        if (mode == MagicFilterMode::kOnWheel) {
            Layouts::Apply(entries);  // what is actually on the wheel
        }
        for (const auto& e : entries) {
            out.push_back(e.formID);
        }
        return out;
    }

    void Install()
    {
        if (Settings::Get().magicFilter != MagicFilterMode::kOff) {
            logger::info("magic menu filter: mode set but not implemented yet (waiting on scope decision)");
        }
    }
}
