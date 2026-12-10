#include <cassert>
#include <cstdio>
#include <vector>

#include "../firmware/Waveshare7DelsarteLoop/Ws7DelsarteLogic.h"
#include "../firmware/Waveshare7DelsarteLoop/ws7_delsarte_pack.h"

using namespace ws7_delsarte;

static void testPackBitsAndMaskInvariants() {
    std::vector<uint8_t> base(static_cast<size_t>(ws7_pack::WIDTH) * ws7_pack::HEIGHT);
    assert(decodePackBits(ws7_pack::BASE_GRAY_RLE, ws7_pack::BASE_RLE_BYTES, base.data(), base.size()));

    std::vector<uint8_t> prov(static_cast<size_t>(ws7_pack::WIDTH) * ws7_pack::HEIGHT);
    assert(decodePackBits(ws7_pack::PROV_GRAY_RLE, ws7_pack::PROV_RLE_BYTES, prov.data(), prov.size()));

    // Verify all 9 RLE anchor crops unpack cleanly and match base strictly outside sclera mask
    std::vector<std::vector<uint8_t>> anchors(ws7_pack::GAZE_COUNT, std::vector<uint8_t>(ws7_pack::SCLERA_PIXELS));
    for (uint8_t g = 0; g < ws7_pack::GAZE_COUNT; ++g) {
        assert(decodePackBits(
            ws7_pack::ANCHOR_CROPS_RLE + ws7_pack::ANCHOR_RLE_OFFSETS[g],
            ws7_pack::ANCHOR_RLE_LENGTHS[g],
            anchors[g].data(),
            anchors[g].size()));

        size_t idx = 0;
        for (uint16_t ly = 0; ly < ws7_pack::SCLERA_H; ++ly) {
            const uint8_t *baseRow = base.data() + static_cast<size_t>(ws7_pack::SCLERA_Y0 + ly) * ws7_pack::WIDTH + ws7_pack::SCLERA_X0;
            for (uint16_t lx = 0; lx < ws7_pack::SCLERA_W; ++lx, ++idx) {
                const bool inside = ((ws7_pack::SCLERA_MASK_BITS[idx >> 3] >> (idx & 7)) & 1U) != 0U;
                if (!inside) {
                    assert(anchors[g][idx] == baseRow[lx]);
                }
            }
        }
    }

    // Verify smooth midpoint compositor never modifies pixels outside sclera mask
    std::vector<uint8_t> dirty(ws7_pack::SCLERA_PIXELS);
    const int16_t midX16 = static_cast<int16_t>((ws7_pack::ANCHOR_X16[4] + ws7_pack::ANCHOR_X16[1]) / 2);
    const int16_t midY16 = static_cast<int16_t>((ws7_pack::ANCHOR_Y16[4] + ws7_pack::ANCHOR_Y16[1]) / 2);
    composeScleraDirtyRectGray(
        dirty.data(), base.data(), ws7_pack::WIDTH,
        ws7_pack::SCLERA_X0, ws7_pack::SCLERA_Y0, ws7_pack::SCLERA_W, ws7_pack::SCLERA_H,
        ws7_pack::SCLERA_MASK_BITS, ws7_pack::IRIS_LUMA, ws7_pack::IRIS_W, ws7_pack::IRIS_H,
        nullptr, midX16, midY16);

    size_t idx = 0;
    size_t insideChanged = 0;
    for (uint16_t ly = 0; ly < ws7_pack::SCLERA_H; ++ly) {
        const uint8_t *baseRow = base.data() + static_cast<size_t>(ws7_pack::SCLERA_Y0 + ly) * ws7_pack::WIDTH + ws7_pack::SCLERA_X0;
        for (uint16_t lx = 0; lx < ws7_pack::SCLERA_W; ++lx, ++idx) {
            const bool inside = ((ws7_pack::SCLERA_MASK_BITS[idx >> 3] >> (idx & 7)) & 1U) != 0U;
            if (!inside) {
                assert(dirty[idx] == baseRow[lx]);
            } else if (dirty[idx] != anchors[4][idx]) {
                insideChanged++;
            }
        }
    }
    assert(insideChanged > 500U);
}

static void testTouchAndGt911Decoding() {
    assert(mapWs7TouchToGaze(0, 0).index == 0);
    assert(mapWs7TouchToGaze(400, 10).index == 1);
    assert(mapWs7TouchToGaze(799, 0).index == 2);
    assert(mapWs7TouchToGaze(10, 240).index == 3);
    assert(mapWs7TouchToGaze(400, 240).index == 4);
    assert(mapWs7TouchToGaze(790, 240).index == 5);
    assert(mapWs7TouchToGaze(10, 470).index == 6);
    assert(mapWs7TouchToGaze(400, 470).index == 7);
    assert(mapWs7TouchToGaze(799, 479).index == 8);

    const uint8_t pt[6] = {0x00, 0x90, 0x01, 0xF0, 0x00, 0x20}; // x=400 (0x0190), y=240 (0x00F0)
    const TouchSample valid = decodeGt911Touch(0x81, pt, true);
    assert(valid.down && valid.x == 400 && valid.y == 240);
    const TouchSample lifted = decodeGt911Touch(0x80, pt, true);
    assert(!lifted.down);
    const TouchSample invalid = decodeGt911Touch(0x01, pt, true); // bit7 buffer not ready
    assert(!invalid.down);
}

static void testTimelineAndMotionArbitration() {
    Controller ctrl(ws7_pack::ANCHOR_X16, ws7_pack::ANCHOR_Y16, 0U);
    assert(ctrl.gazeIndex() == 4);
    assert(ctrl.consumeRenderRequest(0U) == RenderRequest::FullFrame);

    // Held touch in TOP cell starts 120 ms saccade; duplicate held samples do NOT restart animation
    assert(ctrl.onTouch(true, 400, 40, 100U));
    assert(ctrl.gazeIndex() == 1);
    assert(ctrl.activeCurve() == MotionCurve::Saccade);
    ctrl.tick(116U);
    assert(ctrl.consumeRenderRequest(116U) == RenderRequest::DirtySclera);
    assert(!ctrl.onTouch(true, 405, 42, 140U));
    assert(ctrl.animStartMs() == 100U);

    // Settle after 120 ms
    ctrl.tick(225U);
    assert(!ctrl.isAnimating());
    assert(ctrl.settledAnchor() == 1);
    assert(ctrl.consumeRenderRequest(225U) == RenderRequest::DirtySclera);

    // Release at 240 ms -> 4000 ms manual hold ends at 4240 ms and immediately starts calm 480 ms autoplay
    ctrl.onTouch(false, -1, -1, 240U);
    assert(ctrl.isInManualHold(4200U));
    assert(!ctrl.isInManualHold(4240U));
    assert(!ctrl.tick(4239U));
    assert(ctrl.tick(4240U));
    assert(ctrl.isAnimating() && ctrl.activeCurve() == MotionCurve::CalmAuto);
    assert(ctrl.gazeIndex() == 2); // TOP -> TOP-RIGHT

    // Optional knob immediate takeover even during touch or glide
    assert(ctrl.onTouch(true, 700, 400, 6600U)); // down-right
    assert(ctrl.onKnobDelta(-1, 6620U));
    assert(!ctrl.touchActive() && ctrl.touchSuppressed());
    // Release restores touch
    ctrl.onTouch(false, -1, -1, 6650U);
    assert(!ctrl.touchSuppressed());

    // Long-press >= 1200 ms toggles provenance (with lift-suppression), preserves timeline cursor, fresh tap returns
    assert(ctrl.onTouch(true, 400, 240, 7000U));
    const uint8_t savedIdx = ctrl.timelineIndex();
    assert(ctrl.onTouch(true, 404, 242, 8250U));
    assert(ctrl.isProvenance() && ctrl.touchSuppressed());
    assert(ctrl.consumeRenderRequest(8250U) == RenderRequest::FullFrame);
    assert(!ctrl.onTouch(true, 404, 242, 8300U)); // held touch stays suppressed
    ctrl.onTouch(false, -1, -1, 8350U);
    assert(ctrl.onTouch(true, 400, 240, 8400U));
    assert(!ctrl.isProvenance());
    assert(ctrl.timelineIndex() == savedIdx);
    assert(ctrl.consumeRenderRequest(8400U) == RenderRequest::FullFrame);

    // Verify 10-step clockwise timeline wraps cleanly without duplicate terminal CENTER
    for (uint8_t i = 0; i < TIMELINE_LENGTH; ++i) {
        const uint8_t next = wrapTimelineIndex(i, 1, TIMELINE_LENGTH);
        assert(CLOCKWISE_TIMELINE[i] != CLOCKWISE_TIMELINE[next]);
    }

    KnobTracker kt;
    assert(!kt.connected());
    kt.onSampleFailure();
    assert(kt.totalErrors() == 1U);
    kt.onProbeConnected(MODULINO_KNOB_ADDR_PRIMARY, 10, false, 0x74);
    assert(kt.connected());
    assert(kt.onSampleSuccess(12, true, 0x74).delta == 2);
}

int main() {
    testPackBitsAndMaskInvariants();
    testTouchAndGt911Decoding();
    testTimelineAndMotionArbitration();
    std::printf("PASS: all Waveshare 7\" v1.0.0 smooth-gaze host tests passed (pack=%zu B, sha256=%s, sclera=%ux%u).\n",
                ws7_pack::TOTAL_BYTES, ws7_pack::PACK_SHA256_PREFIX, ws7_pack::SCLERA_W, ws7_pack::SCLERA_H);
    return 0;
}
