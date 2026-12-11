// SPDX-License-Identifier: MIT
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "../shared/opentoy_ota/OtaPolicy.h"

using namespace opentoy_ota;

static std::string g_ciFixtureManifestJson;
static std::string g_ciPublicSpkiPem;
static std::string g_ciKeyId;
static std::string g_ciSha256;

static std::string readFileText(const std::string &path) {
    std::ifstream ifs(path, std::ios::binary);
    assert(ifs.good());
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

static std::string toB64(const std::string &in) {
    static constexpr char kTbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int val = 0, valb = -6;
    for (unsigned char c : in) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back(kTbl[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back(kTbl[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4U) out.push_back('=');
    return out;
}

static bool verifyWithOpenSslCli(
    const char *pubSpkiPem,
    const uint8_t *msg,
    size_t msgLen,
    const uint8_t *derSig,
    size_t derSigLen) {
    if (!pubSpkiPem || !msg || !derSig || derSigLen == 0U) return false;
    char dirTmpl[] = "/tmp/ota-cpp-openssl-XXXXXX";
    char *td = mkdtemp(dirTmpl);
    if (!td) return false;

    const std::string dirStr(td);
    const std::string pubPath = dirStr + "/pub.pem";
    const std::string msgPath = dirStr + "/msg.bin";
    const std::string sigPath = dirStr + "/sig.der";

    {
        std::ofstream pf(pubPath, std::ios::binary);
        pf << pubSpkiPem << "\n";
    }
    {
        std::ofstream mf(msgPath, std::ios::binary);
        mf.write(reinterpret_cast<const char *>(msg), static_cast<std::streamsize>(msgLen));
    }
    {
        std::ofstream sf(sigPath, std::ios::binary);
        sf.write(reinterpret_cast<const char *>(derSig), static_cast<std::streamsize>(derSigLen));
    }

    const std::string cmd =
        "openssl dgst -sha256 -verify '" + pubPath + "' -signature '" + sigPath + "' '" + msgPath +
        "' >/dev/null 2>&1";
    const int rc = std::system(cmd.c_str());

    unlink(pubPath.c_str());
    unlink(msgPath.c_str());
    unlink(sigPath.c_str());
    rmdir(td);
    return rc == 0;
}

static void loadCiFixture(const std::string &repoRoot) {
    g_ciFixtureManifestJson = readFileText(repoRoot + "/installer/releases/ci-fixture/manifest.json");
    const std::string trustJson = readFileText(repoRoot + "/installer/releases/trust-keys.json");

    detail::JsonVal trustRoot;
    detail::JsonParser parser(trustJson.data(), trustJson.size());
    assert(parser.parseRoot(trustRoot));
    const detail::JsonVal *keysArr = detail::findObjKey(trustRoot, "keys");
    assert(keysArr && keysArr->type == detail::JsonVal::Arr && !keysArr->aVal.empty());
    assert(detail::readStrField(keysArr->aVal[0], "keyId", g_ciKeyId));
    assert(detail::readStrField(keysArr->aVal[0], "spkiPem", g_ciPublicSpkiPem));

    detail::JsonVal manRoot;
    detail::JsonParser manParser(g_ciFixtureManifestJson.data(), g_ciFixtureManifestJson.size());
    assert(manParser.parseRoot(manRoot));
    const detail::JsonVal *artObj = detail::findObjKey(manRoot, "artifact");
    assert(artObj != nullptr);
    assert(detail::readStrField(*artObj, "sha256", g_ciSha256));
}

static VerifiedManifest verifyFixtureManifestOrDie() {
    TrustedKeySpec keys[1] = {{g_ciKeyId.c_str(), "ci-test", g_ciPublicSpkiPem.c_str()}};
    VerifiedManifest vm;
    OtaRejectReason rej = OtaRejectReason::None;
    const bool ok = SignedManifestVerifier::verifyAndBind(
        reinterpret_cast<const uint8_t *>(g_ciFixtureManifestJson.data()),
        g_ciFixtureManifestJson.size(),
        keys,
        1U,
        verifyWithOpenSslCli,
        true,
        vm,
        &rej);
    assert(ok && rej == OtaRejectReason::None && vm.isVerified());
    return vm;
}

static DeviceTargetSpec makeNessoFixtureTarget(uint32_t runningOffset, uint32_t inactiveOffset) {
    DeviceTargetSpec t{};
    t.boardId = "arduino-nesso-n1";
    t.revision = "TPX00227-rev1";
    t.chip = "esp32c6";
    t.layoutId = "app3M_fat9M_16MB";
    t.assetCompat = "ota-ci-fixture-v1";
    t.runningSlotOffset = runningOffset;
    t.inactiveSlotOffset = inactiveOffset;
    t.inactiveSlotSize = 3145728U;
    t.bootloaderRollbackVerified = true;
    return t;
}

static void testSignedVerifierAndTamperRejection() {
    TrustedKeySpec keys[1] = {{g_ciKeyId.c_str(), "ci-test", g_ciPublicSpkiPem.c_str()}};

    // 1. Verify positive binding from raw immutable manifest JSON via OpenSSL
    const VerifiedManifest vm = verifyFixtureManifestOrDie();
    assert(vm.boardId() == "arduino-nesso-n1");
    assert(vm.byteLength() == 512U);

    // 2. Reject CI-test key when allowCiTestKeys == false
    {
        VerifiedManifest out;
        OtaRejectReason rej = OtaRejectReason::None;
        assert(!SignedManifestVerifier::verifyAndBind(
            reinterpret_cast<const uint8_t *>(g_ciFixtureManifestJson.data()),
            g_ciFixtureManifestJson.size(),
            keys,
            1U,
            verifyWithOpenSslCli,
            false,
            out,
            &rej));
        assert(rej == OtaRejectReason::CiKeyRejected);
        assert(!out.isVerified());
    }

    // 3. Reject tampered field even if network JSON claims something else (no caller signatureVerified flag!)
    {
        std::string tampered = g_ciFixtureManifestJson;
        const size_t pos = tampered.find("0.0.1-cifixture");
        assert(pos != std::string::npos);
        tampered.replace(pos, std::strlen("0.0.1-cifixture"), "9.9.9-tampered!");
        VerifiedManifest out;
        OtaRejectReason rej = OtaRejectReason::None;
        assert(!SignedManifestVerifier::verifyAndBind(
            reinterpret_cast<const uint8_t *>(tampered.data()),
            tampered.size(),
            keys,
            1U,
            verifyWithOpenSslCli,
            true,
            out,
            &rej));
        assert(rej == OtaRejectReason::UntrustedOrInvalidSignature);
        assert(!out.isVerified());
    }

    // 4. Reject untrusted key & malformed trailing garbage
    {
        TrustedKeySpec wrongKeys[1] = {{"other-key", "production", g_ciPublicSpkiPem.c_str()}};
        VerifiedManifest out;
        OtaRejectReason rej = OtaRejectReason::None;
        assert(!SignedManifestVerifier::verifyAndBind(
            reinterpret_cast<const uint8_t *>(g_ciFixtureManifestJson.data()),
            g_ciFixtureManifestJson.size(),
            wrongKeys,
            1U,
            verifyWithOpenSslCli,
            true,
            out,
            &rej));
        assert(rej == OtaRejectReason::UntrustedOrInvalidSignature);

        std::string badJson = g_ciFixtureManifestJson + " trailing";
        assert(!SignedManifestVerifier::verifyAndBind(
            reinterpret_cast<const uint8_t *>(badJson.data()),
            badJson.size(),
            keys,
            1U,
            verifyWithOpenSslCli,
            true,
            out,
            &rej));
        assert(rej == OtaRejectReason::MalformedManifest);
    }

    // 5. Default-constructed VerifiedManifest cannot pass beginPull
    {
        VerifiedManifest unverified;
        OtaSessionPolicy p(makeNessoFixtureTarget(0x10000U, 0x310000U));
        assert(p.beginPull(unverified, nullptr, true) == OtaRejectReason::UntrustedOrInvalidSignature);
        assert(!p.slotActivated());
    }
}

static void testCanonicalUrlAllowlistAndRedirects() {
    const char *prefix = "https://yury-g.github.io/OpenToy-Coursework/installer/releases/";
    assert(isCanonicalHttpsUrlAllowed(
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/ci-fixture/opentoy-ci-fixture.bin",
        prefix));
    assert(isCanonicalHttpsUrlAllowed(
        "https://YURY-G.GITHUB.IO/OpenToy-Coursework/installer/releases/fw.bin",
        prefix));

    const char *badUrls[] = {
        "http://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin",
        "https://evil.example.org/OpenToy-Coursework/installer/releases/fw.bin",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/../../secret.bin",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/%2e%2e/secret.bin",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/%2Fetc/passwd",
        "https://user@yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin",
        "https://yury-g.github.io:8443/OpenToy-Coursework/installer/releases/fw.bin",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin?token=1",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin#frag",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/a\\b.bin",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases//fw.bin",
        "https://yury-g.github.io/OpenToy-Coursework/installer/releases/",
    };
    for (const char *u : badUrls) {
        assert(!isCanonicalHttpsUrlAllowed(u, prefix));
    }

    DownloadBudget budget{};
    assert(validateRedirectTarget(302, "https://evil.example.org/fw.bin", prefix, budget, 0U) ==
           OtaRejectReason::RedirectDisallowed);
    assert(validateRedirectTarget(
               302,
               "https://yury-g.github.io/OpenToy-Coursework/installer/releases/next.bin",
               prefix,
               budget,
               0U) == OtaRejectReason::RedirectDisallowed);
}

static void testSlotEnforcementBoundDeadlinesAndABASlots() {
    const VerifiedManifest vm = verifyFixtureManifestOrDie();

    // Refuse 1-slot & unverified rollback
    OtaSessionPolicy onePolicy(makeNessoFixtureTarget(0x10000U, 0U));
    assert(onePolicy.beginPull(vm, nullptr, true) == OtaRejectReason::NoInactiveSlot);

    DeviceTargetSpec noRb = makeNessoFixtureTarget(0x10000U, 0x310000U);
    noRb.bootloaderRollbackVerified = false;
    OtaSessionPolicy noRbPolicy(noRb);
    assert(noRbPolicy.beginPull(vm, nullptr, true) == OtaRejectReason::BootloaderRollbackUnverified);

    // Wrong board / layout / CI key disabled
    DeviceTargetSpec wrongBoard = makeNessoFixtureTarget(0x10000U, 0x310000U);
    wrongBoard.boardId = "waveshare-1.85c-rev2";
    OtaSessionPolicy wrongPolicy(wrongBoard);
    assert(wrongPolicy.beginPull(vm, nullptr, true) == OtaRejectReason::BoardOrRevisionMismatch);

    OtaSessionPolicy prodPolicy(makeNessoFixtureTarget(0x10000U, 0x310000U));
    assert(prodPolicy.beginPull(vm, nullptr, false) == OtaRejectReason::CiKeyRejected);

    // Stalled HTTP socket (connected=true, 0 bytes arriving) hits readIdleTimeoutMs and overallDeadlineMs
    DownloadBudget budget{5000U, 3000U, 10000U, 0U};
    DownloadDeadlineTracker tracker;
    tracker.start(1000U);
    assert(tracker.checkTick(2500U, 0U, budget) == OtaRejectReason::None);
    assert(tracker.checkTick(3000U, 64U, budget) == OtaRejectReason::None);
    assert(tracker.checkTick(5999U, 0U, budget) == OtaRejectReason::None);
    assert(tracker.checkTick(6000U, 0U, budget) == OtaRejectReason::DownloadTimeoutOrStall);

    // Trickle past overallDeadlineMs hits timeout too
    DownloadDeadlineTracker trickle;
    trickle.start(1000U);
    assert(trickle.checkTick(9000U, 1U, budget) == OtaRejectReason::None);
    assert(trickle.checkTick(11000U, 1U, budget) == OtaRejectReason::DownloadTimeoutOrStall);

    // Full A -> B and B -> A staging
    std::vector<uint8_t> goodChunk(256U, 0xA5U);
    goodChunk[0] = 0xE9U;
    OtaSessionPolicy p(makeNessoFixtureTarget(0x10000U, 0x310000U));
    assert(p.beginPull(vm, nullptr, true) == OtaRejectReason::None);
    assert(p.ingestChunk(goodChunk.data(), 256U));
    assert(p.onNetworkInterruption());
    assert(p.restartTransferFromZero());
    assert(p.ingestChunk(goodChunk.data(), 256U));
    assert(p.ingestChunk(goodChunk.data(), 256U));
    assert(p.finishAndActivate(g_ciSha256.c_str(), true) == OtaRejectReason::None);
    assert(p.slotActivated() && p.stage() == OtaStage::ReadyToReboot);

    OtaSessionPolicy pB(makeNessoFixtureTarget(0x310000U, 0x10000U));
    assert(pB.beginPull(vm, nullptr, true) == OtaRejectReason::None);
    assert(pB.onNetworkInterruption());
    assert(pB.restartTransferFromZero());
    assert(pB.onNetworkInterruption());
    assert(pB.restartTransferFromZero());
    assert(pB.onNetworkInterruption());
    assert(pB.restartTransferFromZero());
    assert(!pB.onNetworkInterruption());
    assert(pB.lastReject() == OtaRejectReason::RetryExhausted);
}

static bool probeTrue(void *) { return true; }
static bool probeFalse(void *) { return false; }

static void testFailClosedBoardHealthAndWifiBase64Provisioning() {
    // 1. Fail-closed null adapter NEVER confirms health -> watchdog rolls back
    {
        OtaSessionPolicy p(makeNessoFixtureTarget(0x310000U, 0x10000U));
        p.enterPendingBootVerification(1000U);
        const BoardHealthAdapter unimplemented{};
        const HealthSignals sig = sampleBoardHealth(unimplemented);
        assert(!sig.displayReady && !sig.requiredPeripheralsReady && !sig.otaInterfaceReady);
        assert(p.tickHealth(5000U, sig) == OtaStage::PendingFirstBootHealth);
        assert(p.tickHealth(11500U, sig) == OtaStage::RolledBack);
        assert(p.settingsMigrationDeferred());
    }

    // 2. Real non-null probes confirm after settle (even if optional accessory fails)
    {
        OtaSessionPolicy p(makeNessoFixtureTarget(0x310000U, 0x10000U));
        p.enterPendingBootVerification(1000U);
        const BoardHealthAdapter realHw{probeTrue, probeTrue, probeTrue, probeFalse, nullptr};
        const HealthSignals sig = sampleBoardHealth(realHw);
        assert(sig.displayReady && sig.requiredPeripheralsReady && sig.otaInterfaceReady && sig.optionalAccessoryError);
        assert(p.tickHealth(2500U, sig) == OtaStage::PendingFirstBootHealth);
        assert(p.tickHealth(5600U, sig) == OtaStage::Confirmed);
        assert(p.canRunBreakingSettingsMigration());
    }

    // 3. Base64-framed Wi-Fi provisioning + ACK + redaction (spaces in SSID, tabs/spaces in pass; control chars in SSID rejected)
    {
        WifiProvisionState wifi{};
        const std::string badCtrlSsid = "OT_WIFI_SET a1b2c3d4 " + toB64("Lab\tBad") + " " + toB64("pw");
        const std::string cmd = "OT_WIFI_SET a1b2c3d4 " + toB64("Lab SSID 1") + " " + toB64("Sec\tret!9");
        assert(WifiProvisionState::isWifiCommandLine(cmd.c_str()));
        assert(WifiProvisionState::redactWifiCommandLine(cmd.c_str()) == "[REDACTED_WIFI_COMMAND]");

        assert(!wifi.applySerialProvisionLine(cmd.c_str(), 1000U)); // closed window
        assert(wifi.lastAck == "ERR OT_WIFI_REJECTED reason=window_closed");

        wifi.openSetupWindow(1000U);
        assert(wifi.lastAck == "OK OT_WIFI_WINDOW_OPEN");
        assert(!wifi.applySerialProvisionLine("OT_WIFI_SET a1b2c3d4 bad_b64! abc", 2000U)); // bad base64
        assert(!wifi.applySerialProvisionLine(badCtrlSsid.c_str(), 2500U)); // control char in SSID rejected
        assert(wifi.applySerialProvisionLine(cmd.c_str(), 5000U));
        assert(std::string(wifi.ssid) == "Lab SSID 1");
        assert(std::string(wifi.passphrase) == "Sec\tret!9");
        assert(wifi.lastAck == "OK OT_WIFI_PROVISIONED req=a1b2c3d4");
        assert(!wifi.optInWindowOpen); // auto-closed after apply

        const std::string summary = wifi.redactedSummary();
        assert(summary.find("Lab") == std::string::npos);
        assert(summary.find("Sec\tret!9") == std::string::npos);
        assert(summary.find("redacted") != std::string::npos);
        wifi.closeAndClearSensitive();
        assert(wifi.passphrase[0] == '\0' && wifi.ssid[0] == '\0');
    }
}

int main(int argc, char **argv) {
    const std::string repoRoot = (argc > 1 && argv[1] != nullptr) ? std::string(argv[1]) : ".";
    loadCiFixture(repoRoot);
    testSignedVerifierAndTamperRejection();
    testCanonicalUrlAllowlistAndRedirects();
    testSlotEnforcementBoundDeadlinesAndABASlots();
    testFailClosedBoardHealthAndWifiBase64Provisioning();
    std::printf("PASS: all OpenToy OtaPolicy C++17 host tests passed.\n");
    return 0;
}
