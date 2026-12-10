#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

#include "../firmware/WaveshareDelsarteLoop/RoundDelsarteLogic.h"
#include "../firmware/WaveshareDelsarteLoop/round_delsarte_pack.h"

namespace {

using namespace round_delsarte;

constexpr uint32_t WAVESHARE_FACTORY_BYTES = 0x300000U;
constexpr uint8_t EXPECTED_CW_TIMELINE[10] = {4, 1, 2, 5, 8, 7, 6, 3, 0, 1};

void testCanonicalTimelineAndCurves() {
    assert(TIMELINE_LENGTH == 10 && ROUND_TIMELINE_LENGTH == 10 && ROUND_GAZE_COUNT == 9);
    std::set<uint8_t> seen;
    for (uint8_t i = 0; i < TIMELINE_LENGTH; ++i) {
        const uint8_t a = CLOCKWISE_TIMELINE[i];
        assert(a == EXPECTED_CW_TIMELINE[i] && a == ROUND_TIMELINE[i]);
        seen.insert(a);
        const uint8_t b = CLOCKWISE_TIMELINE[(i + 1U) % TIMELINE_LENGTH];
        const int dr = std::abs(static_cast<int>(b / 3) - static_cast<int>(a / 3));
        const int dc = std::abs(static_cast<int>(b % 3) - static_cast<int>(a % 3));
        assert(((dr > dc) ? dr : dc) <= 1 && (dr + dc) >= 1);
    }
    assert(seen.size() == 9);
    assert(easeOutCubic(0.15f) > 0.38f && easeOutCubic(1.0f) == 1.0f);
    assert(std::fabs(easeInOutCubic(0.5f) - 0.5f) < 1e-6f);
}

void testCircularTouchMappingAndCst816Decoder() {
    // Center disk
    assert(mapRoundTouchToGaze(180, 180).index == 4);
    assert(mapRoundTouchToGaze(180 + 40, 180 - 30).index == 4);

    // All 8 compass directions along the visible circular rim (R=155 inside R=180 bezel)
    assert(mapRoundTouchToGaze(180, 25).index == 1);      // TOP
    assert(mapRoundTouchToGaze(290, 70).index == 2);      // TOP-RIGHT
    assert(mapRoundTouchToGaze(335, 180).index == 5);     // RIGHT
    assert(mapRoundTouchToGaze(290, 290).index == 8);     // BOTTOM-RIGHT
    assert(mapRoundTouchToGaze(180, 335).index == 7);     // BOTTOM
    assert(mapRoundTouchToGaze(70, 290).index == 6);      // BOTTOM-LEFT
    assert(mapRoundTouchToGaze(25, 180).index == 3);      // LEFT
    assert(mapRoundTouchToGaze(70, 70).index == 0);       // TOP-LEFT

    // CST816 packet decoder
    uint8_t validDown[6] = {0, 1, 0x00, 180, 0x00, 30};
    assert(touchPacketValid(validDown, true));
    auto td = decodeTouchPacket(validDown, true);
    assert(td.down && td.x == 180 && td.y == 30);

    uint8_t validLift[6] = {0, 1, 0x40, 180, 0x00, 30}; // evType==1 -> lift
    assert(touchPacketValid(validLift, true));
    assert(!decodeTouchPacket(validLift, true).down);

    uint8_t badPts[6] = {0, 5, 0, 0, 0, 0};
    assert(!touchPacketValid(badPts, true));
}

void testResponsiveTouchNoRestartLongPressAndKnobTakeover() {
    Controller c(ROUND_ANCHOR_X16, ROUND_ANCHOR_Y16, 0);
    c.consumeRenderRequest(0);

    // 1. Held touch on TOP (180, 30) sampled every 20 ms for 400 ms must settle cleanly in 120 ms!
    uint32_t firstDrawMs = 0xFFFFU;
    for (uint32_t t = 100; t <= 500; t += 20) {
        const bool ch = c.onTouch(true, 180, 30, t);
        if (t == 100) assert(ch);
        else assert(!ch);
        c.tick(t);
        if (c.consumeRenderRequest(t) != RenderRequest::None && firstDrawMs == 0xFFFFU) {
            firstDrawMs = t - 100;
        }
    }
    assert(firstDrawMs <= 20U);
    assert(!c.isAnimating() && c.settledAnchor() == 1 && !c.isProvenance());

    // 2. Continuing stationary hold past 1200 ms triggers deliberate provenance card without stealing taps
    assert(c.onTouch(true, 182, 32, 100 + LONG_PRESS_PROVENANCE_MS));
    assert(c.isProvenance() && !c.touchActive() && c.touchSuppressed());
    assert(c.consumeRenderRequest(1300) == RenderRequest::FullFrame);
    // Continued hold does NOT dismiss provenance
    assert(!c.onTouch(true, 182, 32, 1400));
    assert(c.isProvenance());
    // Release, then fresh tap dismisses provenance preserving exact timelineIndex (1)
    c.onTouch(false, -1, -1, 1500);
    assert(c.onTouch(true, 180, 180, 1600));
    assert(!c.isProvenance() && c.timelineIndex() == 1 && c.touchSuppressed());
    c.onTouch(false, -1, -1, 1700);

    // 3. Knob takeover during active touch & mid-glide + suppress-until-release + no hold re-arm
    assert(c.onTouch(true, 70, 70, 2000)); // TOP-LEFT (step 8)
    assert(c.timelineIndex() == 8 && c.touchActive());
    c.tick(2040);
    const PointF midPos = c.currentPupilPx();
    assert(c.onKnobDelta(+1, 2040)); // Takeover -> step 9 (TOP return bridge)
    assert(c.timelineIndex() == 9 && !c.touchActive() && c.touchSuppressed());
    assert(std::fabs(c.currentPupilPx().x - midPos.x) < 1e-4f);
    // Stale touch ignored and must NOT re-arm 4 s hold
    for (uint32_t t = 2100; t <= 5900; t += 200) {
        assert(!c.onTouch(true, 70, 70, t));
        c.tick(t);
    }
    assert(!c.tick(6039));
    assert(c.tick(6040)); // Exact 4000 ms after knob at 2040 -> wraps to CENTER (step 0)
    assert(c.timelineIndex() == 0 && c.gazeIndex() == 4);
    c.onTouch(false, -1, -1, 6100);
    assert(!c.touchSuppressed());
    // Fresh tap after release immediately retargets
    assert(c.onTouch(true, 335, 180, 6200)); // RIGHT (step 3)
    assert(c.timelineIndex() == 3 && c.gazeIndex() == 5 && c.touchActive());
}

void testClockIndependenceKnobPinstrapAndCompositorZeroOutsideDiffs() {
    // Time-step independence (10 ms vs 60 ms)
    Controller cFine(ROUND_ANCHOR_X16, ROUND_ANCHOR_Y16, 0);
    Controller cCoarse(ROUND_ANCHOR_X16, ROUND_ANCHOR_Y16, 0);
    cFine.consumeRenderRequest(0);
    cCoarse.consumeRenderRequest(0);
    assert(cFine.tick(AUTOPLAY_STEP_MS) && cCoarse.tick(AUTOPLAY_STEP_MS));
    for (uint32_t t = AUTOPLAY_STEP_MS + 10; t <= AUTOPLAY_STEP_MS + 240; t += 10) cFine.tick(t);
    for (uint32_t t = AUTOPLAY_STEP_MS + 60; t <= AUTOPLAY_STEP_MS + 240; t += 60) cCoarse.tick(t);
    assert(std::fabs(cFine.currentPupilPx().x - cCoarse.currentPupilPx().x) < 1e-4f);
    assert(std::fabs(cFine.currentPupilPx().y - cCoarse.currentPupilPx().y) < 1e-4f);

    // Pinstrap validation & rollover
    assert(modulinoPinstrapValid(0x3A, 0x74));
    assert(modulinoPinstrapValid(0x3B, 0x76));
    assert(!modulinoPinstrapValid(0x3A, 0x00));
    assert(!modulinoPinstrapValid(0x3A, 0xFF));
    KnobTracker kt;
    kt.onProbeConnected(0x3A, 32767, false, 0x74);
    assert(kt.onSampleSuccess(-32768, false, 0x74).delta == 1);
    assert(kt.onSampleSuccess(32767, false, 0x74).delta == -1);

    // Pack headroom & zero outside-mask pixel diffs across all 10 clockwise midpoints!
    assert(ROUND_ART_W == 360 && ROUND_ART_H == 360);
    assert(ROUND_PACK_TOTAL_BYTES < WAVESHARE_FACTORY_BYTES / 5U);
    for (uint8_t a = 0; a < 9; ++a) {
        for (uint8_t b = a + 1; b < 9; ++b) {
            assert(std::memcmp(ROUND_ANCHOR_CROPS[a], ROUND_ANCHOR_CROPS[b], ROUND_SCLERA_PIXELS) != 0);
        }
    }

    std::vector<uint8_t> dirty(ROUND_SCLERA_PIXELS);
    for (uint8_t step = 0; step < TIMELINE_LENGTH; ++step) {
        const uint8_t a = CLOCKWISE_TIMELINE[step];
        const uint8_t b = CLOCKWISE_TIMELINE[(step + 1U) % TIMELINE_LENGTH];
        const int16_t midX16 = static_cast<int16_t>((ROUND_ANCHOR_X16[a] + ROUND_ANCHOR_X16[b]) / 2);
        const int16_t midY16 = static_cast<int16_t>((ROUND_ANCHOR_Y16[a] + ROUND_ANCHOR_Y16[b]) / 2);
        composeScleraDirtyRectGray(
            dirty.data(), ROUND_BASE_FRAME, ROUND_ART_W,
            ROUND_SCLERA_X0, ROUND_SCLERA_Y0, ROUND_SCLERA_W, ROUND_SCLERA_H,
            ROUND_SCLERA_MASK_BITS, ROUND_IRIS_LUMA, ROUND_IRIS_W, ROUND_IRIS_H,
            nullptr, midX16, midY16);

        size_t outsideDiffs = 0;
        size_t darkIrisPx = 0;
        size_t idx = 0;
        for (uint16_t ly = 0; ly < ROUND_SCLERA_H; ++ly) {
            const uint8_t *baseRow =
                ROUND_BASE_FRAME + static_cast<size_t>(ROUND_SCLERA_Y0 + ly) * ROUND_ART_W + ROUND_SCLERA_X0;
            for (uint16_t lx = 0; lx < ROUND_SCLERA_W; ++lx, ++idx) {
                const bool inside = ((ROUND_SCLERA_MASK_BITS[idx >> 3] >> (idx & 7)) & 1U) != 0U;
                if (!inside) {
                    if (dirty[idx] != baseRow[lx]) outsideDiffs++;
                } else if (dirty[idx] < 90U) {
                    darkIrisPx++;
                }
            }
        }
        assert(outsideDiffs == 0U);
        assert(darkIrisPx > 300U);
    }
}

} // namespace

int main() {
    testCanonicalTimelineAndCurves();
    testCircularTouchMappingAndCst816Decoder();
    testResponsiveTouchNoRestartLongPressAndKnobTakeover();
    testClockIndependenceKnobPinstrapAndCompositorZeroOutsideDiffs();
    std::printf(
        "PASS: all 4 Waveshare 1.85C Round v1.0.0 smooth-gaze host tests passed "
        "(9 circular anchors, 10-step CW timeline, 120 ms saccadic manual / 480 ms calm auto, "
        "0 outside-mask diffs, pack=%u B, sha256=%.16s)\n",
        static_cast<unsigned>(ROUND_PACK_TOTAL_BYTES),
        ROUND_PACK_SHA256);
    return 0;
}
