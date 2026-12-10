#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>
#include <zlib.h>

#include "../firmware/ReTerminalE1002DelsarteLoop/DelsarteLoopLogic.h"
#include "../firmware/ReTerminalE1002DelsarteLoop/delsarte_loop_pack.h"

namespace {

constexpr uint32_t APP0_PARTITION_BYTES = 0x1C0000U; // 1,835,008 bytes on enrolled E1002
constexpr uint8_t EXPECTED_CW_TIMELINE[10] = {4, 1, 2, 5, 8, 7, 6, 3, 0, 1};
constexpr uint8_t EXPECTED_CW_PERIMETER[8] = {1, 2, 5, 8, 7, 6, 3, 0};

void testCanonicalTimelineNeighborsAndClockwiseOrder() {
    assert(DELSARTE_ARTWORK_COUNT == 9);
    assert(DELSARTE_TIMELINE_LENGTH == 10);

    std::set<uint8_t> uniqueAssets;
    int topCount = 0;
    int centerCount = 0;
    for (uint8_t i = 0; i < DELSARTE_TIMELINE_LENGTH; ++i) {
        const uint8_t a = DELSARTE_TIMELINE[i];
        assert(a == EXPECTED_CW_TIMELINE[i]);
        assert(a < DELSARTE_ARTWORK_COUNT);
        uniqueAssets.insert(a);
        if (a == 1) topCount++;
        if (a == 4) centerCount++;

        const uint8_t b = DELSARTE_TIMELINE[(i + 1U) % DELSARTE_TIMELINE_LENGTH];
        const int dr = std::abs(static_cast<int>(b / 3) - static_cast<int>(a / 3));
        const int dc = std::abs(static_cast<int>(b % 3) - static_cast<int>(a % 3));
        const int cheb = (dr > dc) ? dr : dc;
        assert(cheb <= 1);
        assert(dr + dc >= 1);
    }
    assert(uniqueAssets.size() == 9);
    assert(centerCount == 1 && DELSARTE_TIMELINE[0] == 4);
    assert(topCount == 2 && DELSARTE_TIMELINE[1] == 1 && DELSARTE_TIMELINE[9] == 1);
    for (uint8_t p = 0; p < 8; ++p) {
        assert(DELSARTE_TIMELINE[1 + p] == EXPECTED_CW_PERIMETER[p]);
    }
}

void testColdBootAndClockwiseScheduleWrap() {
    delsarte::LoopState st = {0, 99, 99, true, true, 0};

    // Cold boot starts at step 0 -> CENTER (asset 4), artwork-only
    auto o0 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::ColdBoot, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 0);
    assert(o0.frameToDisplay == 4);
    assert(o0.needsRefresh);
    assert(o0.enableTimerWake);
    assert(o0.holdSeconds == 60U);
    assert(!st.showingProvenance);
    assert(!st.paused);
    assert(!DELSARTE_FRAMES[o0.frameToDisplay].is_provenance);

    // Enforce 60 s minimum hold floor; first timer wake moves CENTER (4) -> TOP (1) at step 1
    auto o1 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 10U);
    assert(st.timelineIndex == 1);
    assert(o1.frameToDisplay == 1);
    assert(o1.holdSeconds == 60U);

    // Walk remaining 9 steps -> visits all 10 timeline entries, all 9 unique gazes, and wraps 9 (TOP) -> 0 (CENTER)
    std::set<uint8_t> visitedAssets = {o0.frameToDisplay, o1.frameToDisplay};
    for (uint8_t step = 2; step <= 10; ++step) {
        auto ox = delsarte::stepDelsarteLoop(
            st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
            DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
        const uint8_t expectedStep = static_cast<uint8_t>(step % DELSARTE_TIMELINE_LENGTH);
        assert(st.timelineIndex == expectedStep);
        assert(ox.frameToDisplay == EXPECTED_CW_TIMELINE[expectedStep]);
        assert(!DELSARTE_FRAMES[ox.frameToDisplay].is_provenance);
        visitedAssets.insert(ox.frameToDisplay);
    }
    assert(visitedAssets.size() == 9);
    assert(st.timelineIndex == 0);
    assert(st.artworkIndex == 4);
}

void testProvenancePreservesBothTopBridgeEntries() {
    delsarte::LoopState st = {0, 0, 0, false, false, 0};
    delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::ColdBoot, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);

    // Advance to step 1 (outbound TOP bridge)
    delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 1 && st.artworkIndex == 1);

    assert(delsarte::decodeExt1Mask(1ULL << delsarte::PIN_BTN_GREEN) == delsarte::WakeEvent::BtnGreenProvenance);
    auto oProv1 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnGreenProvenance, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(oProv1.frameToDisplay == DELSARTE_PROVENANCE_INDEX && st.showingProvenance);

    auto oRet1 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnGreenProvenance, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(!st.showingProvenance && st.timelineIndex == 1 && oRet1.frameToDisplay == 1);

    // Next step from outbound TOP (1) must go to TOP-RIGHT (2)
    auto oAfter1 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 2 && oAfter1.frameToDisplay == 2);

    // Step to step 9 (return TOP bridge)
    for (int i = 0; i < 7; ++i) {
        delsarte::stepDelsarteLoop(
            st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
            DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    }
    assert(st.timelineIndex == 9 && st.artworkIndex == 1);

    // Enter provenance at step 9 and auto-return via timer -> must still be at step 9 (TOP return)
    delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnGreenProvenance, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    auto oAutoRet9 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(!st.showingProvenance && st.timelineIndex == 9 && oAutoRet9.frameToDisplay == 1);

    // Next timer step from return TOP (9) must wrap to CENTER (4)
    auto oWrap = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 0 && oWrap.frameToDisplay == 4);
}

void testPauseResumeNextAndPrevCoherence() {
    delsarte::LoopState st = {0, 0, 0, false, false, 0};
    delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::ColdBoot, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);

    auto oPause = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnWhiteLPause, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.paused && !oPause.needsRefresh && !oPause.enableTimerWake);

    auto oIgn = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::Timer, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(!oIgn.needsRefresh && st.timelineIndex == 0 && st.artworkIndex == 4);

    // White-R Next advances clockwise: step 0 (CENTER) -> step 1 (TOP) -> step 2 (TOP-RIGHT)
    auto oNext1 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnWhiteRNext, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 1 && oNext1.frameToDisplay == 1 && oNext1.needsRefresh && !oNext1.enableTimerWake);

    auto oNext2 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnWhiteRNext, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 2 && oNext2.frameToDisplay == 2);

    // Coherent Prev steps backward: step 2 -> step 1 (TOP) -> step 0 (CENTER) -> step 9 (TOP return) -> step 8 (TOP-LEFT)
    auto oPrev1 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnPrev, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 1 && oPrev1.frameToDisplay == 1);
    auto oPrev2 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnPrev, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 0 && oPrev2.frameToDisplay == 4);
    auto oPrev3 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnPrev, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 9 && oPrev3.frameToDisplay == 1);
    auto oPrev4 = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnPrev, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(st.timelineIndex == 8 && oPrev4.frameToDisplay == 0);

    auto oRes = delsarte::stepDelsarteLoop(
        st, delsarte::WakeEvent::BtnWhiteLPause, DELSARTE_TIMELINE, DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT, DELSARTE_PROVENANCE_INDEX, 60U);
    assert(!st.paused && !oRes.needsRefresh && oRes.enableTimerWake);
}

void testActiveLowDebouncer() {
    delsarte::ActiveLowDebouncer db(40U);
    db.reset(true, 0U);
    assert(!db.update(false, 10U));
    assert(!db.update(false, 35U));
    assert(!db.update(true, 36U));
    assert(!db.isPressed());

    assert(!db.update(false, 100U));
    assert(db.update(false, 140U));
    assert(db.isPressed());
    assert(!db.update(false, 180U));
    assert(!db.update(true, 200U));
    assert(db.update(true, 240U) == false);
    assert(db.isStableReleased(240U));
}

void testPackIntegrityAndStationaryExterior() {
    assert(DELSARTE_ARTWORK_COUNT == 9);
    assert(DELSARTE_PROVENANCE_INDEX == 9);
    assert(DELSARTE_TOTAL_FRAMES == 10);
    assert(DELSARTE_W == 800);
    assert(DELSARTE_H == 480);
    assert(DELSARTE_RAW_FRAME_BYTES == 192000U);
    assert(DELSARTE_PACK_BYTES < APP0_PARTITION_BYTES / 8U);

    std::vector<std::vector<uint8_t>> unpacked;
    for (uint8_t i = 0; i < DELSARTE_TOTAL_FRAMES; ++i) {
        const auto &m = DELSARTE_FRAMES[i];
        assert(m.offset + m.comp_len <= DELSARTE_PACK_BYTES);
        assert(m.hold_seconds >= delsarte::MIN_SAFE_HOLD_SECONDS);
        assert(m.is_provenance == (i == DELSARTE_PROVENANCE_INDEX));

        std::vector<uint8_t> raw(DELSARTE_RAW_FRAME_BYTES);
        uLongf destLen = static_cast<uLongf>(raw.size());
        assert(uncompress(raw.data(), &destLen, DELSARTE_PACK_BLOB + m.offset, m.comp_len) == Z_OK);
        assert(destLen == DELSARTE_RAW_FRAME_BYTES);

        size_t blackPx = 0, colorPx = 0;
        for (uint8_t b : raw) {
            for (uint8_t p : {uint8_t((b >> 4) & 0x0F), uint8_t(b & 0x0F)}) {
                assert(p == 0x0 || p == 0x1 || p == 0x2 || p == 0x3 || p == 0x5 || p == 0x6);
                if (p == 0x0) blackPx++;
                if (p != 0x0 && p != 0x1) colorPx++;
            }
        }
        assert(blackPx > 2000U);
        if (!m.is_provenance) {
            assert(colorPx == 0U);
            unpacked.push_back(std::move(raw));
        } else {
            assert(colorPx > 1000U);
        }
    }

    assert(unpacked.size() == 9);
    for (size_t a = 0; a < 9; ++a) {
        for (size_t b = a + 1; b < 9; ++b) {
            assert(unpacked[a] != unpacked[b]);
        }
        for (int y = 0; y < 145; ++y) {
            assert(std::memcmp(&unpacked[a][y * 400], &unpacked[4][y * 400], 400) == 0);
        }
        for (int y = 380; y < 480; ++y) {
            assert(std::memcmp(&unpacked[a][y * 400], &unpacked[4][y * 400], 400) == 0);
        }
    }
}

} // namespace

int main() {
    testCanonicalTimelineNeighborsAndClockwiseOrder();
    testColdBootAndClockwiseScheduleWrap();
    testProvenancePreservesBothTopBridgeEntries();
    testPauseResumeNextAndPrevCoherence();
    testActiveLowDebouncer();
    testPackIntegrityAndStationaryExterior();
    std::printf(
        "PASS: all 6 E1002 v2.1.0 host tests passed (9 unique giant-eye gazes, 10-step CW timeline, "
        "1 prov, pack=%u B, sha256=%.16s)\n",
        static_cast<unsigned>(DELSARTE_PACK_BYTES),
        DELSARTE_PACK_SHA256);
    return 0;
}
