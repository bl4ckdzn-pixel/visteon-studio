// Passive 5532 LS graphics check in a RAM-only test guest. Use the four
// stock IGDT scenes, never substitute a form or handle credentials.
#ifndef JETTA_UI23_PASSIVE_H
#define JETTA_UI23_PASSIVE_H
#include "ui23_display.h"
#include "ui23_park_touch.h"

template<class Page, class Manager>
void Ui23PassiveShow(Manager* pages, uint8_t id) {
    if (Ui23ProtectedIndex(id) < 0 || pages->FindPage(id)) return;
    // Do not displace an unrelated popup or draw over parking. Remain
    // vetoed if the original controller cannot present its notification.
    const int layer = id == 0xe8 ? 15 : 26;
    if (pages->GetLayerScreen(layer) != IGDT_SCREEN_NONE ||
        pages->IsScreenShown(UI23_OPS_SCREEN)) return;
    // No input controls, text entry model or interaction with the verifier.
    Page* scene = new Page(id);
    scene->Start();
}

template<class Manager, class Display>
void Ui23PassiveTick(Manager* pages, Display* display) {
    // In the public build the lock report can precede the main page and
    // may never be followed by a ShowPage request. No inference from time,
    // audio, framebuffer pixels, or a missing/unknown status.
    const int lock = display->GetSafeCodeLockState();
    if (lock == 1 && !display->ScreenOffEnabled() &&
        pages->GetBaseScreen() != IGDT_SCREEN_NONE &&
        !pages->IsScreenShown(UI23_OPS_SCREEN) &&
        pages->GetLayerScreen(15) == IGDT_SCREEN_NONE &&
        pages->GetLayerScreen(26) == IGDT_SCREEN_NONE) {
        pages->ShowPage(0xe8);
    } else if (lock == 0 && display->GetTopPopPage() == Display::kPopPageCount &&
               pages->IsScreenShown(0xe8) && pages->GetLayerScreen(26) == IGDT_SCREEN_NONE) {
        // Only retire the passive presentation. A separate fresh poll
        // checks OEM state, active layers, OPS and the vehicle stream.
        pages->ClosePage(0xe8);
    }
}

template<class Manager>
bool Ui23PassiveVisible(Manager* pages) {
    return pages->GetLayerScreen(15) == 0xe8 ||
           Ui23ProtectedIndex(pages->GetLayerScreen(26)) >= 0;
}
#endif
