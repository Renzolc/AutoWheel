// AutoWheel - radial quick-cast wheel for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef GetObject
#undef GetObject  // windows.h macro clashes with BGSDefaultObjectManager::GetObject
#endif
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

        bool UseShoutDirect(RE::PlayerCharacter* a_player, RE::TESShout* a_shout)
        {
            auto* process = a_player->GetActorRuntimeData().currentProcess;
            auto* high = process ? process->high : nullptr;
            if (!high) {
                return false;
            }
            const int level = HighestUnlockedWord(a_shout);
            auto& var = a_shout->variations[level < 0 ? 0 : level];
            if (level < 0 || !var.spell) {
                return false;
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
                return true;
            }
            return false;
        }
    }

    static bool UseGreaterPower(RE::PlayerCharacter* a_player, RE::SpellItem* a_spell)
    {
        // Always keep the voice slot in sync (that is also the fallback when auto-cast is off).
        if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
            eqm->EquipSpell(a_player, a_spell, a_spell->GetEquipSlot());
        }
        if (!Settings::Get().autoCastGreaterPowers) {
            Notify(std::format("{} ready on the shout key", a_spell->GetName()));
            return true;
        }
        // The engine keeps a per-actor "cast power" list: a greater power on it is still
        // recharging (the vanilla once-a-day rule). Check it, cast, then add it to the list
        // exactly like a normal voice-key cast does, so the recharge cannot be bypassed.
        if (a_player->IsInCastPowerList(a_spell)) {
            Notify(std::format("{} can only be used once a day", a_spell->GetName()));
            return false;
        }
        if (CastInstant(a_player, a_spell, false)) {
            a_player->AddCastPower(a_spell);
            return true;
        }
        return false;
    }

    bool GameplayBlocked()
    {
        auto* ui = RE::UI::GetSingleton();
        return !ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::MagicMenu::MENU_NAME) || ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME) ||
               ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(RE::FavoritesMenu::MENU_NAME) ||
               ui->IsMenuOpen(RE::TweenMenu::MENU_NAME) || ui->IsMenuOpen(RE::Console::MENU_NAME);
    }


    namespace
    {
        using Clock = std::chrono::steady_clock;

        // Main-thread only state for the cast lock.
        struct Lock
        {
            Clock::time_point busyUntil{};
            bool              havePending{ false };
            RE::FormID        pendingID{ 0 };
            Kind              pendingKind{ Kind::kShout };
            bool              pendingFav{ false };
            bool              retryScheduled{ false };
            std::uint32_t     shoutSerial{ 0 };  // invalidates stale animated-shout follow-ups
        } g_lock;

        // Run a_fn on the game thread after a_ms (no game-thread sleeping).
        void After(int a_ms, std::function<void()> a_fn)
        {
            std::thread([a_ms, fn = std::move(a_fn)]() mutable {
                std::this_thread::sleep_for(std::chrono::milliseconds(std::max(a_ms, 0)));
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([fn = std::move(fn)]() { fn(); });
                }
            }).detach();
        }

        bool GraphBool(RE::PlayerCharacter* a_player, const char* a_var)
        {
            bool v = false;
            return a_player->GetGraphVariableBool(a_var, v) && v;
        }

        bool VoiceBusy(RE::PlayerCharacter* a_player)
        {
            if (GraphBool(a_player, "IsShouting")) {
                return true;
            }
            if (auto* caster = a_player->GetMagicCaster(RE::MagicSystem::CastingSource::kOther)) {
                if (caster->state.get() != RE::MagicCaster::State::kNone) {
                    return true;
                }
            }
            return false;
        }

        // Why the player cannot cast right now (nullptr = safe). These are the states in which
        // a forced cast fights the behaviour graph / character controller (floating, sliding).
        // a_isCast = false for equip / use actions (items, favorited spells to hand): only the
        // states in which even equipping is unsafe are checked then.
        const char* BlockReason(RE::PlayerCharacter* a_player, bool a_isCast)
        {
            const auto& s = Settings::Get();
            auto* st = a_player->AsActorState();
            if (a_player->IsInKillMove() || GraphBool(a_player, "bIsSynced")) {
                return "in a killmove or paired animation";
            }
            if (a_player->IsInRagdollState() || st->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal) {
                return "ragdolled or knocked down";
            }
            if (!a_isCast) {
                return nullptr;
            }
            if (st->actorState2.staggered || GraphBool(a_player, "IsStaggering") || GraphBool(a_player, "IsRecoiling")) {
                return "staggered";
            }
            if (s.blockMidair && (a_player->IsInMidair() || GraphBool(a_player, "bInJumpState"))) {
                return "jumping or falling";
            }
            if (s.blockSwimming && st->IsSwimming()) {
                return "swimming";
            }
            if (s.blockMounted && a_player->IsOnMount()) {
                return "mounted";
            }
            if (s.blockSitting && st->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) {
                return "sitting, sleeping or using furniture";
            }
            if (VoiceBusy(a_player)) {
                return "already shouting";
            }
            if (s.blockAttacking && (st->actorState1.meleeAttackState != RE::ATTACK_STATE_ENUM::kNone || GraphBool(a_player, "IsAttacking") ||
                                        GraphBool(a_player, "IsCastingRight") || GraphBool(a_player, "IsCastingLeft"))) {
                return "attacking or casting";
            }
            return nullptr;
        }

        float GameSettingF(const char* a_name, float a_fallback)
        {
            if (auto* gs = RE::GameSettingCollection::GetSingleton()) {
                if (auto* set = gs->GetSetting(a_name); set && set->GetType() == RE::Setting::Type::kFloat) {
                    return set->GetFloat();
                }
            }
            return a_fallback;
        }

        // How long to hold the shout so the engine charges the wanted word (same rule as the shout key).
        int HoldMsFor(int a_level)
        {
            const float t1 = GameSettingF("fShoutTime1", 0.2f);
            const float t2 = GameSettingF("fShoutTime2", 0.9f);
            if (a_level <= 0) {
                return std::clamp(static_cast<int>(t1 * 500.0f), 50, 120);
            }
            if (a_level == 1) {
                const float target = (t1 + 0.15f < t2) ? (t1 + 0.15f) : ((t1 + t2) * 0.5f);
                return std::clamp(static_cast<int>(target * 1000.0f), 100, 3000);
            }
            return std::clamp(static_cast<int>(t2 * 1000.0f) + 200, 150, 3000);
        }

        // Reusable synthetic ButtonEvent for driving Skyrim's own ShoutHandler::ProcessButton.
        RE::ButtonEvent* ShoutButtonEvent(float a_value, float a_heldSecs)
        {
            static RE::ButtonEvent* ev = nullptr;
            static std::uint32_t    keyCode = 0x2C;  // DIK_Z fallback
            auto* ue = RE::UserEvents::GetSingleton();
            if (!ue) {
                return nullptr;
            }
            if (!ev) {
                if (auto* cm = RE::ControlMap::GetSingleton()) {
                    const auto mapped = cm->GetMappedKey(ue->shout, RE::INPUT_DEVICE::kKeyboard);
                    if (mapped != 0xFF && mapped != static_cast<std::uint32_t>(-1)) {
                        keyCode = mapped;
                    }
                }
                ev = RE::ButtonEvent::Create(RE::INPUT_DEVICE::kKeyboard, ue->shout, keyCode, 0.0f, 0.0f);
            }
            if (ev) {
                // Refresh fields every call in case another input hook modified them in place.
                ev->SetUserEvent(ue->shout);
                ev->SetIDCode(keyCode);
                ev->next = nullptr;
                ev->GetRuntimeData().value = a_value;
                ev->GetRuntimeData().heldDownSecs = a_heldSecs;
            }
            return ev;
        }

        bool SendShoutButton(float a_value, float a_heldSecs, bool a_forceRelease = false)
        {
            auto* controls = RE::PlayerControls::GetSingleton();
            auto* handler = controls ? controls->shoutHandler : nullptr;
            auto* ev = ShoutButtonEvent(a_value, a_heldSecs);
            if (!handler || !ev) {
                return false;
            }
            if (!a_forceRelease && (!handler->IsInputEventHandlingEnabled() || !handler->CanProcess(ev))) {
                return false;
            }
            handler->ProcessButton(ev, std::addressof(controls->data));
            return true;
        }

        void RestoreVoice(RE::FormID a_prevID, RE::FormID a_shoutID, int a_tries)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !a_prevID || a_prevID == a_shoutID) {
                return;
            }
            if (VoiceBusy(player) && a_tries > 0) {
                After(300, [=]() { RestoreVoice(a_prevID, a_shoutID, a_tries - 1); });
                return;
            }
            auto* cur = player->GetActorRuntimeData().selectedPower;
            if (cur && cur->GetFormID() != a_shoutID) {
                return;  // player changed it meanwhile
            }
            auto* prev = RE::TESForm::LookupByID(a_prevID);
            auto* eqm = RE::ActorEquipManager::GetSingleton();
            if (!prev || !eqm) {
                return;
            }
            if (auto* sh = prev->As<RE::TESShout>()) {
                eqm->EquipShout(player, sh);
            } else if (auto* sp = prev->As<RE::SpellItem>()) {
                eqm->EquipSpell(player, sp, sp->GetEquipSlot());
            }
        }

        // Engine shout path: equip to the voice slot and feed a synthetic Shout button press/hold/release
        // directly to PlayerControls::shoutHandler->ProcessButton, the exact path used by Z / RB.
        // The engine starts the voice MagicCaster, plays the shout animation and words of power,
        // applies movement-shout motion (e.g. Whirlwind Sprint), and sets the normal cooldown.
        // Returns the ms the shout keeps the lock, or -1 if it did not start.
        int UseShoutAnimated(RE::PlayerCharacter* a_player, RE::TESShout* a_shout, int a_level)
        {
            auto* eqm = RE::ActorEquipManager::GetSingleton();
            if (!eqm) {
                return -1;
            }
            auto*      prevForm = a_player->GetActorRuntimeData().selectedPower;
            const auto prevID = prevForm ? prevForm->GetFormID() : 0;
            const auto shoutID = a_shout->GetFormID();
            eqm->EquipShout(a_player, a_shout);
            constexpr int kEquipDelayMs = 60;
            const int     hold = HoldMsFor(a_level);
            const auto    serial = ++g_lock.shoutSerial;
            const bool    restore = Settings::Get().restoreVoiceSlot;
            // Give the equip a moment to land on selectedPower before pressing Shout.
            After(kEquipDelayMs, [=]() {
                auto* p = RE::PlayerCharacter::GetSingleton();
                if (!p || p->IsDead() || serial != g_lock.shoutSerial || GameplayBlocked()) {
                    if (restore) {
                        RestoreVoice(prevID, shoutID, 0);
                    }
                    return;
                }
                if (!SendShoutButton(1.0f, 0.0f)) {
                    logger::info("cast: {:08X} shout refused by ShoutHandler", shoutID);
                    Notify("Can't shout right now");
                    g_lock.busyUntil = Clock::now();
                    if (restore) {
                        RestoreVoice(prevID, shoutID, 0);
                    }
                    return;
                }
                // Optional mid-hold tick: ShoutHandler retries TryStartShout on IsHeld() if the
                // very first frame wasn't ready yet.
                if (hold > 120) {
                    const int mid = hold / 2;
                    After(mid, [=]() {
                        auto* pm = RE::PlayerCharacter::GetSingleton();
                        if (pm && !pm->IsDead() && serial == g_lock.shoutSerial && !GameplayBlocked()) {
                            SendShoutButton(1.0f, mid / 1000.0f);
                        }
                    });
                }
                After(hold, [=]() {
                    // Always send the Up event (with heldDownSecs > 0 so ButtonEvent::IsUp() is true)
                    // so ShoutHandler never stays stuck in a held state.
                    SendShoutButton(0.0f, std::max(hold / 1000.0f, 0.05f), true);
                    After(400, [=]() {
                        if (auto* p3 = RE::PlayerCharacter::GetSingleton()) {
                            auto* pr = p3->GetActorRuntimeData().currentProcess;
                            if (pr && pr->high && pr->high->voiceRecoveryTime > 0.0f) {
                                Hud::NoteShoutCooldown(pr->high->voiceRecoveryTime);
                            }
                        }
                        if (restore) {
                            RestoreVoice(prevID, shoutID, 15);
                        }
                    });
                });
            });
            return kEquipDelayMs + hold + 700;
        }

        const RE::BGSEquipSlot* HandSlot(bool a_left)
        {
            auto* dom = RE::BGSDefaultObjectManager::GetSingleton();
            return dom ? dom->GetObject<RE::BGSEquipSlot>(a_left ? RE::DEFAULT_OBJECT::kLeftHandEquip : RE::DEFAULT_OBJECT::kRightHandEquip) : nullptr;
        }

        // Favorited spell: equip to the chosen hand(s) like the Favorites menu does.
        int EquipSpellToHand(RE::PlayerCharacter* a_player, RE::SpellItem* a_spell)
        {
            auto* eqm = RE::ActorEquipManager::GetSingleton();
            if (!eqm) {
                return -1;
            }
            const int hand = Settings::Get().favoritesHand;
            if (hand == 0 || hand == 2) {
                eqm->EquipSpell(a_player, a_spell, HandSlot(false));
            }
            if (hand == 1 || hand == 2) {
                eqm->EquipSpell(a_player, a_spell, HandSlot(true));
            }
            return 0;
        }

        // Favorited inventory item: equip weapons / armour / ammo / torches / scrolls, use potions,
        // food, poisons and ingredients (the engine consumes those when "equipped").
        int UseItem(RE::PlayerCharacter* a_player, RE::TESForm* a_form)
        {
            auto* obj = a_form->As<RE::TESBoundObject>();
            auto* eqm = RE::ActorEquipManager::GetSingleton();
            if (!obj || !eqm) {
                return -1;
            }
            const auto id = obj->GetFormID();
            auto inv = a_player->GetInventory([id](RE::TESBoundObject& a_o) { return a_o.GetFormID() == id; });
            auto it = inv.find(obj);
            if (it == inv.end() || it->second.first <= 0) {
                Notify(std::format("No {} left", obj->GetName()));
                return -1;
            }
            // Prefer the favorited stack (keeps the right enchanted / tempered copy).
            RE::ExtraDataList* xList = nullptr;
            if (auto& entry = it->second.second; entry && entry->extraLists) {
                for (auto* xl : *entry->extraLists) {
                    if (xl && xl->HasType(RE::ExtraDataType::kHotkey)) {
                        xList = xl;
                        break;
                    }
                }
                if (!xList && !entry->extraLists->empty()) {
                    xList = entry->extraLists->front();
                }
            }
            const RE::BGSEquipSlot* slot = nullptr;
            if (auto* w = obj->As<RE::TESObjectWEAP>()) {
                const auto t = w->GetWeaponType();
                const bool oneHanded = t == RE::WEAPON_TYPE::kHandToHandMelee || t == RE::WEAPON_TYPE::kOneHandSword || t == RE::WEAPON_TYPE::kOneHandDagger ||
                                       t == RE::WEAPON_TYPE::kOneHandAxe || t == RE::WEAPON_TYPE::kOneHandMace;
                if (oneHanded) {
                    slot = HandSlot(Settings::Get().favoritesHand == 1);
                }
            } else if (obj->Is(RE::FormType::Scroll)) {
                slot = HandSlot(Settings::Get().favoritesHand == 1);
            }
            eqm->EquipObject(a_player, obj, xList, 1, slot, true, false, true, false);
            return 0;
        }

        // Returns how long (ms, beyond the debounce) this cast keeps the lock; -1 = nothing was cast.
        int Execute(RE::FormID a_formID, Kind a_kind, bool a_favorite)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* form = RE::TESForm::LookupByID(a_formID);
            if (!player || !form || player->IsDead()) {
                return -1;
            }
            if (GameplayBlocked()) {
                logger::info("cast: {:08X} blocked (menu open or paused)", a_formID);
                return -1;
            }
            const auto& cfg = Settings::Get();
            const bool  isVoiceKind = a_kind == Kind::kShout || a_kind == Kind::kLesserPower || a_kind == Kind::kGreaterPower;
            const bool  equipVoiceOnly = cfg.equipOnlyVoice && isVoiceKind;
            const bool  equipOnly = a_kind == Kind::kItem || (a_favorite && a_kind == Kind::kSpell) || equipVoiceOnly ||
                                    (a_kind == Kind::kGreaterPower && !cfg.autoCastGreaterPowers);
            if (const char* why = BlockReason(player, !equipOnly)) {
                logger::info("cast: {} ({:08X}) blocked: {}", form->GetName(), a_formID, why);
                Notify(std::format("{}: can't cast while {}", form->GetName(), why));
                return -1;
            }
            logger::info("{}: {} ({:08X}) as {}{}", equipOnly ? "use" : "cast", form->GetName(), a_formID, KindName(a_kind), a_favorite ? " (favorite)" : "");
            switch (a_kind) {
            case Kind::kItem:
                return UseItem(player, form);
            case Kind::kShout:
                if (auto* shout = form->As<RE::TESShout>()) {
                    if (equipVoiceOnly) {
                        if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
                            eqm->EquipShout(player, shout);
                            Notify(std::format("{} ready on the shout key", shout->GetName()));
                            return 0;
                        }
                        return -1;
                    }
                    auto* pr = player->GetActorRuntimeData().currentProcess;
                    if (pr && pr->high && pr->high->voiceRecoveryTime > 0.0f) {
                        Notify(std::format("{} is not ready ({:.0f}s)", shout->GetName(), pr->high->voiceRecoveryTime));
                        return -1;
                    }
                    const int level = HighestUnlockedWord(shout);
                    if (level < 0) {
                        Notify(std::format("No words of {} unlocked", shout->GetName()));
                        return -1;
                    }
                    if (cfg.animatedShouts) {
                        return UseShoutAnimated(player, shout, level);
                    }
                    return UseShoutDirect(player, shout) ? 0 : -1;
                }
                return -1;
            case Kind::kLesserPower:
                if (auto* sp = form->As<RE::SpellItem>()) {
                    if (equipVoiceOnly) {
                        if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
                            eqm->EquipSpell(player, sp, sp->GetEquipSlot());
                            Notify(std::format("{} ready on the shout key", sp->GetName()));
                            return 0;
                        }
                        return -1;
                    }
                    return CastInstant(player, sp, true) ? 0 : -1;
                }
                return -1;
            case Kind::kGreaterPower:
                if (auto* sp = form->As<RE::SpellItem>()) {
                    if (equipVoiceOnly) {
                        if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
                            eqm->EquipSpell(player, sp, sp->GetEquipSlot());
                            Notify(std::format("{} ready on the shout key", sp->GetName()));
                            return 0;
                        }
                        return -1;
                    }
                    return UseGreaterPower(player, sp) ? 0 : -1;
                }
                return -1;
            case Kind::kSpell:
                if (auto* sp = form->As<RE::SpellItem>()) {
                    if (a_favorite) {
                        return EquipSpellToHand(player, sp);
                    }
                    if (sp->GetCastingType() == RE::MagicSystem::CastingType::kConcentration) {
                        if (auto* eqm = RE::ActorEquipManager::GetSingleton()) {
                            eqm->EquipSpell(player, sp, nullptr);  // default slot (right hand)
                        }
                        return 0;
                    }
                    return CastInstant(player, sp, true) ? 0 : -1;
                }
                return -1;
            }
            return -1;
        }

        void ScheduleRetry();

        void Request(RE::FormID a_formID, Kind a_kind, bool a_favorite)
        {
            const auto now = Clock::now();
            if (now < g_lock.busyUntil) {
                if (g_lock.havePending) {
                    logger::info("cast: {:08X} dropped (one cast already queued)", a_formID);
                    return;
                }
                g_lock.havePending = true;
                g_lock.pendingID = a_formID;
                g_lock.pendingKind = a_kind;
                g_lock.pendingFav = a_favorite;
                logger::info("cast: {:08X} queued (previous cast still running)", a_formID);
                ScheduleRetry();
                return;
            }
            const int extra = Execute(a_formID, a_kind, a_favorite);
            if (extra >= 0) {
                g_lock.busyUntil = Clock::now() + std::chrono::milliseconds(static_cast<int>(Settings::Get().castDebounceMs) + extra);
            }
        }

        void ScheduleRetry()
        {
            if (g_lock.retryScheduled) {
                return;
            }
            g_lock.retryScheduled = true;
            const auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(g_lock.busyUntil - Clock::now()).count();
            After(static_cast<int>(std::max<long long>(wait, 0)) + 5, []() {
                g_lock.retryScheduled = false;
                if (!g_lock.havePending) {
                    return;
                }
                if (Clock::now() < g_lock.busyUntil) {
                    ScheduleRetry();
                    return;
                }
                g_lock.havePending = false;
                Request(g_lock.pendingID, g_lock.pendingKind, g_lock.pendingFav);
            });
        }
    }

    void Use(RE::FormID a_formID, Kind a_kind, bool a_favorite)
    {
        Hud::Poke();
        Request(a_formID, a_kind, a_favorite);
    }
}
