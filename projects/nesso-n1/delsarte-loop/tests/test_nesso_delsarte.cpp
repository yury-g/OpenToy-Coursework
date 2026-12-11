#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>

#include "../firmware/NessoDelsarteLoop/NessoDelsarteLogic.h"
#include "../firmware/NessoDelsarteLoop/NessoOtaBridge.h"
#include "../firmware/NessoDelsarteLoop/nesso_delsarte_pack.h"

namespace {

using namespace nesso_delsarte;

constexpr uint32_t NESSO_APP0_BYTES = 0x300000U;
constexpr uint8_t EXPECTED_CW_TIMELINE[10] = {4, 1, 2, 5, 8, 7, 6, 3, 0, 1};
constexpr uint8_t EXPECTED_CW_PERIMETER[8] = {1, 2, 5, 8, 7, 6, 3, 0};

void testCanonicalTimelineAndEasingProperties() {
    assert(TIMELINE_LENGTH == 10 && NESSO_TIMELINE_LENGTH == 10 && NESSO_GAZE_COUNT == 9);

    std::set<uint8_t> seen;
    for (uint8_t i = 0; i < TIMELINE_LENGTH; ++i) {
        const uint8_t a = CLOCKWISE_TIMELINE[i];
        assert(a == EXPECTED_CW_TIMELINE[i] && a == NESSO_TIMELINE[i]);
        seen.insert(a);
        const uint8_t b = CLOCKWISE_TIMELINE[(i + 1U) % TIMELINE_LENGTH];
        const int dr = std::abs(static_cast<int>(b / 3) - static_cast<int>(a / 3));
        const int dc = std::abs(static_cast<int>(b % 3) - static_cast<int>(a % 3));
        assert(((dr > dc) ? dr : dc) <= 1 && (dr + dc) >= 1);
    }
    assert(seen.size() == 9);
    for (uint8_t p = 0; p < 8; ++p) {
        assert(CLOCKWISE_TIMELINE[1 + p] == EXPECTED_CW_PERIMETER[p]);
    }

    // Calm autoplay curve (easeInOutCubic): monotonic, symmetric, endpoints exact
    assert(easeInOutCubic(-0.5f) == 0.0f && easeInOutCubic(0.0f) == 0.0f);
    assert(std::fabs(easeInOutCubic(0.5f) - 0.5f) < 1e-6f);
    assert(easeInOutCubic(1.0f) == 1.0f && easeInOutCubic(1.5f) == 1.0f);
    float prevAuto = -1.0f;
    for (int k = 0; k <= 100; ++k) {
        const float t = static_cast<float>(k) / 100.0f;
        const float u = easeInOutCubic(t);
        assert(u >= prevAuto && u >= 0.0f && u <= 1.0f);
        assert(std::fabs((u + easeInOutCubic(1.0f - t)) - 1.0f) < 1e-5f);
        prevAuto = u;
    }

    // Prompt saccadic manual curve (easeOutCubic): monotonic, fast launch, soft finish, zero overshoot
    assert(easeOutCubic(-0.5f) == 0.0f && easeOutCubic(0.0f) == 0.0f);
    assert(easeOutCubic(1.0f) == 1.0f && easeOutCubic(1.5f) == 1.0f);
    assert(easeOutCubic(0.15f) > 0.38f); // Fast initial saccadic launch
    assert(easeOutCubic(0.50f) > 0.85f); // Majority of travel early, soft deceleration tail
    float prevSac = -1.0f;
    for (int k = 0; k <= 100; ++k) {
        const float t = static_cast<float>(k) / 100.0f;
        const float u = easeOutCubic(t);
        assert(u >= prevSac && u >= 0.0f && u <= 1.0f);
        prevSac = u;
    }
}

void testStationaryHeldTouchDoesNotRestartAndDrawsPromptly() {
    // Regression test directly matching the d544269 failure mode (synthetic grid AND real Nesso anchors)
    Controller cSyn(nullptr, nullptr, 0);
    cSyn.consumeRenderRequest(0);
    uint32_t firstChangedMs = 0xFFFFU;
    uint32_t draws = 0;
    for (uint32_t t = 100; t <= 1100; t += 20) {
        const bool ch = cSyn.onTouch(true, 120, 10, t);
        if (t == 100) {
            assert(ch);
        } else {
            assert(!ch); // Duplicate stationary held samples MUST NOT report change or restart
        }
        cSyn.tick(t);
        if (cSyn.consumeRenderRequest(t) != RenderRequest::None) {
            draws++;
            if (firstChangedMs == 0xFFFFU) {
                firstChangedMs = t - 100;
            }
        }
    }
    assert(std::fabs(cSyn.currentPupilPx().y - 50.0f) < 1e-4f);
    assert(cSyn.settledAnchor() == 1 && !cSyn.isAnimating());
    assert(firstChangedMs <= 20U);
    assert(draws >= 3U && draws <= 12U);

    // Fine 2 ms loop check on real Nesso anchors: first changed frame fires within <= 6 ms!
    Controller cReal(NESSO_ANCHOR_X16, NESSO_ANCHOR_Y16, 0);
    cReal.consumeRenderRequest(0);
    assert(cReal.onTouch(true, 120, 10, 100));
    uint32_t realFirstMs = 0xFFFFU;
    for (uint32_t t = 100; t <= 100 + MANUAL_TRANSITION_MS + 20; t += 2) {
        if ((t - 100) % 10 == 0 && t > 100) {
            assert(!cReal.onTouch(true, 120, 10, t));
        }
        cReal.tick(t);
        if (cReal.consumeRenderRequest(t) != RenderRequest::None && realFirstMs == 0xFFFFU) {
            realFirstMs = t - 100;
        }
    }
    assert(realFirstMs <= 6U);
    assert(cReal.settledAnchor() == 1 && !cReal.isAnimating());
}

void testKnobTakeoverDuringHeldTouchSuppressUntilReleaseAndFreshTap() {
    Controller c(NESSO_ANCHOR_X16, NESSO_ANCHOR_Y16, 0);
    c.consumeRenderRequest(0);

    // 1. User touches TOP-LEFT (0 -> step 8) at t=1000 and holds finger down
    assert(c.onTouch(true, 10, 10, 1000));
    assert(c.touchActive() && !c.touchSuppressed());
    assert(c.timelineIndex() == 8 && c.gazeIndex() == 0);
    c.tick(1040); // Mid-glide
    const PointF midBeforeKnob = c.currentPupilPx();
    assert(std::fabs(midBeforeKnob.x - NESSO_ANCHOR_X16[4] / 16.0f) > 5.0f);

    // 2. Knob turns +1 while touch is STILL held! Must take over immediately from midBeforeKnob
    assert(c.onKnobDelta(+1, 1040));
    assert(c.timelineIndex() == 9 && c.gazeIndex() == 1); // Step 8 -> Step 9 (TOP return bridge)
    assert(!c.touchActive() && c.touchSuppressed());
    const PointF rightAfterKnob = c.currentPupilPx();
    assert(std::fabs(rightAfterKnob.x - midBeforeKnob.x) < 1e-4f &&
           std::fabs(rightAfterKnob.y - midBeforeKnob.y) < 1e-4f);

    // 3. Continued stale/held touch samples from that SAME finger MUST be ignored AND must NOT re-arm 4 s hold!
    for (uint32_t t = 1050; t <= 4500; t += 100) {
        assert(!c.onTouch(true, 10, 10, t));
        c.tick(t);
    }
    assert(c.timelineIndex() == 9 && c.gazeIndex() == 1 && !c.touchActive() && c.touchSuppressed());
    // At t=5039 (3999 ms after knob at 1040): still in knob's 4 s hold
    assert(!c.tick(5039));
    // At t=5040 (4000 ms after knob at 1040): autoplay resumes even though stale touch was still reported!
    assert(c.tick(5040));
    assert(c.timelineIndex() == 0 && c.gazeIndex() == 4 && c.isAnimating());

    // 4. Real release clears suppression WITHOUT re-arming manual hold
    c.tick(5040 + AUTO_TRANSITION_MS);
    assert(c.settledAnchor() == 4);
    assert(!c.onTouch(false, -1, -1, 5600));
    assert(!c.touchSuppressed() && !c.touchActive());
    assert(!c.isInManualHold(5600)); // Suppressed release must not re-arm 4 s hold!

    // 5. Fresh intentional tap after release immediately retargets from visible pupil
    assert(c.onTouch(true, 230, 125, 5700)); // BOTTOM-RIGHT (8 -> step 4)
    assert(c.touchActive() && !c.touchSuppressed());
    assert(c.timelineIndex() == 4 && c.gazeIndex() == 8 && c.isAnimating());
    // Live drag to LEFT (3 -> step 7) mid-glide retargets smoothly without jump
    c.tick(5730);
    const PointF midDrag = c.currentPupilPx();
    assert(c.onTouch(true, 10, 67, 5730));
    assert(c.timelineIndex() == 7 && c.gazeIndex() == 3 && c.isAnimating());
    assert(std::fabs(c.currentPupilPx().x - midDrag.x) < 1e-4f);
}

void testRapidSignedKnobScrubReversalsAndTopWrap() {
    Controller c(NESSO_ANCHOR_X16, NESSO_ANCHOR_Y16, 0);
    c.consumeRenderRequest(0);

    // 5 rapid +1 clicks spaced 40 ms apart must visibly track (not stay stuck near center!)
    for (int k = 0; k < 5; ++k) {
        const uint32_t t = 100 + static_cast<uint32_t>(k) * 40U;
        assert(c.onKnobDelta(+1, t));
        for (uint32_t dt = 0; dt < 40; dt += 4) {
            c.tick(t + dt);
            c.consumeRenderRequest(t + dt);
        }
    }
    assert(c.timelineIndex() == 5 && c.gazeIndex() == 7); // CENTER(0)->TOP(1)->NE(2)->E(3)->SE(4)->S(5)
    // Pupil must have traveled substantially away from CENTER during rapid scrubbing
    const float distMoved = std::hypot(
        c.currentPupilPx().x - NESSO_ANCHOR_X16[4] / 16.0f,
        c.currentPupilPx().y - NESSO_ANCHOR_Y16[4] / 16.0f);
    assert(distMoved > 15.0f);

    // Settle onto BOTTOM (step 5, asset 7)
    c.tick(260 + MANUAL_TRANSITION_MS);
    assert(!c.isAnimating() && c.settledAnchor() == 7);

    // Aggregated reverse delta (-6) wraps cleanly across CENTER(0) into return TOP(9)
    assert(c.onKnobDelta(-6, 500));
    assert(c.timelineIndex() == 9 && c.gazeIndex() == 1);
    // Quick reversal (+2) crosses wrap through CENTER(0) to outbound TOP(1)
    assert(c.onKnobDelta(+2, 520));
    assert(c.timelineIndex() == 1 && c.gazeIndex() == 1);
    // Reverse -1 goes back to CENTER(0), -1 again goes to return TOP(9)
    assert(c.onKnobDelta(-1, 540));
    assert(c.timelineIndex() == 0 && c.gazeIndex() == 4);
    assert(c.onKnobDelta(-1, 560));
    assert(c.timelineIndex() == 9 && c.gazeIndex() == 1);
    // Full loop wrap (+10) stays on step 9 and keeps manual hold armed
    assert(c.onKnobDelta(+10, 580));
    assert(c.timelineIndex() == 9 && c.isInManualHold(4579));
    assert(!c.isInManualHold(4580));
}

void testClockIntervalIndependenceProvenanceAndAutoplayResume() {
    // Compare fine (10 ms) vs coarse (60 ms) sample intervals on calm autoplay CENTER -> TOP
    Controller cFine(NESSO_ANCHOR_X16, NESSO_ANCHOR_Y16, 0);
    Controller cCoarse(NESSO_ANCHOR_X16, NESSO_ANCHOR_Y16, 0);
    assert(cFine.consumeRenderRequest(0) == RenderRequest::FullFrame);
    assert(cCoarse.consumeRenderRequest(0) == RenderRequest::FullFrame);

    assert(cFine.tick(AUTOPLAY_STEP_MS));
    assert(cCoarse.tick(AUTOPLAY_STEP_MS));
    for (uint32_t t = AUTOPLAY_STEP_MS + 10; t <= AUTOPLAY_STEP_MS + 240; t += 10) {
        cFine.tick(t);
        cFine.consumeRenderRequest(t);
    }
    for (uint32_t t = AUTOPLAY_STEP_MS + 60; t <= AUTOPLAY_STEP_MS + 240; t += 60) {
        cCoarse.tick(t);
        cCoarse.consumeRenderRequest(t);
    }
    assert(std::fabs(cFine.currentPupilPx().x - cCoarse.currentPupilPx().x) < 1e-4f);
    assert(std::fabs(cFine.currentPupilPx().y - cCoarse.currentPupilPx().y) < 1e-4f);

    cFine.tick(AUTOPLAY_STEP_MS + AUTO_TRANSITION_MS);
    assert(!cFine.isAnimating() && cFine.settledAnchor() == 1);
    assert(cFine.consumeRenderRequest(AUTOPLAY_STEP_MS + AUTO_TRANSITION_MS) == RenderRequest::DirtySclera);
    // Zero redraws while settled
    assert(!cFine.tick(AUTOPLAY_STEP_MS + AUTO_TRANSITION_MS + 500));
    assert(cFine.consumeRenderRequest(AUTOPLAY_STEP_MS + AUTO_TRANSITION_MS + 500) == RenderRequest::None);

    // Provenance modal blocks knob scrub and touch hold, preserves step 9, resumes after 4 s hold
    Controller c2(NESSO_ANCHOR_X16, NESSO_ANCHOR_Y16, 0);
    c2.consumeRenderRequest(0);
    assert(c2.onKnobDelta(-1, 100));
    assert(c2.timelineIndex() == 9 && c2.gazeIndex() == 1);
    c2.tick(100 + MANUAL_TRANSITION_MS);
    c2.onTouch(true, 120, 22, 300); // Active touch before provenance
    c2.onToggleProvenance(350);
    assert(c2.isProvenance() && !c2.touchActive() && c2.touchSuppressed());
    assert(c2.consumeRenderRequest(350) == RenderRequest::FullFrame);
    assert(!c2.onTouch(true, 120, 22, 360)); // Held finger does not immediately dismiss provenance
    assert(!c2.onKnobDelta(+2, 400));
    assert(!c2.tick(20000));
    c2.onTouch(false, -1, -1, 20500);
    // Deliberate new tap dismisses provenance with suppress-until-release, preserving step 9
    assert(c2.onTouch(true, 120, 67, 21000));
    assert(!c2.isProvenance() && c2.timelineIndex() == 9 && c2.settledAnchor() == 1 && c2.touchSuppressed());
    assert(c2.consumeRenderRequest(21000) == RenderRequest::FullFrame);
    c2.onTouch(false, -1, -1, 21100);
    assert(!c2.tick(24999));
    assert(c2.tick(25000));
    assert(c2.timelineIndex() == 0 && c2.gazeIndex() == 4 && c2.isAnimating());
}

void testCompositorZeroOutsideMaskAndExactAnchorCrops() {
    assert(NESSO_ART_W == 240 && NESSO_ART_H == 135);
    assert(NESSO_PACK_TOTAL_BYTES < NESSO_APP0_BYTES / 10U);

    for (uint8_t a = 0; a < 9; ++a) {
        for (uint8_t b = a + 1; b < 9; ++b) {
            assert(std::memcmp(NESSO_ANCHOR_CROPS[a], NESSO_ANCHOR_CROPS[b], NESSO_SCLERA_PIXELS) != 0);
        }
    }

    std::vector<uint8_t> dirty(NESSO_SCLERA_PIXELS);
    for (uint8_t step = 0; step < TIMELINE_LENGTH; ++step) {
        const uint8_t a = CLOCKWISE_TIMELINE[step];
        const uint8_t b = CLOCKWISE_TIMELINE[(step + 1U) % TIMELINE_LENGTH];
        const int16_t midX16 = static_cast<int16_t>((NESSO_ANCHOR_X16[a] + NESSO_ANCHOR_X16[b]) / 2);
        const int16_t midY16 = static_cast<int16_t>((NESSO_ANCHOR_Y16[a] + NESSO_ANCHOR_Y16[b]) / 2);

        composeScleraDirtyRectGray(
            dirty.data(),
            NESSO_BASE_FRAME,
            NESSO_ART_W,
            NESSO_SCLERA_X0,
            NESSO_SCLERA_Y0,
            NESSO_SCLERA_W,
            NESSO_SCLERA_H,
            NESSO_SCLERA_MASK_BITS,
            NESSO_IRIS_LUMA,
            NESSO_IRIS_W,
            NESSO_IRIS_H,
            nullptr,
            midX16,
            midY16);

        size_t outsideDiffs = 0;
        size_t darkIrisPx = 0;
        size_t idx = 0;
        for (uint16_t ly = 0; ly < NESSO_SCLERA_H; ++ly) {
            const uint8_t *baseRow =
                NESSO_BASE_FRAME + static_cast<size_t>(NESSO_SCLERA_Y0 + ly) * NESSO_ART_W + NESSO_SCLERA_X0;
            for (uint16_t lx = 0; lx < NESSO_SCLERA_W; ++lx, ++idx) {
                const bool inside = ((NESSO_SCLERA_MASK_BITS[idx >> 3] >> (idx & 7)) & 1U) != 0U;
                if (!inside) {
                    if (dirty[idx] != baseRow[lx]) outsideDiffs++;
                } else if (dirty[idx] < 90U) {
                    darkIrisPx++;
                }
            }
        }
        assert(outsideDiffs == 0U);
        assert(darkIrisPx > 120U);
    }

    composeScleraDirtyRectGray(
        dirty.data(),
        NESSO_BASE_FRAME,
        NESSO_ART_W,
        NESSO_SCLERA_X0,
        NESSO_SCLERA_Y0,
        NESSO_SCLERA_W,
        NESSO_SCLERA_H,
        NESSO_SCLERA_MASK_BITS,
        NESSO_IRIS_LUMA,
        NESSO_IRIS_W,
        NESSO_IRIS_H,
        NESSO_ANCHOR_CROPS[4],
        NESSO_ANCHOR_X16[4],
        NESSO_ANCHOR_Y16[4]);
    assert(std::memcmp(dirty.data(), NESSO_ANCHOR_CROPS[4], NESSO_SCLERA_PIXELS) == 0);
}

void testTouchOrientationAndKnobRollover() {
    auto tl = convertPortraitRawToRot1(134, 0);
    assert(tl.x == 0 && tl.y == 0 && mapScreenToGazeCell(tl.x, tl.y).index == 0);
    auto br = convertPortraitRawToRot1(0, 239);
    assert(br.x == 239 && br.y == 134 && mapScreenToGazeCell(br.x, br.y).index == 8);

    KnobTracker kt;
    kt.onProbeConnected(0x3A, 32767, false, 0x74);
    assert(kt.pinstrap() == 0x74 && kt.sampleCount() == 1);
    assert(kt.onSampleSuccess(-32768, false, 0x74).delta == 1);
    assert(kt.onSampleSuccess(32767, false, 0x74).delta == -1);
    assert(kt.onSampleSuccess(32767, true, 0x74).pressEdge);
    assert(!kt.onSampleSuccess(32767, true, 0x74).pressEdge);
    for (uint32_t i = 0; i < KNOB_ERROR_LIMIT - 1; ++i) {
        assert(!kt.onSampleFailure().disconnected);
    }
    assert(kt.onSampleFailure().disconnected);
    auto rec = kt.onProbeConnected(0x3A, 500, true, 0x74);
    assert(rec.reconnected && rec.delta == 0 && !rec.pressEdge);
}

void testNessoOtaBridgeHealthAndFailClosedEnrollment() {
    // 1. Public build keeps private trust enrollment & rollback flag disabled (fail-closed)
    assert(!NESSO_PRIVATE_ENROLLMENT_PRESENT);
    assert(!NESSO_BOOTLOADER_ROLLBACK_ENROLLED);
    assert(NESSO_TLS_ROOT_CA_PEM == nullptr && NESSO_TLS_CRT_BUNDLE == nullptr && NESSO_TLS_CRT_BUNDLE_SIZE == 0U);
    assert(NESSO_TRUSTED_KEYS[0].spkiPem == nullptr);

    // 2. Exact Nesso identity & layout spec wiring
    const opentoy_ota::DeviceTargetSpec unverifiedSpec =
        makeNessoDeviceTargetSpec(0x10000U, 0x310000U, 0x300000U, NESSO_BOOTLOADER_ROLLBACK_ENROLLED);
    assert(std::strcmp(unverifiedSpec.boardId, "arduino-nesso-n1") == 0);
    assert(std::strcmp(unverifiedSpec.revision, "TPX00227-rev1") == 0);
    assert(std::strcmp(unverifiedSpec.chip, "esp32c6") == 0);
    assert(std::strcmp(unverifiedSpec.layoutId, "app3M_fat9M_16MB") == 0);
    assert(!unverifiedSpec.bootloaderRollbackVerified);

    // 3. Real display/peripheral health probes: missing Modulino Knob MUST NOT fail candidate confirmation!
    {
        const opentoy_ota::DeviceTargetSpec verifiedSpec =
            makeNessoDeviceTargetSpec(0x310000U, 0x10000U, 0x300000U, true);
        opentoy_ota::OtaSessionPolicy pol(verifiedSpec);
        pol.enterPendingBootVerification(1000U);

        NessoRuntimeHealthSnapshot snap{};
        snap.boardDetected = true;
        snap.displayGeometryOk = true;
        snap.spriteAllocated = true;
        snap.fullFramesDrawn = 1U;
        snap.touchInitialized = true;
        snap.touchSamples = 10U;
        snap.touchErrors = 0U;
        snap.otaSubsystemReady = true;
        snap.knobConnected = false; // Optional knob absent!
        snap.knobErrors = 0U;

        const opentoy_ota::BoardHealthAdapter adapter = makeNessoBoardHealthAdapter(&snap);
        const opentoy_ota::HealthSignals sig = opentoy_ota::sampleBoardHealth(adapter);
        assert(sig.displayReady && sig.requiredPeripheralsReady && sig.otaInterfaceReady);
        assert(sig.optionalAccessoryError); // Recorded cleanly without failing core health
        assert(pol.tickHealth(2500U, sig) == opentoy_ota::OtaStage::PendingFirstBootHealth);
        assert(pol.tickHealth(5499U, sig) == opentoy_ota::OtaStage::PendingFirstBootHealth);
        assert(pol.tickHealth(5600U, sig) == opentoy_ota::OtaStage::Confirmed);
        assert(!pol.pendingBootVerify());
    }

    // 4. Failed display/frame draw or uninitialized/failing touch MUST fail health and roll back via watchdog
    {
        const opentoy_ota::DeviceTargetSpec verifiedSpec =
            makeNessoDeviceTargetSpec(0x310000U, 0x10000U, 0x300000U, true);
        opentoy_ota::OtaSessionPolicy polBadDisp(verifiedSpec);
        polBadDisp.enterPendingBootVerification(1000U);

        NessoRuntimeHealthSnapshot badDisp{};
        badDisp.boardDetected = true;
        badDisp.displayGeometryOk = true;
        badDisp.spriteAllocated = true;
        badDisp.fullFramesDrawn = 0U; // First eye frame never pushed!
        badDisp.touchInitialized = true;
        badDisp.otaSubsystemReady = true;
        const auto sigBadDisp = opentoy_ota::sampleBoardHealth(makeNessoBoardHealthAdapter(&badDisp));
        assert(!sigBadDisp.displayReady);
        assert(polBadDisp.tickHealth(11500U, sigBadDisp) == opentoy_ota::OtaStage::RolledBack);

        opentoy_ota::OtaSessionPolicy polBadTouch(verifiedSpec);
        polBadTouch.enterPendingBootVerification(1000U);
        NessoRuntimeHealthSnapshot badTouch = badDisp;
        badTouch.fullFramesDrawn = 1U;
        badTouch.touchSamples = 5U;
        badTouch.touchErrors = 5U;
        const auto sigBadTouch = opentoy_ota::sampleBoardHealth(makeNessoBoardHealthAdapter(&badTouch));
        assert(sigBadTouch.displayReady && !sigBadTouch.requiredPeripheralsReady);
        assert(polBadTouch.tickHealth(11500U, sigBadTouch) == opentoy_ota::OtaStage::RolledBack);
    }
}

} // namespace

int main() {
    testCanonicalTimelineAndEasingProperties();
    testStationaryHeldTouchDoesNotRestartAndDrawsPromptly();
    testKnobTakeoverDuringHeldTouchSuppressUntilReleaseAndFreshTap();
    testRapidSignedKnobScrubReversalsAndTopWrap();
    testClockIntervalIndependenceProvenanceAndAutoplayResume();
    testCompositorZeroOutsideMaskAndExactAnchorCrops();
    testTouchOrientationAndKnobRollover();
    testNessoOtaBridgeHealthAndFailClosedEnrollment();
    std::printf(
        "PASS: all 8 Nesso v2.4.0-ota-rc1 responsive smooth-gaze + OTA bridge host tests passed (9 anchor crops, "
        "10-step CW timeline, 120 ms saccadic manual / 480 ms calm auto, immediate knob takeover, 0 outside-mask diffs, pack=%u B, sha256=%.16s)\n",
        static_cast<unsigned>(NESSO_PACK_TOTAL_BYTES),
        NESSO_PACK_SHA256);
    return 0;
}
