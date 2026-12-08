AutoWheel - radial quick-cast wheel for Skyrim Special Edition / Anniversary Edition (1.7.104)
Copyright (C) 2026 Renzo

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.

LICENSE
  GPL-3.0-or-later. The full, unmodified GNU General Public License v3 text is in
  LICENSE.txt (official page: https://www.gnu.org/licenses/gpl-3.0.html).
  This covers the SKSE plugin (SKSE/Plugins/AutoWheel.dll), its source and the
  settings page (Magelight/AutoWheel/settings/).

USES
  - CommonLibSSE-NG 16.7.0 (https://github.com/alandtse/CommonLibSSE-NG), GPL-3.0-or-later
    with its modding exception. The exact copy the plugin was built against is included as
    Source/external/CommonLibSSE-NG.
  - Magelight UI API headers by Severause (MIT, Source/thirdparty/, license in
    Source/thirdparty/MagelightUI-LICENSE.txt). Magelight UI and SKSE Menu Framework are
    separate runtime mods and are not included.
  - spdlog, fmt, nlohmann/json (MIT) through CommonLibSSE-NG's dependencies.
  See Source/THIRD_PARTY_NOTICES.md.

SOURCE CODE
  The complete corresponding source of this release is included:
  - in the Source/ folder of the main download, and
  - in the optional file AutoWheel-<version>-source.zip on the mod page's Files tab.
  It contains the CMake project (CMakeLists.txt, vcpkg.json manifest, build.sh), src/,
  thirdparty/, the settings page (dist/Magelight/...), the Address Library ID check
  (tools/iddb_check.py, tools/used_functions.txt) and the CommonLibSSE-NG source under
  external/.

BUILDING
  ./build.sh  (clang-cl + lld-link with an xwin MSVC sysroot and the vcpkg packages listed
  in vcpkg.json, triplet x64-windows-clangcl; set XWIN_SYSROOT and VCPKG_INSTALLED_DIR as
  needed - the bundled external/CommonLibSSE-NG is used automatically). On Windows,
  configure the same CMakeLists.txt with MSVC or clang-cl and
  -DCOMMONLIB_PATH=external/CommonLibSSE-NG. See README.md, section "Build".

INSTALLING
  Install the main file with Vortex or Mod Organizer 2 as usual. The game uses
  SKSE/Plugins/AutoWheel.dll and Magelight/AutoWheel/settings/.
  LICENSE.txt, README.txt and Source/ are documentation only; the game ignores them.

REQUIREMENTS
  Required:
  - SKSE64 (Skyrim Script Extender) 2.3.1+ (for Skyrim 1.7.104)
  - Address Library for SKSE Plugins (all-in-one AE, includes 1.7.104)
  - SKSE Menu Framework 3.0+ (draws the wheel and the AutoWheel > Settings page)
  Optional:
  - Magelight UI 1.1+ (Magelight host 0.30.1+): full options menu page
  - SkyUI 5.2+ or a SkyUI-based menu skin: hide wheel entries in the Favorites/Magic menus
  - Campfire: place favorited tents and kits from the wheel (not a master)
  No ESP, no masters. DLC: none required (Dawnguard/Dragonborn shouts and powers are picked up if present).

RENAMED IN 0.2.5
  This mod was called Renzo-AutoWheel up to 0.2.4. 0.2.5 uses SKSE/Plugins/AutoWheel.dll,
  Magelight/AutoWheel/settings/ and AutoWheel.log. Remove the old Renzo-AutoWheel mod
  (SKSE/Plugins/Renzo-AutoWheel.dll) when installing 0.2.5 so the wheel does not load twice.
  Your settings and layouts move automatically on the first launch from
  My Games/Skyrim Special Edition/SKSE/Renzo-AutoWheel/ to .../SKSE/AutoWheel/.
