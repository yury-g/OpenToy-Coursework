#pragma once
/**
 * Portable state machine and active-LOW button debouncer for the
 * Seeed Studio reTerminal E1002 Delsarte Eyes Peeking Loop.
 *
 * Zero Arduino/ESP32 dependencies so the exact same logic runs both on
 * ESP32-S3 firmware and in host-side C++17 verification tests.
 */

#include <stdint.h>

namespace delsarte {

// Verified reTerminal E1002 top user buttons (active-LOW, INPUT_PULLUP + RTC pull-up).
// GPIO 3 is independently verified in both Seeed E1002 documentation and the owner's
// recovered ESPHome air-quality configuration (GPIO3, INPUT_PULLUP, inverted: true).
static constexpr int PIN_BTN_GREEN = 3;    // Primary: Toggle Provenance <-> Return to artwork
static constexpr int PIN_BTN_WHITE_L = 4;  // Pause / Resume loop (or Return from provenance)
static constexpr int PIN_BTN_WHITE_R = 5;  // Next pose (or Return from provenance)
static constexpr bool BTN_ACTIVE_LOW = true;

static constexpr uint32_t DEFAULT_DEBOUNCE_MS = 40U;
static constexpr uint16_t MIN_SAFE_HOLD_SECONDS = 60U;
static constexpr uint32_t LOOP_RTC_MAGIC = 0xE1002D93U; // v2.1.0 clockwise 10-step timeline state
static constexpr uint8_t DEFAULT_TIMELINE_START_INDEX = 0; // Step 0 -> Center (asset index 4, Normo-normal)
static constexpr uint8_t DEFAULT_CENTER_GAZE_INDEX = 4;    // Normo-normal center (prior 13/17)

enum class WakeEvent : uint8_t {
    ColdBoot = 0,
    Timer,
    BtnGreenProvenance,
    BtnWhiteLPause,
    BtnWhiteRNext,
    BtnPrev,
    BtnUnknown
};

struct LoopState {
    uint32_t magic;
    uint8_t timelineIndex; // 0..timelineLength-1 (10-entry clockwise timeline)
    uint8_t artworkIndex;  // resolved unique gaze index 0..artworkCount-1 (timeline[timelineIndex])
    bool showingProvenance;
    bool paused;
    uint32_t renderCount;
};

struct StepOutcome {
    uint8_t frameToDisplay;
    bool needsRefresh;
    bool enableTimerWake;
    uint16_t holdSeconds;
    const char *actionLabel;
};

/**
 * Software debouncer for active-LOW tactile switches (rawHigh == false means pressed).
 */
class ActiveLowDebouncer {
public:
    explicit ActiveLowDebouncer(uint32_t debounceMs = DEFAULT_DEBOUNCE_MS)
        : debounceMs_(debounceMs),
          lastRawPressed_(false),
          stablePressed_(false),
          lastChangeMs_(0),
          pressedEdge_(false) {}

    void reset(bool rawHigh, uint32_t nowMs) {
        const bool rawPressed = BTN_ACTIVE_LOW ? !rawHigh : rawHigh;
        lastRawPressed_ = rawPressed;
        stablePressed_ = rawPressed;
        lastChangeMs_ = nowMs;
        pressedEdge_ = false;
    }

    // Feed a raw GPIO sample (true = HIGH/released, false = LOW/pressed).
    // Returns true on the debounced rising press edge.
    bool update(bool rawHigh, uint32_t nowMs) {
        pressedEdge_ = false;
        const bool rawPressed = BTN_ACTIVE_LOW ? !rawHigh : rawHigh;
        if (rawPressed != lastRawPressed_) {
            lastRawPressed_ = rawPressed;
            lastChangeMs_ = nowMs;
        } else if (rawPressed != stablePressed_) {
            if ((nowMs - lastChangeMs_) >= debounceMs_) {
                stablePressed_ = rawPressed;
                if (stablePressed_) {
                    pressedEdge_ = true;
                }
            }
        }
        return pressedEdge_;
    }

    bool isPressed() const { return stablePressed_; }
    bool isStableReleased(uint32_t nowMs) const {
        return !stablePressed_ && !lastRawPressed_ && ((nowMs - lastChangeMs_) >= debounceMs_);
    }

private:
    uint32_t debounceMs_;
    bool lastRawPressed_;
    bool stablePressed_;
    uint32_t lastChangeMs_;
    bool pressedEdge_;
};

inline WakeEvent decodeExt1Mask(uint64_t ext1Mask) {
    if (ext1Mask & (1ULL << PIN_BTN_GREEN)) {
        return WakeEvent::BtnGreenProvenance;
    }
    if (ext1Mask & (1ULL << PIN_BTN_WHITE_L)) {
        return WakeEvent::BtnWhiteLPause;
    }
    if (ext1Mask & (1ULL << PIN_BTN_WHITE_R)) {
        return WakeEvent::BtnWhiteRNext;
    }
    return WakeEvent::BtnUnknown;
}

inline StepOutcome stepDelsarteLoop(
    LoopState &st,
    WakeEvent ev,
    const uint8_t *timeline,
    uint8_t timelineLength,
    uint8_t artworkCount,
    uint8_t provenanceIndex,
    uint16_t requestedHoldSeconds) {

    const uint16_t safeHold = (requestedHoldSeconds < MIN_SAFE_HOLD_SECONDS)
                                  ? MIN_SAFE_HOLD_SECONDS
                                  : requestedHoldSeconds;

    if (artworkCount == 0 || timeline == nullptr || timelineLength == 0) {
        return StepOutcome{provenanceIndex, false, false, safeHold, "error_empty_pack"};
    }

    auto resolveArtwork = [&](uint8_t tlIdx) -> uint8_t {
        const uint8_t a = timeline[tlIdx % timelineLength];
        return (a < artworkCount) ? a : 0U;
    };

    // Cold boot or uninitialized/corrupt RTC state -> start cleanly at timeline step 0 (CENTER, no labels)
    if (ev == WakeEvent::ColdBoot || st.magic != LOOP_RTC_MAGIC || st.timelineIndex >= timelineLength) {
        st.magic = LOOP_RTC_MAGIC;
        st.timelineIndex = DEFAULT_TIMELINE_START_INDEX;
        st.artworkIndex = resolveArtwork(st.timelineIndex);
        st.showingProvenance = false;
        st.paused = false;
        st.renderCount = 1;
        return StepOutcome{st.artworkIndex, true, true, safeHold, "cold_boot_center_gaze"};
    }

    st.artworkIndex = resolveArtwork(st.timelineIndex);

    switch (ev) {
        case WakeEvent::Timer:
            if (st.showingProvenance) {
                st.showingProvenance = false;
                st.renderCount++;
                return StepOutcome{
                    st.artworkIndex,
                    true,
                    !st.paused,
                    safeHold,
                    "provenance_auto_return_artwork"};
            }
            if (st.paused) {
                return StepOutcome{
                    st.artworkIndex,
                    false,
                    false,
                    safeHold,
                    "timer_ignored_while_paused"};
            }
            st.timelineIndex = static_cast<uint8_t>((st.timelineIndex + 1U) % timelineLength);
            st.artworkIndex = resolveArtwork(st.timelineIndex);
            st.renderCount++;
            return StepOutcome{
                st.artworkIndex,
                true,
                true,
                safeHold,
                "timer_advance_artwork"};

        case WakeEvent::BtnGreenProvenance:
            if (!st.showingProvenance) {
                st.showingProvenance = true;
                st.renderCount++;
                return StepOutcome{
                    provenanceIndex,
                    true,
                    true, // Auto-return after 60 s if untouched
                    safeHold,
                    "btn_green_show_provenance"};
            }
            st.showingProvenance = false;
            st.renderCount++;
            return StepOutcome{
                st.artworkIndex,
                true,
                !st.paused,
                safeHold,
                "btn_green_return_artwork"};

        case WakeEvent::BtnWhiteLPause:
            if (st.showingProvenance) {
                st.showingProvenance = false;
                st.renderCount++;
                return StepOutcome{
                    st.artworkIndex,
                    true,
                    !st.paused,
                    safeHold,
                    "btn_white_l_return_artwork"};
            }
            st.paused = !st.paused;
            // Preserve current e-paper image without wasting a full refresh cycle
            return StepOutcome{
                st.artworkIndex,
                false,
                !st.paused,
                safeHold,
                st.paused ? "btn_white_l_paused" : "btn_white_l_resumed"};

        case WakeEvent::BtnWhiteRNext:
            if (st.showingProvenance) {
                st.showingProvenance = false;
                st.renderCount++;
                return StepOutcome{
                    st.artworkIndex,
                    true,
                    !st.paused,
                    safeHold,
                    "btn_white_r_return_artwork"};
            }
            st.timelineIndex = static_cast<uint8_t>((st.timelineIndex + 1U) % timelineLength);
            st.artworkIndex = resolveArtwork(st.timelineIndex);
            st.renderCount++;
            return StepOutcome{
                st.artworkIndex,
                true,
                !st.paused,
                safeHold,
                "btn_white_r_next_artwork"};

        case WakeEvent::BtnPrev:
            if (st.showingProvenance) {
                st.showingProvenance = false;
                st.renderCount++;
                return StepOutcome{
                    st.artworkIndex,
                    true,
                    !st.paused,
                    safeHold,
                    "btn_prev_return_artwork"};
            }
            st.timelineIndex = static_cast<uint8_t>((st.timelineIndex + timelineLength - 1U) % timelineLength);
            st.artworkIndex = resolveArtwork(st.timelineIndex);
            st.renderCount++;
            return StepOutcome{
                st.artworkIndex,
                true,
                !st.paused,
                safeHold,
                "btn_prev_artwork"};

        case WakeEvent::BtnUnknown:
        default:
            if (st.showingProvenance) {
                st.showingProvenance = false;
                st.renderCount++;
                return StepOutcome{
                    st.artworkIndex,
                    true,
                    !st.paused,
                    safeHold,
                    "btn_unknown_return_artwork"};
            }
            return StepOutcome{
                st.artworkIndex,
                false,
                !st.paused,
                safeHold,
                "btn_unknown_noop"};
    }
}

} // namespace delsarte
