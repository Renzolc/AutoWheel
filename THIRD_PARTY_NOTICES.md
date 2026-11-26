# Third-party notices

AutoWheel is licensed GPL-3.0-or-later (see `LICENSE` / `LICENSE.txt`, `COPYRIGHT.md`). These components keep their own licenses:

- **CommonLibSSE-NG** (https://github.com/alandtse/CommonLibSSE-NG) version 16.7.0, is statically linked. It is licensed GPL-3.0-or-later with its Modding Exception and GPL-3.0 Linking Exception; see its `COPYING.txt` and `EXCEPTIONS.md`. The exact copy the plugin was built against is bundled in the source download as `external/CommonLibSSE-NG` (not kept in the git repository because of its size).
- **Magelight UI public API header** `thirdparty/MagelightUI_API.h` (https://github.com/Severause/MagelightUI), MIT, see `thirdparty/MagelightUI-LICENSE.txt`. Also `thirdparty/MagelightUI_Mod.h` (same source, MIT), with one local change: the `= {}` default argument on `MagelightMod::createView`'s `opts` parameter is removed so it compiles under clang-cl. Magelight UI itself is a separate runtime dependency, not redistributed.
- **SKSE Menu Framework** (https://www.nexusmods.com/skyrimspecialedition/mods/120352) is a separate runtime dependency, reached only through its exported C functions by name. No SKSE Menu Framework source or header is included.
- **spdlog**, **fmt**, **nlohmann/json** (MIT), pulled in through CommonLibSSE-NG's dependencies.
