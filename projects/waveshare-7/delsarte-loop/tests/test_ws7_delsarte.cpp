#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#include "../firmware/Waveshare7DelsarteLoop/Ws7DelsarteLogic.h"
#include "../firmware/Waveshare7DelsarteLoop/Ws7OtaBridge.h"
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

struct MockModulinoBus {
    int writeCalls = 0;
    int readCalls = 0;
    uint8_t nextLen3A = 0;
    uint8_t nextRaw3A[4] = {};
    uint8_t nextLen3B = 0;
    uint8_t nextRaw3B[4] = {};

    size_t read4(uint8_t addr, uint8_t out4[4]) {
        readCalls++;
        const uint8_t *src = nullptr;
        uint8_t len = 0;
        if (addr == MODULINO_KNOB_ADDR_PRIMARY) {
            src = nextRaw3A;
            len = nextLen3A;
        } else if (addr == MODULINO_KNOB_ADDR_ALT) {
            src = nextRaw3B;
            len = nextLen3B;
        }
        for (uint8_t i = 0; i < len && i < 4U; ++i) {
            out4[i] = src[i];
        }
        return len;
    }

    static void encodeKnob(uint8_t dst[4], uint8_t pinstrap, int16_t pos, uint8_t btn) {
        const uint16_t u = static_cast<uint16_t>(pos);
        dst[0] = pinstrap;
        dst[1] = static_cast<uint8_t>(u & 0xFFU);
        dst[2] = static_cast<uint8_t>((u >> 8) & 0xFFU);
        dst[3] = btn;
    }
};

static void testModulinoKnobReadOnlyValidationAndBehavior() {
    // 1. Read-only discovery: 0x3A invalid/absent, 0x3B valid -> zero write calls
    {
        MockModulinoBus bus;
        bus.nextLen3A = 4U;
        MockModulinoBus::encodeKnob(bus.nextRaw3A, 0x3AU, 0, 0); // CH422G-like non-pinstrap/zeroed mismatch
        bus.nextLen3B = 4U;
        MockModulinoBus::encodeKnob(bus.nextRaw3B, 0x76U, -3, 0);

        ModulinoPacket attempts[2]{};
        size_t attemptCount = 0U;
        const ModulinoPacket p = probeModulinoReadOnly(
            [&](uint8_t a, uint8_t out4[4]) { return bus.read4(a, out4); },
            attempts,
            &attemptCount);
        assert(bus.writeCalls == 0);
        assert(bus.readCalls == 2);
        assert(attemptCount == 2U);
        assert(attempts[0].status == ModulinoPacketStatus::BadPinstrap);
        assert(p.status == ModulinoPacketStatus::Valid);
        assert(p.addr == MODULINO_KNOB_ADDR_ALT);
        assert(p.position == -3 && !p.pressed);
    }

    // 2. Official packet validation: reject short read, bad pinstrap, and invalid button (2..255) before tracking
    {
        KnobTracker kt;
        kt.onProbeConnected(MODULINO_KNOB_ADDR_PRIMARY, 100, false, 0x74U);
        const int16_t basePos = kt.lastPos();
        const uint32_t baseTurns = kt.turnEvents();
        const uint32_t basePresses = kt.pressEvents();

        const uint8_t badBtn2[4] = {0x74U, 105U, 0U, 2U};
        ModulinoPacket p2 = parseModulinoPacket(MODULINO_KNOB_ADDR_PRIMARY, badBtn2, 4U);
        assert(p2.status == ModulinoPacketStatus::InvalidButton);
        kt.onPacketFailure(p2.status);
        assert(kt.lastPos() == basePos && kt.turnEvents() == baseTurns && kt.pressEvents() == basePresses);
        assert(kt.invalidButtonErrors() == 1U && kt.totalErrors() == 1U);

        const uint8_t badBtnFF[4] = {0x74U, 110U, 0U, 0xFFU};
        ModulinoPacket pFF = parseModulinoPacket(MODULINO_KNOB_ADDR_PRIMARY, badBtnFF, 4U);
        assert(pFF.status == ModulinoPacketStatus::InvalidButton);
        kt.onPacketFailure(pFF.status);
        assert(kt.invalidButtonErrors() == 2U);

        const uint8_t badPin[4] = {0x00U, 110U, 0U, 0U};
        ModulinoPacket pPin = parseModulinoPacket(MODULINO_KNOB_ADDR_PRIMARY, badPin, 4U);
        assert(pPin.status == ModulinoPacketStatus::BadPinstrap);
        kt.onPacketFailure(pPin.status);
        assert(kt.badPinstrapErrors() == 1U);

        const uint8_t shortBuf[3] = {0x74U, 110U, 0U};
        ModulinoPacket pShort = parseModulinoPacket(MODULINO_KNOB_ADDR_PRIMARY, shortBuf, 3U);
        assert(pShort.status == ModulinoPacketStatus::ShortRead && pShort.rawLen == 3U);
        kt.onPacketFailure(pShort.status);
        assert(kt.shortReadErrors() == 1U);
        assert(kt.lastPos() == basePos && !kt.lastPressed() && kt.connected());
    }

    // 3. Button glitch filtering + real one-shot press & release + signed int16 rollover + invalid streak reset
    {
        KnobTracker kt;
        // Connect while pressed == true -> must NOT trigger spurious press edge
        kt.onProbeConnected(MODULINO_KNOB_ADDR_PRIMARY, 32766, true, 0x74U);
        assert(kt.pressEvents() == 0U);
        // Confirm 3-sample release
        assert(!kt.onSampleSuccess(32766, false, 0x74U).pressEdge);
        assert(!kt.onSampleSuccess(32766, false, 0x74U).pressEdge);
        kt.onSampleSuccess(32766, false, 0x74U);
        assert(!kt.lastPressed());

        // Rollover 32766 -> 32767 -> -32768 -> 32767 alongside isolated 1-sample and 2-sample btn glitches
        KnobEvent g1 = kt.onSampleSuccess(32767, true, 0x74U);
        assert(g1.delta == 1 && !g1.pressEdge);
        KnobEvent g2 = kt.onSampleSuccess(-32768, false, 0x74U);
        assert(g2.delta == 1 && !g2.pressEdge && g2.buttonGlitchFiltered);
        KnobEvent g3 = kt.onSampleSuccess(-32768, true, 0x74U);
        assert(!g3.pressEdge);
        KnobEvent g4 = kt.onSampleSuccess(-32768, true, 0x74U);
        assert(!g4.pressEdge);
        KnobEvent g5 = kt.onSampleSuccess(32767, false, 0x74U);
        assert(g5.delta == -1 && !g5.pressEdge && g5.buttonGlitchFiltered);
        assert(kt.glitchesFiltered() == 2U && kt.pressEvents() == 0U && !kt.lastPressed());

        // Error/invalid packet resets press streak so 2 glitches + error + 1 glitch cannot fire an edge
        assert(!kt.onSampleSuccess(32767, true, 0x74U).pressEdge);
        assert(!kt.onSampleSuccess(32767, true, 0x74U).pressEdge);
        kt.onPacketFailure(ModulinoPacketStatus::InvalidButton);
        assert(!kt.onSampleSuccess(32767, true, 0x74U).pressEdge);
        assert(!kt.lastPressed());
        // Reset back cleanly to idle before deliberate press
        kt.onSampleSuccess(32767, false, 0x74U);

        // Deliberate 3-sample press fires ONE edge; holding does not repeat; 2-sample dropout ignored; 3-sample release clears
        assert(!kt.onSampleSuccess(32767, true, 0x74U).pressEdge);
        assert(!kt.onSampleSuccess(32767, true, 0x74U).pressEdge);
        KnobEvent pEdge = kt.onSampleSuccess(32767, true, 0x74U);
        assert(pEdge.pressEdge && kt.lastPressed() && kt.pressEvents() == 1U);
        for (int i = 0; i < 6; ++i) {
            assert(!kt.onSampleSuccess(32767, true, 0x74U).pressEdge);
        }
        assert(!kt.onSampleSuccess(32767, false, 0x74U).pressEdge);
        KnobEvent rDrop = kt.onSampleSuccess(32767, true, 0x74U);
        assert(rDrop.buttonGlitchFiltered && kt.lastPressed());
        kt.onSampleSuccess(32767, false, 0x74U);
        kt.onSampleSuccess(32767, false, 0x74U);
        assert(kt.lastPressed());
        kt.onSampleSuccess(32767, false, 0x74U);
        assert(!kt.lastPressed());

        // Second deliberate press succeeds
        kt.onSampleSuccess(32767, true, 0x74U);
        kt.onSampleSuccess(32767, true, 0x74U);
        assert(kt.onSampleSuccess(32767, true, 0x74U).pressEdge);
        assert(kt.pressEvents() == 2U);
    }

    // 4. Controller: deliberate press toggles provenance, deliberate turn exits provenance and steps gaze, touch & autoplay preserved
    {
        Controller ctrl(ws7_pack::ANCHOR_X16, ws7_pack::ANCHOR_Y16, 0U);
        assert(ctrl.consumeRenderRequest(0U) == RenderRequest::FullFrame);

        // Turn +1 moves step 0 (CENTER=4) -> step 1 (TOP=1)
        assert(ctrl.onKnobDelta(+1, 100U));
        assert(ctrl.timelineIndex() == 1U && ctrl.gazeIndex() == 1U);
        ctrl.tick(116U);
        assert(ctrl.consumeRenderRequest(116U) == RenderRequest::DirtySclera);

        // Press opens provenance once
        assert(ctrl.onToggleProvenance(200U));
        assert(ctrl.isProvenance());
        assert(ctrl.consumeRenderRequest(200U) == RenderRequest::FullFrame);

        // Turn +1 while in Provenance exits Provenance cleanly AND advances step 1 -> step 2 (TOP-RIGHT=2) with FullFrame redraw
        assert(ctrl.onKnobDelta(+1, 300U));
        assert(!ctrl.isProvenance());
        assert(ctrl.timelineIndex() == 2U && ctrl.gazeIndex() == 2U);
        assert(ctrl.isAnimating() && ctrl.activeCurve() == MotionCurve::Saccade);
        assert(ctrl.consumeRenderRequest(300U) == RenderRequest::FullFrame);

        // Press opens provenance again, turn -1 exits Provenance and steps 2 -> 1 (TOP=1)
        assert(ctrl.onToggleProvenance(400U));
        assert(ctrl.isProvenance());
        assert(ctrl.consumeRenderRequest(400U) == RenderRequest::FullFrame);
        assert(ctrl.onKnobDelta(-1, 500U));
        assert(!ctrl.isProvenance() && ctrl.timelineIndex() == 1U && ctrl.gazeIndex() == 1U);
        assert(ctrl.consumeRenderRequest(500U) == RenderRequest::FullFrame);

        // After settling + 4000 ms manual hold, calm autoplay still resumes even with no knob
        ctrl.tick(650U);
        assert(!ctrl.isAnimating());
        assert(ctrl.tick(500U + MANUAL_HOLD_MS));
        assert(ctrl.isAnimating() && ctrl.activeCurve() == MotionCurve::CalmAuto);
        assert(ctrl.timelineIndex() == 2U);

        // Touch continues working alongside knob disconnect after KNOB_ERROR_LIMIT
        KnobTracker kt;
        kt.onProbeConnected(MODULINO_KNOB_ADDR_PRIMARY, 0, false, 0x74U);
        for (uint32_t e = 0; e + 1U < KNOB_ERROR_LIMIT; ++e) {
            assert(!kt.onPacketFailure(ModulinoPacketStatus::ShortRead).disconnected);
            assert(kt.connected());
        }
        assert(kt.onPacketFailure(ModulinoPacketStatus::ShortRead).disconnected);
        assert(!kt.connected());
        assert(ctrl.onTouch(true, 740, 440, 5000U));
        assert(ctrl.gazeIndex() == 8U);
    }

    // 5. Opt-in diagnostic ring & non-destructive length-gated UART drain
    {
        // Worst-case formatted diagnostic line must fit comfortably inside KNOB_DIAG_LINE_BUF_BYTES and KNOB_DIAG_TX_BUF_BYTES
        KnobDiagRecord worst{};
        worst.tsMs = 0xFFFFFFFFU;
        worst.isPhysical = false;
        worst.addr = 0x3BU;
        worst.raw[0] = 0xFFU; worst.raw[1] = 0xFFU; worst.raw[2] = 0xFFU; worst.raw[3] = 0xFFU;
        worst.rawLen = 4U;
        worst.pktStatus = ModulinoPacketStatus::BadPinstrap;
        worst.rawPos = -32768;
        worst.delta = -32768;
        worst.rawBtn = 255U;
        worst.stableBtn = 1U;
        worst.pressEdge = 1U;
        worst.glitchFiltered = 1U;
        worst.modeBefore = DisplayMode::Provenance;
        worst.modeAfter = DisplayMode::NineGaze;
        worst.gazeBefore = 8U;
        worst.gazeAfter = 7U;
        worst.action = KnobDiagAction::ToggleProvClose;

        char worstBuf[KNOB_DIAG_LINE_BUF_BYTES]{};
        const size_t worstLen = formatDiagRecordLine(worstBuf, sizeof(worstBuf), "WS7_DIAG_EVT", worst);
        assert(worstLen > 128U); // exceeds raw 128-byte ESP32-S3 UART0 FIFO -> proves TX ring buffer necessity!
        assert(worstLen + 1U < KNOB_DIAG_LINE_BUF_BYTES);
        assert(worstLen < KNOB_DIAG_TX_BUF_BYTES);
        assert(worstBuf[worstLen - 1U] == '\n');

        // Backpressure below actual formatted length MUST NOT consume or lose the pending record
        KnobDiagRing ring;
        ring.push(worst);
        uint32_t deferred = 0U;
        std::string emittedText;
        size_t fakeAvail = 128U; // < worstLen (also simulates unbuffered FIFO free limit)
        assert(drainDiagRingNonBlocking(
            ring,
            "WS7_DIAG_EVT",
            4U,
            [&]() { return fakeAvail; },
            [&](const uint8_t *b, size_t l) { emittedText.append(reinterpret_cast<const char *>(b), l); },
            deferred) == 0U);
        assert(deferred == 1U && emittedText.empty());

        fakeAvail = worstLen - 1U;
        assert(drainDiagRingNonBlocking(
            ring,
            "WS7_DIAG_EVT",
            4U,
            [&]() { return fakeAvail; },
            [&](const uint8_t *b, size_t l) { emittedText.append(reinterpret_cast<const char *>(b), l); },
            deferred) == 0U);
        assert(deferred == 2U && emittedText.empty());

        KnobDiagRecord stillPending{};
        assert(ring.peekStreamPending(stillPending));
        assert(stillPending.tsMs == worst.tsMs && stillPending.action == KnobDiagAction::ToggleProvClose);

        // Once TX ring buffer has >= worstLen free, emit exactly and keep record in ring for `d dump`
        fakeAvail = KNOB_DIAG_TX_BUF_BYTES;
        assert(drainDiagRingNonBlocking(
            ring,
            "WS7_DIAG_EVT",
            4U,
            [&]() { return fakeAvail; },
            [&](const uint8_t *b, size_t l) {
                emittedText.append(reinterpret_cast<const char *>(b), l);
                fakeAvail -= l;
            },
            deferred) == 1U);
        assert(emittedText == std::string(worstBuf, worstLen));
        assert(!ring.peekStreamPending(stillPending));
        assert(ring.size() == 1U && ring.at(0).tsMs == worst.tsMs);

        // Overflow while stalled tracks exact skipped count and preserves newest 64 records
        ring.clear();
        deferred = 0U;
        emittedText.clear();
        for (uint32_t i = 0; i < 70U; ++i) {
            KnobDiagRecord r{};
            r.tsMs = 1000U + i;
            r.isPhysical = (i % 2U == 0U);
            r.action = (i == 69U) ? KnobDiagAction::SynKnob : KnobDiagAction::GazeStep;
            ring.push(r);
        }
        assert(ring.size() == KNOB_DIAG_RING_CAP);
        assert(ring.totalPushed() == 70U);
        assert(ring.streamSkipped() == 6U);

        KnobDiagRecord first{};
        assert(ring.peekStreamPending(first));
        assert(first.tsMs == 1006U); // oldest retained after wrap

        size_t drained = 0U;
        fakeAvail = KNOB_DIAG_TX_BUF_BYTES;
        while (true) {
            const size_t n = drainDiagRingNonBlocking(
                ring,
                "WS7_DIAG_EVT",
                4U,
                [&]() { return fakeAvail; },
                [&](const uint8_t *b, size_t l) {
                    emittedText.append(reinterpret_cast<const char *>(b), l);
                },
                deferred);
            if (n == 0U) break;
            drained += n;
        }
        assert(drained == KNOB_DIAG_RING_CAP);
        assert(deferred == 0U);
        assert(!ring.peekStreamPending(first));
        const KnobDiagRecord &tail = ring.at(ring.size() - 1U);
        assert(!tail.isPhysical && tail.action == KnobDiagAction::SynKnob);
    }
}

static void testWs7OtaBridgeAndHealthProbes() {
    // Public defaults fail closed cleanly.
    assert(!WS7_PRIVATE_ENROLLMENT_PRESENT);
    assert(!WS7_BOOTLOADER_ROLLBACK_ENROLLED);
    assert(!WS7_SKIP_FIRST_BOOT_CONFIRM);
    assert(WS7_TLS_ROOT_CA_PEM == nullptr && WS7_TLS_CRT_BUNDLE == nullptr && WS7_TLS_CRT_BUNDLE_SIZE == 0U);

    // 1-slot installed target refuses OTA pulls immediately; 2-slot requires verified rollback.
    const opentoy_ota::DeviceTargetSpec oneSlotSpec =
        makeWs7DeviceTargetSpec(WS7_LAYOUT_1SLOT, 0x10000U, 0U, 0U, false);
    assert(std::string(oneSlotSpec.boardId) == "waveshare-7-v12");
    assert(oneSlotSpec.inactiveSlotSize == 0U);
    opentoy_ota::OtaSessionPolicy oneSlotPolicy(oneSlotSpec);
    assert(oneSlotPolicy.beginPull(opentoy_ota::VerifiedManifest{}) == opentoy_ota::OtaRejectReason::NoInactiveSlot);

    const opentoy_ota::DeviceTargetSpec dualUnverifiedSpec =
        makeWs7DeviceTargetSpec(WS7_LAYOUT_DUAL, 0x10000U, 0x400000U, 0x300000U, false);
    opentoy_ota::OtaSessionPolicy dualUnverifiedPolicy(dualUnverifiedSpec);
    assert(dualUnverifiedPolicy.beginPull(opentoy_ota::VerifiedManifest{}) ==
           opentoy_ota::OtaRejectReason::BootloaderRollbackUnverified);

    const opentoy_ota::DeviceTargetSpec dualSpec =
        makeWs7DeviceTargetSpec(WS7_LAYOUT_DUAL, 0x10000U, 0x400000U, 0x300000U, true);
    assert(dualSpec.inactiveSlotOffset == 0x400000U);
    assert(dualSpec.inactiveSlotSize == 0x300000U);
    opentoy_ota::OtaSessionPolicy dualPolicy(dualSpec);

    // Health adapter rejects missing CH422G / panel / frames / GT911, accepts disabled knob, flags enabled knob error.
    Ws7RuntimeHealthSnapshot snap{};
    const opentoy_ota::BoardHealthAdapter adapter = makeWs7BoardHealthAdapter(&snap);
    opentoy_ota::HealthSignals sig = opentoy_ota::sampleBoardHealth(adapter);
    assert(!sig.displayReady && !sig.requiredPeripheralsReady && !sig.otaInterfaceReady);

    snap.ch422gOk = true;
    snap.displayReady = true;
    snap.buffersOk = true;
    snap.fullFramesDrawn = 1U;
    snap.displayErrs = 0U;
    snap.gt911Addr = 0x5DU;
    snap.touchSamples = 10U;
    snap.touchErrs = 0U;
    snap.otaSubsystemReady = true;
    snap.knobEnabled = false; // Fail-closed disabled knob must not block OTA confirmation.
    snap.knobConnected = false;
    sig = opentoy_ota::sampleBoardHealth(adapter);
    assert(sig.displayReady && sig.requiredPeripheralsReady && sig.otaInterfaceReady && !sig.optionalAccessoryError);

    // Confirm settles after >= DEFAULT_HEALTH_SETTLE_MS from the first healthy sample (3999 + 3000 = 6999).
    dualPolicy.enterPendingBootVerification(1000U);
    assert(dualPolicy.pendingBootVerify());
    assert(dualPolicy.tickHealth(3999U, sig) == opentoy_ota::OtaStage::PendingFirstBootHealth);
    assert(dualPolicy.tickHealth(6998U, sig) == opentoy_ota::OtaStage::PendingFirstBootHealth);
    assert(dualPolicy.tickHealth(6999U, sig) == opentoy_ota::OtaStage::Confirmed);

    // Enabling knob without physical response flags optionalAccessoryError without rolling back required panel health.
    snap.knobEnabled = true;
    sig = opentoy_ota::sampleBoardHealth(adapter);
    assert(sig.optionalAccessoryError && sig.displayReady);
}

int main() {
    testPackBitsAndMaskInvariants();
    testTouchAndGt911Decoding();
    testTimelineAndMotionArbitration();
    testModulinoKnobReadOnlyValidationAndBehavior();
    testWs7OtaBridgeAndHealthProbes();
    std::printf("PASS: all Waveshare 7\" v1.1.0-ota-rc1 smooth-gaze, GT911 0x814F, read-only Modulino Knob & OTA bridge tests passed (pack=%zu B, sha256=%s, sclera=%ux%u).\n",
                ws7_pack::TOTAL_BYTES, ws7_pack::PACK_SHA256_PREFIX, ws7_pack::SCLERA_W, ws7_pack::SCLERA_H);
    return 0;
}
