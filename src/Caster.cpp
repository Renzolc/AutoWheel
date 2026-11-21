#include "Caster.h"
#include "Settings.h"
#include "Hud.h"

namespace AW::Caster
{
    namespace
    {
        constexpr std::uint32_t kWordUnlockedFlag = 1u << 16;  // TESForm flag set on unlocked words of power (to verify in game)

        void Notify(const std::string& a_text) { RE::SendHUDMessage::ShowHUDMessage(a_text.c_str(), nullptr, true); }

        RE::Actor* CrosshairActor()
        {
            if (auto* pick = RE::CrosshairPickData::GetSingleton()) {
                if (auto ref = pick->target.get(); ref) {
                    return ref->As<RE::Actor>();
                }
            }
            return nullptr;
        }

        float CurrentMagicka(RE::PlayerCharacter* a_player)
        {
            return a_player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kMagicka);
        }

        void SpendMagicka(RE::PlayerCharacter* a_player, float a_cost)
        {
            if (a_cost > 0.0f) {
                a_player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, RE::ActorValue::kMagicka, -a_cost);
            }
        }

        bool CastInstant(RE::PlayerCharacter* a_player, RE::SpellItem* a_spell, bool a_payCost)
        {
            auto* caster = a_player->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
            if (!caster) {
                return false;
            }
            float cost = 0.0f;
            if (a_payCost) {
                cost = a_spell->CalculateMagickaCost(a_player);
                if (CurrentMagicka(a_player) < cost) {
                    Notify(std::format("Not enough magicka for {}", a_spell->GetName()));
                    return false;
                }
            }
            RE::TESObjectREFR* target = nullptr;
            if (a_spell->GetDelivery() == RE::MagicSystem::Delivery::kSelf) {
                target = a_player;
            } else if (a_spell->GetDelivery() == RE::MagicSystem::Delivery::kTargetActor) {
                target = CrosshairActor();
            }
            caster->CastSpellImmediate(a_spell, false, target, 1.0f, false, 0.0f, a_player);
            SpendMagicka(a_player, cost);
            return true;
        }

        int HighestUnlockedWord(const RE::TESShout* a_shout)
        {
            int level = -1;
            for (int i = 0; i < 3; ++i) {
                const auto* word = a_shout->variations[i].word;
                if (word && (word->GetFormFlags() & kWordUnlockedFlag)) {
                    level = i;
                }
            }
            return level;
        }

        void UseShout(RE::PlayerCharacter* a_player, RE::TESShout* a_shout)
        {
            auto* process = a_player->GetActorRuntimeData().currentProcess;
            auto* high = process ? process->high : nullptr;
            if (!high) {
                return;
            }
            if (high->voiceRecoveryTime > 0.0f) {
                Notify(std::format("{} is not ready ({:.0f}s)", a_shout->GetName(), high->voiceRecoveryTime));
                return;
            }
            const int level = HighestUnlockedWord(a_shout);
            if (level < 0) {
                Notify(std::format("No words of {} unlocked", a_shout->GetName()));
                return;
            }
            auto& var = a_shout->variations[level];
            if (!var.spell) {
                return;
            }
            // Keep the voice slot in sync so the HUD and vanilla shout key show the same shout.
            if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
                eqm->EquipShout(a_player, a_shout);
            }
            if (CastInstant(a_player, var.spell, false)) {
                // Engine-style cooldown: base recovery scaled by the ShoutRecoveryMult actor value,
                // which is what perks, blessings and ShoutProgression-type mods adjust.
                const float mult = a_player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kShoutRecoveryMult);
                high->voiceRecoveryTime = var.recoveryTime * (mult > 0.0f ? mult : 1.0f);
                Hud::NoteShoutCooldown(high->voiceRecoveryTime);
            }
        }
    }

    static void UseGreaterPower(RE::PlayerCharacter* a_player, RE::SpellItem* a_spell)
    {
        // Always keep the voice slot in sync (that is also the fallback when auto-cast is off).
        if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
            eqm->EquipSpell(a_player, a_spell, a_spell->GetEquipSlot());
        }
        if (!Settings::Get().autoCastGreaterPowers) {
            Notify(std::format("{} ready on the shout key", a_spell->GetName()));
            return;
        }
        // The engine keeps a per-actor "cast power" list: a greater power on it is still
        // recharging (the vanilla once-a-day rule). Check it, cast, then add it to the list
        // exactly like a normal voice-key cast does, so the recharge cannot be bypassed.
        if (a_player->IsInCastPowerList(a_spell)) {
            Notify(std::format("{} can only be used once a day", a_spell->GetName()));
            return;
        }
        if (CastInstant(a_player, a_spell, false)) {
            a_player->AddCastPower(a_spell);
        }
    }

    bool GameplayBlocked()
    {
        auto* ui = RE::UI::GetSingleton();
        return !ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::MagicMenu::MENU_NAME) || ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME) ||
               ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(RE::FavoritesMenu::MENU_NAME) ||
               ui->IsMenuOpen(RE::TweenMenu::MENU_NAME) || ui->IsMenuOpen(RE::Console::MENU_NAME);
    }

    void Use(RE::FormID a_formID, Kind a_kind)
    {
        Hud::Poke();
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* form = RE::TESForm::LookupByID(a_formID);
        if (!player || !form || GameplayBlocked() || player->IsDead()) {
            return;
        }
        switch (a_kind) {
        case Kind::kShout:
            if (auto* shout = form->As<RE::TESShout>()) {
                UseShout(player, shout);
            }
            break;
        case Kind::kLesserPower:
            if (auto* sp = form->As<RE::SpellItem>()) {
                CastInstant(player, sp, true);
            }
            break;
        case Kind::kGreaterPower:
            if (auto* sp = form->As<RE::SpellItem>(); sp) {
                UseGreaterPower(player, sp);
            }
            break;
        case Kind::kSpell:
            if (auto* sp = form->As<RE::SpellItem>(); sp) {
                if (sp->GetCastingType() == RE::MagicSystem::CastingType::kConcentration) {
                    if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
                        eqm->EquipSpell(player, sp, nullptr);  // default slot (right hand)
                    }
                } else {
                    CastInstant(player, sp, true);
                }
            }
            break;
        }
    }
}
