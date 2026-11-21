#pragma once

namespace AW::MenuHider
{
    // Display-only hiding of wheel entries in the Favorites and Magic menus (SkyUI layouts).
    // A list data processor is added to the menu's SkyUI item list; it sets filterFlag = 0 on
    // entries that are on the wheel, which SkyUI's own category filter then leaves out. Nothing
    // is unfavorited or removed: the engine rebuilds the entries every time the menu opens, so
    // turning the option off (or taking an entry off the wheel) restores it on the next open.
    void Install();
}
