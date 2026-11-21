#pragma once

namespace AW::Hud
{
    void Draw();                         // render thread, from the SMF HUD callback
    void Poke();                         // show the widget again (wheel used, item cast)
    void NoteShoutCooldown(float a_sec); // full length of the cooldown just applied
}
