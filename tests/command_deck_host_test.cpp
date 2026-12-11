// Host regression suite for OpenToy Retro Command Deck input abstraction.
#include <cassert>
#include <cmath>
#include <cstdio>

#include "../shared/opentoy_deck/CommandDeckInput.h"

using namespace opentoy_deck;

int main() {
    // 1. Fail-safe neutral when all controllers are disconnected or actuation unqualified.
    CommandDeckController deck;
    DeckRawSnapshot empty{};
    empty.actuationRequested = true; // Must NOT arm when unqualified & disconnected.
    const DeckCommandIntent rEmpty = deck.update(empty, 1000U);
    assert(rEmpty.failSafeNeutral);
    assert(!rEmpty.actuationArmed);
    assert(rEmpty.primaryPan == 0.0f && rEmpty.primaryTilt == 0.0f);
    assert(rEmpty.connectedKnobs == 0U && !rEmpty.gamepadHealthy && !rEmpty.joystickHealthy);

    // 2. Active gamepad QT #5743 + 3 Modulino Knobs with calibration/deadzone.
    DeckRawSnapshot snap{};
    snap.knobs[0] = {true, 1100U, 100, false};
    snap.knobs[1] = {true, 1100U, -10, true};
    snap.knobs[2] = {true, 1100U, 32767, false};
    snap.gamepad = {true, 1100U, 520U, 1023U, 0x05U};
    snap.reservedJoystick.fitted = false;
    snap.hardwareActuationQualified = false;
    snap.actuationRequested = true;

    const DeckCommandIntent rInit = deck.update(snap, 1120U);
    assert(!rInit.failSafeNeutral);
    assert(!rInit.actuationArmed); // hardwareActuationQualified == false still blocks actuation
    assert(rInit.connectedKnobs == 3U && rInit.gamepadHealthy && !rInit.joystickHealthy);
    assert(std::fabs(rInit.primaryPan) < 1e-5f); // within default 8% deadzone (520 vs 512)
    assert(std::fabs(rInit.primaryTilt - 1.0f) < 1e-4f);
    assert(rInit.knobDetentDeltas[0] == 0 && rInit.knobPressed[1]);

    // 3. Knob rollover + reserved COM-15168 priority when fitted & connected.
    snap.knobs[0] = {true, 1200U, 103, false};
    snap.knobs[2] = {true, 1200U, -32767, false}; // +2 wrap from +32767
    snap.gamepad.timestampMs = 1200U;
    snap.reservedJoystick = {true, true, 1200U, 0U, 512U, true};
    snap.hardwareActuationQualified = true;
    const DeckCommandIntent rJoy = deck.update(snap, 1210U);
    assert(rJoy.actuationArmed);
    assert(rJoy.joystickHealthy);
    assert(std::fabs(rJoy.primaryPan + 1.0f) < 1e-4f);
    assert(rJoy.knobDetentDeltas[0] == 3);
    assert(rJoy.knobDetentDeltas[2] == 2);
    assert((rJoy.activeButtons & (1UL << 16U)) != 0U);

    // 4. Stale controller timeout returns cleanly to neutral.
    const DeckCommandIntent rStale = deck.update(snap, 1600U); // > 250 ms old
    assert(rStale.failSafeNeutral);
    assert(!rStale.actuationArmed);
    assert(rStale.connectedKnobs == 0U && !rStale.gamepadHealthy && !rStale.joystickHealthy);

    std::printf("PASS: all CommandDeckInput host calibration/failsafe/rollover checks passed\n");
    return 0;
}
