#pragma once

namespace AW::Wheel
{
    void Install();  // registers SMF HUD + input callbacks
    void Close();    // closes without casting (settings page opening, etc.)

    // Options-menu key capture (used by the SMF page): the next key / gamepad button pressed
    // in gameplay within 15 s becomes the "Open options menu" bind. Esc cancels.
    enum class Capture { kNone, kKeyboard, kGamepad };
    void        ArmCapture(Capture a_what);
    Capture     Capturing();
    std::string LastCaptureMessage();
}
