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

struct MockGt911Bus {
    uint8_t status814E = 0x00;
    uint8_t point814F[8] = {};
    bool failStatusRead = false;
    bool failPointRead = false;
    bool failAckWrite = false;
    int statusReads = 0;
    int pointReads = 0;
    uint16_t lastPointReg = 0;
    size_t lastPointLen = 0;
    int ackWrites = 0;
    uint8_t lastAckVal = 0xFF;

    bool readReg(uint16_t reg, uint8_t *buf, size_t len) {
        if (reg == GT911_REG_STATUS && len == 1U) {
            statusReads++;
            if (failStatusRead) return false;
            buf[0] = status814E;
            return true;
        }
        if (reg == GT911_REG_POINT1 && len == GT911_POINT_BYTES) {
            pointReads++;
            lastPointReg = reg;
            lastPointLen = len;
            if (failPointRead) return false;
            for (size_t i = 0; i < len; ++i) buf[i] = point814F[i];
            return true;
        }
        return false;
    }

    bool writeRegByte(uint16_t reg, uint8_t val) {
        if (reg == GT911_REG_STATUS) {
            ackWrites++;
            lastAckVal = val;
            if (failAckWrite) return false;
            status814E = val;
            return true;
        }
        return false;
    }
};

static void setMockPoint(MockGt911Bus &bus, uint8_t trackId, uint16_t x, uint16_t y, uint16_t size = 20) {
    bus.status814E = 0x81;
    bus.point814F[0] = trackId;
    bus.point814F[1] = static_cast<uint8_t>(x & 0xFFU);
    bus.point814F[2] = static_cast<uint8_t>((x >> 8) & 0xFFU);
    bus.point814F[3] = static_cast<uint8_t>(y & 0xFFU);
    bus.point814F[4] = static_cast<uint8_t>((y >> 8) & 0xFFU);
    bus.point814F[5] = static_cast<uint8_t>(size & 0xFFU);
    bus.point814F[6] = static_cast<uint8_t>((size >> 8) & 0xFFU);
    bus.point814F[7] = 0x00;
}

static Gt911Frame pollMock(MockGt911Bus &bus) {
    return pollGt911Once(
        [&](uint16_t reg, uint8_t *buf, size_t len) { return bus.readReg(reg, buf, len); },
        [&](uint16_t reg, uint8_t val) { return bus.writeRegByte(reg, val); });
}

static void testTouchAndGt911Decoding() {
    assert(GT911_REG_STATUS == 0x814EU);
    assert(GT911_REG_POINT1 == 0x814FU);
    assert(GT911_POINT_BYTES == 8U);

    assert(mapWs7TouchToGaze(0, 0).index == 0);
    assert(mapWs7TouchToGaze(400, 10).index == 1);
    assert(mapWs7TouchToGaze(799, 0).index == 2);
    assert(mapWs7TouchToGaze(10, 240).index == 3);
    assert(mapWs7TouchToGaze(400, 240).index == 4);
    assert(mapWs7TouchToGaze(790, 240).index == 5);
    assert(mapWs7TouchToGaze(10, 470).index == 6);
    assert(mapWs7TouchToGaze(400, 470).index == 7);
    assert(mapWs7TouchToGaze(799, 479).index == 8);

    // 1. Exact bug repro fixture: X=600 (58 02), Y=300 (2c 01), size=20 (14 00) at 0x814F
    {
        MockGt911Bus bus;
        setMockPoint(bus, 0x00, 600, 300, 20);
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::Contact);
        assert(f.sample.down && f.sample.x == 600 && f.sample.y == 300);
        assert(bus.lastPointReg == 0x814FU && bus.lastPointLen == 8U);
        assert(bus.ackWrites == 1 && bus.lastAckVal == 0x00);
        assert(mapWs7TouchToGaze(f.sample.x, f.sample.y).index == 5); // right cell
    }

    // 2. Corners, center, and upper coordinate byte boundaries (255/256/512/799, 255/256/479)
    const struct { uint16_t x; uint16_t y; uint8_t cell; uint8_t tid; } coords[] = {
        {0, 0, 0, 0}, {799, 0, 2, 1}, {0, 479, 6, 2}, {799, 479, 8, 3},
        {400, 240, 4, 4}, {255, 255, 3, 0}, {256, 256, 3, 1}, {267, 160, 4, 3}, {512, 100, 1, 2}, {600, 300, 5, 0},
    };
    for (const auto &c : coords) {
        MockGt911Bus bus;
        setMockPoint(bus, c.tid, c.x, c.y, 16);
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::Contact);
        assert(f.trackId == c.tid && f.sample.x == static_cast<int>(c.x) && f.sample.y == static_cast<int>(c.y));
        assert(mapWs7TouchToGaze(f.sample.x, f.sample.y).index == c.cell);
    }

    // 3. Not ready (0x00, 0x01) -> no point read and no clear write
    for (uint8_t st : {uint8_t{0x00}, uint8_t{0x01}}) {
        MockGt911Bus bus;
        bus.status814E = st;
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::NotReady && !f.sample.down);
        assert(bus.pointReads == 0 && bus.ackWrites == 0);
    }

    // 4. Release (0x80) -> clears status, no point read
    {
        MockGt911Bus bus;
        bus.status814E = 0x80;
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::NoContact && !f.sample.down);
        assert(bus.pointReads == 0 && bus.ackWrites == 1);
    }

    // 5. Invalid contact count (0x86) -> clears status, rejects
    {
        MockGt911Bus bus;
        bus.status814E = 0x86;
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::InvalidCount && !f.sample.down);
        assert(bus.pointReads == 0 && bus.ackWrites == 1);
    }

    // 6. Out-of-range coordinates (X=800, Y=480, X=11266) -> clears status, RejectedOutOfRange
    for (auto [ox, oy] : {std::pair<uint16_t, uint16_t>{800, 240}, {400, 480}, {11266, 5121}}) {
        MockGt911Bus bus;
        setMockPoint(bus, 0, ox, oy);
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::RejectedOutOfRange && !f.sample.down);
        assert(bus.ackWrites == 1);
    }

    // 7. Point read error MUST NOT clear 0x814E
    {
        MockGt911Bus bus;
        bus.status814E = 0x81;
        bus.failPointRead = true;
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::ReadError && !f.sample.down);
        assert(bus.ackWrites == 0);
    }

    // 8. Clear write error returns AckError
    {
        MockGt911Bus bus;
        setMockPoint(bus, 0, 120, 90);
        bus.failAckWrite = true;
        const Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::AckError && !f.sample.down);
    }

    // 9. Register fixture -> Controller end-to-end tap + release + stationary 1.2s long-press via tick()
    {
        MockGt911Bus bus;
        Controller ctrl(ws7_pack::ANCHOR_X16, ws7_pack::ANCHOR_Y16, 0U);
        assert(ctrl.consumeRenderRequest(0U) == RenderRequest::FullFrame);

        setMockPoint(bus, 0, 50, 50); // upper-left (cell 0)
        Gt911Frame f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::Contact);
        assert(ctrl.onTouch(f.sample.down, f.sample.x, f.sample.y, 100U));
        assert(ctrl.gazeIndex() == 0);

        // Stationary long-press via tick() even if no new GT911 frames arrive (NotReady)
        assert(!ctrl.tick(1299U));
        assert(ctrl.tick(1300U));
        assert(ctrl.isProvenance());
        assert(ctrl.consumeRenderRequest(1300U) == RenderRequest::FullFrame);

        bus.status814E = 0x80; // finger lifted
        f = pollMock(bus);
        assert(f.status == Gt911DecodeStatus::NoContact);
        ctrl.onTouch(false, -1, -1, 1350U);

        setMockPoint(bus, 0, 740, 440); // lower-right (cell 8) closes provenance
        f = pollMock(bus);
        assert(ctrl.onTouch(f.sample.down, f.sample.x, f.sample.y, 1400U));
        assert(!ctrl.isProvenance());
        assert(ctrl.gazeIndex() == 0); // preserved index before new tap

        bus.status814E = 0x80;
        ctrl.onTouch(false, -1, -1, 1450U);
        setMockPoint(bus, 0, 740, 440); // tap lower-right retargets to gaze 8
        f = pollMock(bus);
        assert(ctrl.onTouch(f.sample.down, f.sample.x, f.sample.y, 1500U));
        assert(ctrl.gazeIndex() == 8);
    }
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
    std::printf("PASS: all Waveshare 7\" v1.0.1 smooth-gaze & GT911 register tests passed (pack=%zu B, sha256=%s, sclera=%ux%u).\n",
                ws7_pack::TOTAL_BYTES, ws7_pack::PACK_SHA256_PREFIX, ws7_pack::SCLERA_W, ws7_pack::SCLERA_H);
    return 0;
}
