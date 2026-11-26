// Renzo-AutoWheel - radial quick-cast wheel for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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

#include "Serialization.h"
#include "Layout.h"

namespace AW::Serialization
{
    namespace
    {
        constexpr std::uint32_t kUniqueID = 'RAWL';
        constexpr std::uint32_t kLayout = 'LAYT';
        constexpr std::uint32_t kLayoutVersion = 1;

        void WriteRefs(SKSE::SerializationInterface* a_intfc, const std::vector<FormRef>& a_refs)
        {
            std::vector<RE::FormID> ids;
            for (const auto& r : a_refs) {
                if (auto* f = r.Resolve()) {
                    ids.push_back(f->GetFormID());
                }
            }
            const auto n = static_cast<std::uint32_t>(ids.size());
            a_intfc->WriteRecordData(n);
            for (const auto id : ids) {
                a_intfc->WriteRecordData(id);
            }
        }

        std::vector<FormRef> ReadRefs(SKSE::SerializationInterface* a_intfc)
        {
            std::vector<FormRef> out;
            std::uint32_t        n = 0;
            if (!a_intfc->ReadRecordData(n) || n > 4096) {
                return out;
            }
            for (std::uint32_t i = 0; i < n; ++i) {
                RE::FormID oldID = 0, newID = 0;
                if (!a_intfc->ReadRecordData(oldID)) {
                    break;
                }
                if (a_intfc->ResolveFormID(oldID, newID)) {  // skips forms whose plugin was removed
                    if (auto ref = FormRef::From(RE::TESForm::LookupByID(newID))) {
                        out.push_back(*ref);
                    }
                }
            }
            return out;
        }

        void OnSave(SKSE::SerializationInterface* a_intfc)
        {
            std::scoped_lock l(Layouts::Lock());
            if (!a_intfc->OpenRecord(kLayout, kLayoutVersion)) {
                logger::error("co-save: could not open layout record");
                return;
            }
            WriteRefs(a_intfc, Layouts::PerSave().pinned);
            WriteRefs(a_intfc, Layouts::PerSave().excluded);
        }

        void OnLoad(SKSE::SerializationInterface* a_intfc)
        {
            std::uint32_t type, version, length;
            std::scoped_lock l(Layouts::Lock());
            Layouts::PerSave().Clear();
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type == kLayout && version == kLayoutVersion) {
                    Layouts::PerSave().pinned = ReadRefs(a_intfc);
                    Layouts::PerSave().excluded = ReadRefs(a_intfc);
                } else {
                    logger::warn("co-save: skipping unknown record {:08X} v{}", type, version);
                }
            }
            logger::info("co-save: per-save layout {} pinned, {} excluded", Layouts::PerSave().pinned.size(), Layouts::PerSave().excluded.size());
        }

        void OnRevert(SKSE::SerializationInterface*)
        {
            std::scoped_lock l(Layouts::Lock());
            Layouts::PerSave().Clear();
        }
    }

    void Install()
    {
        auto* s = SKSE::GetSerializationInterface();
        s->SetUniqueID(kUniqueID);
        s->SetSaveCallback(OnSave);
        s->SetLoadCallback(OnLoad);
        s->SetRevertCallback(OnRevert);
    }
}
