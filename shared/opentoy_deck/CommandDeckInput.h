#pragma once
// SPDX-License-Identifier: MIT
/**
 * Modular Retro Command Deck input abstraction, calibration, disconnect/timeout fail-safe,
 * and logical channel mapping for:
 *   - 3x Arduino Modulino Knob (ABX00107)
 *   - 1x Adafruit Mini I2C Gamepad QT (#5743, seesaw)
 *   - 1x Reserved SparkFun Qwiic Joystick (COM-15168)
 *
 * Pure transport-independent C++17: emits safe normalized intents and NEVER directly enables
 * servo/actuator power or motion unless explicitly armed after qualified wiring.
 */

#include <cmath>
#include <cstdint>
#include <cstddef>

namespace opentoy_deck {

static constexpr size_t NUM_KNOBS = 3U;
static constexpr uint32_t DEFAULT_STALE_TIMEOUT_MS = 250U;

struct AnalogAxisCalibration {
    uint16_t rawMin = 0U;
    uint16_t rawCenter = 512U;
    uint16_t rawMax = 1023U;
    float deadzone = 0.08f; // normalized fraction [0, 0.45]
    bool invert = false;
};

inline float normalizeCalibratedAxis(uint16_t raw, const AnalogAxisCalibration &cal) {
    if (cal.rawMax <= cal.rawMin) return 0.0f;
    float norm = 0.0f;
    if (raw >= cal.rawCenter) {
        const float span = static_cast<float>(cal.rawMax - cal.rawCenter);
        norm = (span > 1.0f) ? (static_cast<float>(raw - cal.rawCenter) / span) : 0.0f;
    } else {
        const float span = static_cast<float>(cal.rawCenter - cal.rawMin);
        norm = (span > 1.0f) ? -(static_cast<float>(cal.rawCenter - raw) / span) : 0.0f;
    }
    if (norm > 1.0f) norm = 1.0f;
    if (norm < -1.0f) norm = -1.0f;
    if (cal.invert) norm = -norm;

    const float dz = (cal.deadzone < 0.0f) ? 0.0f : ((cal.deadzone > 0.45f) ? 0.45f : cal.deadzone);
    const float mag = std::fabs(norm);
    if (mag <= dz) return 0.0f;
    const float rescaled = (mag - dz) / (1.0f - dz);
    return (norm < 0.0f) ? -rescaled : rescaled;
}

struct ModulinoKnobSample {
    bool connected = false;
    uint32_t timestampMs = 0U;
    int16_t rawPosition = 0;
    bool pressed = false;
};

struct Gamepad5743Sample {
    bool connected = false;
    uint32_t timestampMs = 0U;
    uint16_t joyX = 512U; // 0..1023
    uint16_t joyY = 512U; // 0..1023
    uint32_t buttonMask = 0U; // A/B/X/Y/SELECT/START bits
};

struct QwiicJoystickSample {
    bool fitted = false; // reserved bay; false until owner installs hardware
    bool connected = false;
    uint32_t timestampMs = 0U;
    uint16_t joyX = 512U;
    uint16_t joyY = 512U;
    bool buttonPressed = false;
};

struct DeckRawSnapshot {
    ModulinoKnobSample knobs[NUM_KNOBS]{};
    Gamepad5743Sample gamepad{};
    QwiicJoystickSample reservedJoystick{};
    bool hardwareActuationQualified = false;
    bool actuationRequested = false;
};

struct DeckCalibrationConfig {
    AnalogAxisCalibration gamepadX{};
    AnalogAxisCalibration gamepadY{};
    AnalogAxisCalibration joystickX{};
    AnalogAxisCalibration joystickY{};
    float knobScale[NUM_KNOBS] = {1.0f, 1.0f, 1.0f};
    uint32_t staleTimeoutMs = DEFAULT_STALE_TIMEOUT_MS;
};

struct DeckCommandIntent {
    float primaryPan = 0.0f;      // [-1, 1], driven by reserved joystick X if active else gamepad X
    float primaryTilt = 0.0f;     // [-1, 1], driven by reserved joystick Y if active else gamepad Y
    float secondaryPan = 0.0f;    // [-1, 1], driven by gamepad X
    float secondaryTilt = 0.0f;   // [-1, 1], driven by gamepad Y
    int32_t knobDetentDeltas[NUM_KNOBS] = {0, 0, 0};
    bool knobPressed[NUM_KNOBS] = {false, false, false};
    uint32_t activeButtons = 0U;
    bool anySourceHealthy = false;
    bool failSafeNeutral = true;
    bool actuationArmed = false;  // stays false until qualified actuator bus + explicit request
    uint8_t connectedKnobs = 0U;
    bool gamepadHealthy = false;
    bool joystickHealthy = false;
};

class CommandDeckController {
public:
    explicit CommandDeckController(const DeckCalibrationConfig &cfg = DeckCalibrationConfig{})
        : cfg_(cfg) {}

    void setCalibration(const DeckCalibrationConfig &cfg) { cfg_ = cfg; }

    void resetSafe() {
        for (size_t i = 0; i < NUM_KNOBS; ++i) {
            knobInit_[i] = false;
            lastKnobPos_[i] = 0;
        }
    }

    DeckCommandIntent update(const DeckRawSnapshot &raw, uint32_t nowMs) {
        DeckCommandIntent out{};
        out.actuationArmed = raw.hardwareActuationQualified && raw.actuationRequested;

        for (size_t i = 0; i < NUM_KNOBS; ++i) {
            const ModulinoKnobSample &k = raw.knobs[i];
            const bool fresh = k.connected && ((nowMs - k.timestampMs) <= cfg_.staleTimeoutMs);
            if (!fresh) {
                knobInit_[i] = false;
                out.knobDetentDeltas[i] = 0;
                out.knobPressed[i] = false;
                continue;
            }
            out.connectedKnobs++;
            out.anySourceHealthy = true;
            if (!knobInit_[i]) {
                knobInit_[i] = true;
                lastKnobPos_[i] = k.rawPosition;
                out.knobDetentDeltas[i] = 0;
            } else {
                const int16_t rawDelta = static_cast<int16_t>(
                    static_cast<uint16_t>(k.rawPosition) - static_cast<uint16_t>(lastKnobPos_[i]));
                lastKnobPos_[i] = k.rawPosition;
                const float scaled = static_cast<float>(rawDelta) * cfg_.knobScale[i];
                out.knobDetentDeltas[i] = static_cast<int32_t>(std::lround(scaled));
            }
            out.knobPressed[i] = k.pressed;
        }

        const bool gpFresh =
            raw.gamepad.connected && ((nowMs - raw.gamepad.timestampMs) <= cfg_.staleTimeoutMs);
        if (gpFresh) {
            out.gamepadHealthy = true;
            out.anySourceHealthy = true;
            out.secondaryPan = normalizeCalibratedAxis(raw.gamepad.joyX, cfg_.gamepadX);
            out.secondaryTilt = normalizeCalibratedAxis(raw.gamepad.joyY, cfg_.gamepadY);
            out.activeButtons = raw.gamepad.buttonMask;
        }

        const bool jsFresh = raw.reservedJoystick.fitted &&
                             raw.reservedJoystick.connected &&
                             ((nowMs - raw.reservedJoystick.timestampMs) <= cfg_.staleTimeoutMs);
        if (jsFresh) {
            out.joystickHealthy = true;
            out.anySourceHealthy = true;
            out.primaryPan = normalizeCalibratedAxis(raw.reservedJoystick.joyX, cfg_.joystickX);
            out.primaryTilt = normalizeCalibratedAxis(raw.reservedJoystick.joyY, cfg_.joystickY);
            if (raw.reservedJoystick.buttonPressed) {
                out.activeButtons |= (1UL << 16U);
            }
        } else if (gpFresh) {
            out.primaryPan = out.secondaryPan;
            out.primaryTilt = out.secondaryTilt;
        }

        if (!out.anySourceHealthy) {
            out.primaryPan = 0.0f;
            out.primaryTilt = 0.0f;
            out.secondaryPan = 0.0f;
            out.secondaryTilt = 0.0f;
            out.activeButtons = 0U;
            out.failSafeNeutral = true;
            out.actuationArmed = false;
        } else {
            out.failSafeNeutral = false;
        }

        return out;
    }

private:
    DeckCalibrationConfig cfg_;
    bool knobInit_[NUM_KNOBS] = {false, false, false};
    int16_t lastKnobPos_[NUM_KNOBS] = {0, 0, 0};
};

} // namespace opentoy_deck
