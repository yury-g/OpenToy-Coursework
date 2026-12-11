#pragma once
// SPDX-License-Identifier: MIT
/**
 * Portable C++17 signed inactive-slot OTA state machine, canonical JSON + P1363 manifest verifier,
 * canonical URL allowlist, bounded download deadlines, fail-closed health adapter,
 * and Base64-framed redacted Wi-Fi provisioning.
 */

#include <cctype>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace opentoy_ota {

static constexpr uint8_t MAX_PULL_RETRIES = 3U;
static constexpr uint32_t DEFAULT_HEALTH_SETTLE_MS = 3000U;
static constexpr uint32_t DEFAULT_WATCHDOG_TIMEOUT_MS = 10000U;
static constexpr uint32_t WIFI_OPT_IN_WINDOW_MS = 120000U;
static constexpr size_t MAX_MANIFEST_BYTES = 16384U;

enum class OtaRejectReason : uint8_t {
    None = 0,
    MalformedManifest,
    NoInactiveSlot,
    BootloaderRollbackUnverified,
    UntrustedOrInvalidSignature,
    CiKeyRejected,
    UrlOutsideAllowlist,
    RedirectDisallowed,
    BoardOrRevisionMismatch,
    LayoutMismatch,
    AssetIncompatible,
    OversizeImage,
    TruncatedOrCorruptImage,
    InvalidImageMagic,
    DownloadTimeoutOrStall,
    RetryExhausted,
    PendingConfirmBlocksMigration,
};

enum class OtaStage : uint8_t {
    Idle = 0,
    ValidatingManifest,
    DownloadingToInactiveSlot,
    RetryWaitFromZero,
    VerifyingStagedImage,
    ReadyToReboot,
    PendingFirstBootHealth,
    Confirmed,
    RolledBack,
    Rejected,
};

struct DeviceTargetSpec {
    const char *boardId = "";
    const char *revision = "";
    const char *chip = "";
    const char *layoutId = "";
    const char *assetCompat = "";
    uint32_t runningSlotOffset = 0;
    uint32_t inactiveSlotOffset = 0;
    uint32_t inactiveSlotSize = 0;
    bool bootloaderRollbackVerified = false;
};

struct TrustedKeySpec {
    const char *keyId = "";
    const char *trustTier = "";
    const char *spkiPem = "";
};

struct DownloadBudget {
    uint32_t connectTimeoutMs = 10000U;
    uint32_t readIdleTimeoutMs = 8000U;
    uint32_t overallDeadlineMs = 60000U;
    uint8_t maxRedirects = 0U;
};

class DownloadDeadlineTracker {
public:
    void start(uint32_t nowMs) {
        startMs_ = nowMs;
        lastByteMs_ = nowMs;
        started_ = true;
    }

    OtaRejectReason checkTick(uint32_t nowMs, size_t bytesReadNow, const DownloadBudget &budget) {
        if (!started_) {
            start(nowMs);
        }
        if ((nowMs - startMs_) >= budget.overallDeadlineMs) {
            return OtaRejectReason::DownloadTimeoutOrStall;
        }
        if (bytesReadNow > 0U) {
            lastByteMs_ = nowMs;
            return OtaRejectReason::None;
        }
        if ((nowMs - lastByteMs_) >= budget.readIdleTimeoutMs) {
            return OtaRejectReason::DownloadTimeoutOrStall;
        }
        return OtaRejectReason::None;
    }

private:
    uint32_t startMs_ = 0U;
    uint32_t lastByteMs_ = 0U;
    bool started_ = false;
};

struct HealthSignals {
    bool displayReady = false;
    bool requiredPeripheralsReady = false;
    bool otaInterfaceReady = false;
    bool optionalAccessoryError = false;
};

struct BoardHealthAdapter {
    bool (*probeDisplay)(void *ctx) = nullptr;
    bool (*probeRequiredPeripherals)(void *ctx) = nullptr;
    bool (*probeOtaInterface)(void *ctx) = nullptr;
    bool (*probeOptionalAccessory)(void *ctx) = nullptr;
    void *ctx = nullptr;
};

inline HealthSignals sampleBoardHealth(const BoardHealthAdapter &adapter) {
    HealthSignals out{};
    out.displayReady = (adapter.probeDisplay != nullptr) && adapter.probeDisplay(adapter.ctx);
    out.requiredPeripheralsReady =
        (adapter.probeRequiredPeripherals != nullptr) && adapter.probeRequiredPeripherals(adapter.ctx);
    out.otaInterfaceReady =
        (adapter.probeOtaInterface != nullptr) && adapter.probeOtaInterface(adapter.ctx);
    out.optionalAccessoryError =
        (adapter.probeOptionalAccessory != nullptr) && !adapter.probeOptionalAccessory(adapter.ctx);
    return out;
}

namespace detail {

inline char asciiLower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline std::string toLowerAscii(const std::string &in) {
    std::string out = in;
    for (char &c : out) {
        c = asciiLower(c);
    }
    return out;
}

inline bool containsBadPercentEncoding(const std::string &s) {
    for (size_t i = 0; i + 2U < s.size(); ++i) {
        if (s[i] == '%') {
            const char a = asciiLower(s[i + 1U]);
            const char b = asciiLower(s[i + 2U]);
            if ((a == '2' && (b == 'e' || b == 'f')) ||
                (a == '5' && b == 'c') ||
                (a == '0' && b == '0')) {
                return true;
            }
        }
    }
    return false;
}

inline bool parseHttpsHostAndPath(const char *rawUrl, std::string &outHost, std::string &outPath) {
    if (rawUrl == nullptr) return false;
    const std::string s(rawUrl);
    if (s.size() < 10U || std::strncmp(s.c_str(), "https://", 8U) != 0) return false;
    for (unsigned char ch : s) {
        if (ch <= 0x20U || ch == 0x7FU || ch == '\\' || ch == '?' || ch == '#') {
            return false;
        }
    }
    if (containsBadPercentEncoding(s)) return false;

    const size_t slashPos = s.find('/', 8U);
    if (slashPos == std::string::npos || slashPos == 8U) return false;
    const std::string authority = s.substr(8U, slashPos - 8U);
    if (authority.find('@') != std::string::npos || authority.find(':') != std::string::npos) {
        return false;
    }

    const std::string path = s.substr(slashPos);
    if (path.empty() || path[0] != '/' || path.find("//") != std::string::npos) {
        return false;
    }

    // Reject '.' and '..' segments cleanly.
    size_t segStart = 1U;
    while (segStart <= path.size()) {
        const size_t nextSlash = path.find('/', segStart);
        const std::string seg = (nextSlash == std::string::npos)
                                    ? path.substr(segStart)
                                    : path.substr(segStart, nextSlash - segStart);
        if (seg == "." || seg == "..") {
            return false;
        }
        if (nextSlash == std::string::npos) {
            break;
        }
        if (seg.empty()) {
            return false;
        }
        segStart = nextSlash + 1U;
    }

    outHost = toLowerAscii(authority);
    outPath = path;
    return !outHost.empty();
}

inline int b64Val(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

inline bool decodeBase64Strict(const std::string &b64, std::vector<uint8_t> &out) {
    out.clear();
    if (b64.empty()) return true;
    if ((b64.size() % 4U) != 0U) return false;
    for (size_t i = 0; i < b64.size(); i += 4U) {
        const unsigned char c0 = static_cast<unsigned char>(b64[i]);
        const unsigned char c1 = static_cast<unsigned char>(b64[i + 1U]);
        const unsigned char c2 = static_cast<unsigned char>(b64[i + 2U]);
        const unsigned char c3 = static_cast<unsigned char>(b64[i + 3U]);
        const int v0 = b64Val(c0);
        const int v1 = b64Val(c1);
        if (v0 < 0 || v1 < 0) return false;

        const bool pad2 = (c2 == '=');
        const bool pad3 = (c3 == '=');
        if (pad2 && !pad3) return false;
        if ((pad2 || pad3) && (i + 4U != b64.size())) return false;

        const int v2 = pad2 ? 0 : b64Val(c2);
        const int v3 = pad3 ? 0 : b64Val(c3);
        if (v2 < 0 || v3 < 0) return false;

        const uint32_t triple = (static_cast<uint32_t>(v0) << 18U) |
                                (static_cast<uint32_t>(v1) << 12U) |
                                (static_cast<uint32_t>(v2) << 6U) |
                                static_cast<uint32_t>(v3);
        out.push_back(static_cast<uint8_t>((triple >> 16U) & 0xFFU));
        if (!pad2) out.push_back(static_cast<uint8_t>((triple >> 8U) & 0xFFU));
        if (!pad3) out.push_back(static_cast<uint8_t>(triple & 0xFFU));
    }
    return true;
}

inline bool p1363ToDer(const uint8_t *raw64, size_t len, std::vector<uint8_t> &outDer) {
    outDer.clear();
    if (raw64 == nullptr || len != 64U) return false;
    auto encInt = [](const uint8_t *bytes32, std::vector<uint8_t> &dst) {
        size_t start = 0U;
        while (start < 31U && bytes32[start] == 0U) {
            ++start;
        }
        const bool needsSignPad = (bytes32[start] & 0x80U) != 0U;
        const size_t bodyLen = 32U - start + (needsSignPad ? 1U : 0U);
        dst.push_back(0x02U);
        dst.push_back(static_cast<uint8_t>(bodyLen));
        if (needsSignPad) {
            dst.push_back(0x00U);
        }
        dst.insert(dst.end(), bytes32 + start, bytes32 + 32U);
    };
    std::vector<uint8_t> seq;
    encInt(raw64, seq);
    encInt(raw64 + 32U, seq);
    outDer.push_back(0x30U);
    outDer.push_back(static_cast<uint8_t>(seq.size()));
    outDer.insert(outDer.end(), seq.begin(), seq.end());
    return true;
}

// Compact strict JSON parser + deterministic canonicalizer matching JSON.stringify(sortKeys(obj))
struct JsonVal {
    enum Type { Null, Bool, Int, Str, Arr, Obj } type = Null;
    bool bVal = false;
    uint64_t uVal = 0U;
    std::string rawNum;
    std::string sVal;
    std::vector<JsonVal> aVal;
    std::map<std::string, JsonVal> oVal;
};

class JsonParser {
public:
    JsonParser(const char *data, size_t len) : data_(data), len_(len), pos_(0U) {}

    bool parseRoot(JsonVal &out) {
        if (!data_ || len_ == 0U || len_ > MAX_MANIFEST_BYTES) return false;
        skipWs();
        if (!parseValue(out, 0U)) return false;
        skipWs();
        return pos_ == len_ && out.type == JsonVal::Obj;
    }

private:
    const char *data_;
    size_t len_;
    size_t pos_;

    void skipWs() {
        while (pos_ < len_) {
            const char c = data_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool parseHex4(uint32_t &out) {
        if (pos_ + 4U > len_) return false;
        out = 0U;
        for (size_t i = 0; i < 4U; ++i) {
            const char c = asciiLower(data_[pos_++]);
            out <<= 4U;
            if (c >= '0' && c <= '9') out |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<uint32_t>(c - 'a' + 10);
            else return false;
        }
        return true;
    }

    bool parseString(std::string &out) {
        out.clear();
        if (pos_ >= len_ || data_[pos_] != '"') return false;
        ++pos_;
        while (pos_ < len_) {
            const unsigned char c = static_cast<unsigned char>(data_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20U) return false;
            if (c != '\\') {
                out.push_back(static_cast<char>(c));
                continue;
            }
            if (pos_ >= len_) return false;
            const char esc = data_[pos_++];
            switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    uint32_t cp = 0U;
                    if (!parseHex4(cp)) return false;
                    if (cp <= 0x7FU) {
                        out.push_back(static_cast<char>(cp));
                    } else if (cp <= 0x7FFU) {
                        out.push_back(static_cast<char>(0xC0U | (cp >> 6U)));
                        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
                    } else {
                        out.push_back(static_cast<char>(0xE0U | (cp >> 12U)));
                        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
                        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
                    }
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    bool parseValue(JsonVal &out, size_t depth) {
        if (depth > 8U) return false;
        skipWs();
        if (pos_ >= len_) return false;
        const char c = data_[pos_];
        if (c == '{') {
            out = JsonVal{};
            out.type = JsonVal::Obj;
            ++pos_;
            skipWs();
            if (pos_ < len_ && data_[pos_] == '}') {
                ++pos_;
                return true;
            }
            while (true) {
                skipWs();
                std::string k;
                if (!parseString(k)) return false;
                skipWs();
                if (pos_ >= len_ || data_[pos_] != ':') return false;
                ++pos_;
                JsonVal v;
                if (!parseValue(v, depth + 1U)) return false;
                out.oVal[k] = std::move(v);
                skipWs();
                if (pos_ >= len_) return false;
                if (data_[pos_] == '}') {
                    ++pos_;
                    return true;
                }
                if (data_[pos_] != ',') return false;
                ++pos_;
            }
        }
        if (c == '[') {
            out = JsonVal{};
            out.type = JsonVal::Arr;
            ++pos_;
            skipWs();
            if (pos_ < len_ && data_[pos_] == ']') {
                ++pos_;
                return true;
            }
            while (true) {
                JsonVal elem;
                if (!parseValue(elem, depth + 1U)) return false;
                out.aVal.push_back(std::move(elem));
                skipWs();
                if (pos_ >= len_) return false;
                if (data_[pos_] == ']') {
                    ++pos_;
                    return true;
                }
                if (data_[pos_] != ',') return false;
                ++pos_;
            }
        }
        if (c == '"') {
            out = JsonVal{};
            out.type = JsonVal::Str;
            return parseString(out.sVal);
        }
        if (pos_ + 4U <= len_ && std::strncmp(data_ + pos_, "true", 4U) == 0) {
            out = JsonVal{};
            out.type = JsonVal::Bool;
            out.bVal = true;
            pos_ += 4U;
            return true;
        }
        if (pos_ + 5U <= len_ && std::strncmp(data_ + pos_, "false", 5U) == 0) {
            out = JsonVal{};
            out.type = JsonVal::Bool;
            out.bVal = false;
            pos_ += 5U;
            return true;
        }
        if (pos_ + 4U <= len_ && std::strncmp(data_ + pos_, "null", 4U) == 0) {
            out = JsonVal{};
            out.type = JsonVal::Null;
            pos_ += 4U;
            return true;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '-') {
            const size_t start = pos_;
            uint64_t val = 0U;
            bool simpleUint = std::isdigit(static_cast<unsigned char>(c)) != 0;
            if (c == '-') {
                ++pos_;
                simpleUint = false;
            }
            if (pos_ >= len_ || !std::isdigit(static_cast<unsigned char>(data_[pos_]))) return false;
            while (pos_ < len_) {
                const char dc = data_[pos_];
                if (std::isdigit(static_cast<unsigned char>(dc))) {
                    if (simpleUint) {
                        val = val * 10U + static_cast<uint64_t>(dc - '0');
                    }
                    ++pos_;
                } else if (dc == '.' || dc == 'e' || dc == 'E' || dc == '+' || dc == '-') {
                    simpleUint = false;
                    ++pos_;
                } else {
                    break;
                }
            }
            out = JsonVal{};
            out.type = JsonVal::Int;
            out.uVal = val;
            out.rawNum.assign(data_ + start, pos_ - start);
            return !out.rawNum.empty();
        }
        return false;
    }
};

inline void writeJsonStr(const std::string &s, std::string &out) {
    out.push_back('"');
    for (unsigned char ch : s) {
        switch (ch) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (ch < 0x20U) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(ch));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(ch));
                }
        }
    }
    out.push_back('"');
}

inline void writeCanonicalJson(const JsonVal &v, std::string &out, bool skipSignature = false) {
    switch (v.type) {
        case JsonVal::Null: out += "null"; break;
        case JsonVal::Bool: out += (v.bVal ? "true" : "false"); break;
        case JsonVal::Int: out += v.rawNum; break;
        case JsonVal::Str: writeJsonStr(v.sVal, out); break;
        case JsonVal::Arr: {
            out.push_back('[');
            for (size_t i = 0; i < v.aVal.size(); ++i) {
                if (i > 0U) out.push_back(',');
                writeCanonicalJson(v.aVal[i], out, false);
            }
            out.push_back(']');
            break;
        }
        case JsonVal::Obj: {
            out.push_back('{');
            bool first = true;
            for (const auto &kv : v.oVal) {
                if (skipSignature && kv.first == "signature") continue;
                if (!first) out.push_back(',');
                first = false;
                writeJsonStr(kv.first, out);
                out.push_back(':');
                writeCanonicalJson(kv.second, out, false);
            }
            out.push_back('}');
            break;
        }
    }
}

inline const JsonVal *findObjKey(const JsonVal &obj, const char *key) {
    if (obj.type != JsonVal::Obj || key == nullptr) return nullptr;
    auto it = obj.oVal.find(key);
    return (it == obj.oVal.end()) ? nullptr : &it->second;
}

inline bool readStrField(const JsonVal &obj, const char *key, std::string &out) {
    const JsonVal *v = findObjKey(obj, key);
    if (!v || v->type != JsonVal::Str || v->sVal.empty()) return false;
    out = v->sVal;
    return true;
}

} // namespace detail

inline bool isCanonicalHttpsUrlAllowed(const char *url, const char *allowedPrefix) {
    std::string urlHost, urlPath;
    std::string ruleHost, rulePath;
    if (!detail::parseHttpsHostAndPath(url, urlHost, urlPath)) return false;
    if (allowedPrefix == nullptr) return false;
    std::string prefixStr(allowedPrefix);
    if (prefixStr.empty()) return false;
    if (prefixStr.back() != '/') {
        prefixStr.push_back('/');
    }
    // Append synthetic leaf to validate prefix structure strictly with the same parser.
    prefixStr += "probe.bin";
    if (!detail::parseHttpsHostAndPath(prefixStr.c_str(), ruleHost, rulePath)) return false;
    const size_t suffixLen = std::strlen("probe.bin");
    const std::string exactRulePath = rulePath.substr(0U, rulePath.size() - suffixLen);
    if (urlHost != ruleHost) return false;
    if (urlPath.size() <= exactRulePath.size()) return false;
    if (urlPath.compare(0U, exactRulePath.size(), exactRulePath) != 0) return false;
    return urlPath.find('/', exactRulePath.size()) != urlPath.size() - 1U;
}

inline bool urlMatchesAllowlist(const char *url, const char *allowedPrefix) {
    return isCanonicalHttpsUrlAllowed(url, allowedPrefix);
}

inline OtaRejectReason validateRedirectTarget(
    int statusCode,
    const char *locationHeader,
    const char *allowedPrefix,
    const DownloadBudget &budget,
    uint8_t redirectsFollowed) {
    if (statusCode == 301 || statusCode == 302 || statusCode == 303 ||
        statusCode == 307 || statusCode == 308) {
        if (redirectsFollowed >= budget.maxRedirects) {
            return OtaRejectReason::RedirectDisallowed;
        }
        if (!isCanonicalHttpsUrlAllowed(locationHeader, allowedPrefix)) {
            return OtaRejectReason::RedirectDisallowed;
        }
    }
    return OtaRejectReason::None;
}

class SignedManifestVerifier;

/**
 * Immutable verified manifest object. Cannot be marked verified by callers or network JSON;
 * can only be constructed into verified state by SignedManifestVerifier::verifyAndBind.
 */
class VerifiedManifest {
public:
    VerifiedManifest() = default;

    bool isVerified() const { return verified_; }
    const std::string &schemaVersion() const { return schemaVersion_; }
    const std::string &releaseId() const { return releaseId_; }
    const std::string &version() const { return version_; }
    const std::string &channel() const { return channel_; }
    const std::string &boardId() const { return boardId_; }
    const std::string &revision() const { return revision_; }
    const std::string &chip() const { return chip_; }
    const std::string &layoutId() const { return layoutId_; }
    const std::string &appSlotOffset() const { return appSlotOffset_; }
    const std::string &assetCompat() const { return assetCompat_; }
    const std::string &artifactUrl() const { return artifactUrl_; }
    const std::string &expectedSha256Hex() const { return expectedSha256Hex_; }
    const std::string &keyId() const { return keyId_; }
    const std::string &trustTier() const { return trustTier_; }
    const std::string &canonicalPayload() const { return canonicalPayload_; }
    uint32_t byteLength() const { return byteLength_; }
    uint32_t targetAppSlotSize() const { return targetAppSlotSize_; }
    uint8_t expectedMagic() const { return expectedMagic_; }
    bool isCiTestKey() const { return isCiTestKey_; }

private:
    friend class SignedManifestVerifier;
    bool verified_ = false;
    bool isCiTestKey_ = false;
    uint32_t byteLength_ = 0U;
    uint32_t targetAppSlotSize_ = 0U;
    uint8_t expectedMagic_ = 0xE9U;
    std::string schemaVersion_;
    std::string releaseId_;
    std::string version_;
    std::string channel_;
    std::string boardId_;
    std::string revision_;
    std::string chip_;
    std::string layoutId_;
    std::string appSlotOffset_;
    std::string assetCompat_;
    std::string artifactUrl_;
    std::string expectedSha256Hex_;
    std::string keyId_;
    std::string trustTier_;
    std::string canonicalPayload_;
};

class SignedManifestVerifier {
public:
    using VerifySignatureFn = bool (*)(
        const char *pubSpkiPem,
        const uint8_t *msg,
        size_t msgLen,
        const uint8_t *derSig,
        size_t derSigLen);

    static bool verifyAndBind(
        const uint8_t *rawJson,
        size_t rawJsonLen,
        const TrustedKeySpec *trustedKeys,
        size_t trustedKeyCount,
        VerifySignatureFn verifySigFn,
        bool allowCiTestKeys,
        VerifiedManifest &out,
        OtaRejectReason *outReject = nullptr) {
        out = VerifiedManifest{};
        auto fail = [outReject](OtaRejectReason r) {
            if (outReject != nullptr) *outReject = r;
            return false;
        };
        if (rawJson == nullptr || rawJsonLen == 0U || rawJsonLen > MAX_MANIFEST_BYTES ||
            trustedKeys == nullptr || trustedKeyCount == 0U || verifySigFn == nullptr) {
            return fail(OtaRejectReason::MalformedManifest);
        }

        detail::JsonVal root;
        detail::JsonParser parser(reinterpret_cast<const char *>(rawJson), rawJsonLen);
        if (!parser.parseRoot(root)) {
            return fail(OtaRejectReason::MalformedManifest);
        }

        std::string schemaVer, releaseId, version, channel, sigB64;
        if (!detail::readStrField(root, "schemaVersion", schemaVer) ||
            !detail::readStrField(root, "releaseId", releaseId) ||
            !detail::readStrField(root, "version", version) ||
            !detail::readStrField(root, "channel", channel) ||
            !detail::readStrField(root, "signature", sigB64)) {
            return fail(OtaRejectReason::MalformedManifest);
        }
        if (schemaVer != "opentoy.release.v1") {
            return fail(OtaRejectReason::MalformedManifest);
        }
        if (channel != "classroom-pinned" && channel != "stable" && channel != "experimental") {
            return fail(OtaRejectReason::MalformedManifest);
        }

        const detail::JsonVal *secObj = detail::findObjKey(root, "security");
        const detail::JsonVal *tgtObj = detail::findObjKey(root, "target");
        const detail::JsonVal *artObj = detail::findObjKey(root, "artifact");
        if (!secObj || !tgtObj || !artObj) {
            return fail(OtaRejectReason::MalformedManifest);
        }

        std::string alg, keyId, manifestTier;
        if (!detail::readStrField(*secObj, "algorithm", alg) ||
            !detail::readStrField(*secObj, "keyId", keyId) ||
            !detail::readStrField(*secObj, "trustTier", manifestTier) ||
            alg != "ecdsa-p256-sha256") {
            return fail(OtaRejectReason::UntrustedOrInvalidSignature);
        }

        const TrustedKeySpec *matchedKey = nullptr;
        for (size_t i = 0; i < trustedKeyCount; ++i) {
            if (trustedKeys[i].keyId != nullptr && keyId == trustedKeys[i].keyId) {
                matchedKey = &trustedKeys[i];
                break;
            }
        }
        if (matchedKey == nullptr || matchedKey->trustTier == nullptr ||
            manifestTier != matchedKey->trustTier || matchedKey->spkiPem == nullptr) {
            return fail(OtaRejectReason::UntrustedOrInvalidSignature);
        }
        const bool isCiKey = (std::strcmp(matchedKey->trustTier, "ci-test") == 0);
        if (isCiKey && !allowCiTestKeys) {
            return fail(OtaRejectReason::CiKeyRejected);
        }

        std::vector<uint8_t> rawSig;
        std::vector<uint8_t> derSig;
        if (!detail::decodeBase64Strict(sigB64, rawSig) ||
            !detail::p1363ToDer(rawSig.data(), rawSig.size(), derSig)) {
            return fail(OtaRejectReason::UntrustedOrInvalidSignature);
        }

        std::string canonical;
        detail::writeCanonicalJson(root, canonical, true);
        if (!verifySigFn(
                matchedKey->spkiPem,
                reinterpret_cast<const uint8_t *>(canonical.data()),
                canonical.size(),
                derSig.data(),
                derSig.size())) {
            return fail(OtaRejectReason::UntrustedOrInvalidSignature);
        }

        std::string boardId, rev, chip, layoutId, slotOff, assetCompat, url, shaHex;
        if (!detail::readStrField(*tgtObj, "boardId", boardId) ||
            !detail::readStrField(*tgtObj, "revision", rev) ||
            !detail::readStrField(*tgtObj, "chip", chip) ||
            !detail::readStrField(*tgtObj, "layoutId", layoutId) ||
            !detail::readStrField(*tgtObj, "appSlotOffset", slotOff) ||
            !detail::readStrField(*tgtObj, "assetCompat", assetCompat) ||
            !detail::readStrField(*artObj, "url", url) ||
            !detail::readStrField(*artObj, "sha256", shaHex)) {
            return fail(OtaRejectReason::MalformedManifest);
        }
        const detail::JsonVal *byteLenVal = detail::findObjKey(*artObj, "byteLength");
        const detail::JsonVal *slotSizeVal = detail::findObjKey(*tgtObj, "appSlotSize");
        if (!byteLenVal || byteLenVal->type != detail::JsonVal::Int ||
            !slotSizeVal || slotSizeVal->type != detail::JsonVal::Int) {
            return fail(OtaRejectReason::MalformedManifest);
        }

        uint8_t magic = 0xE9U;
        std::string magicStr;
        if (detail::readStrField(*artObj, "imageMagic", magicStr)) {
            unsigned long parsedMagic = 0UL;
            if (std::sscanf(magicStr.c_str(), "0x%lx", &parsedMagic) == 1 && parsedMagic <= 0xFFUL) {
                magic = static_cast<uint8_t>(parsedMagic);
            }
        }

        out.verified_ = true;
        out.isCiTestKey_ = isCiKey;
        out.byteLength_ = static_cast<uint32_t>(byteLenVal->uVal);
        out.targetAppSlotSize_ = static_cast<uint32_t>(slotSizeVal->uVal);
        out.expectedMagic_ = magic;
        out.schemaVersion_ = std::move(schemaVer);
        out.releaseId_ = std::move(releaseId);
        out.version_ = std::move(version);
        out.channel_ = std::move(channel);
        out.boardId_ = std::move(boardId);
        out.revision_ = std::move(rev);
        out.chip_ = std::move(chip);
        out.layoutId_ = std::move(layoutId);
        out.appSlotOffset_ = std::move(slotOff);
        out.assetCompat_ = std::move(assetCompat);
        out.artifactUrl_ = std::move(url);
        out.expectedSha256Hex_ = std::move(shaHex);
        out.keyId_ = std::move(keyId);
        out.trustTier_ = std::move(manifestTier);
        out.canonicalPayload_ = std::move(canonical);
        if (outReject != nullptr) *outReject = OtaRejectReason::None;
        return true;
    }
};

struct WifiProvisionState {
    bool optInWindowOpen = false;
    uint32_t windowOpenedMs = 0U;
    bool credentialsLoaded = false;
    char ssid[33] = {};
    char passphrase[64] = {};
    std::string lastAck;

    void openSetupWindow(uint32_t nowMs) {
        optInWindowOpen = true;
        windowOpenedMs = nowMs;
        lastAck = "OK OT_WIFI_WINDOW_OPEN";
    }

    void closeAndClearSensitive() {
        optInWindowOpen = false;
        std::memset(passphrase, 0, sizeof(passphrase));
        std::memset(ssid, 0, sizeof(ssid));
        credentialsLoaded = false;
    }

    static bool isWifiCommandLine(const char *line) {
        return line != nullptr && std::strncmp(line, "OT_WIFI_SET", 11U) == 0;
    }

    static std::string redactWifiCommandLine(const char *line) {
        if (line == nullptr) return "";
        if (isWifiCommandLine(line)) return "[REDACTED_WIFI_COMMAND]";
        return std::string(line);
    }

    bool applySerialProvisionLine(const char *line, uint32_t nowMs) {
        if (line == nullptr) return false;
        static constexpr char kPrefix[] = "OT_WIFI_SET ";
        static constexpr size_t kPrefixLen = sizeof(kPrefix) - 1U;
        if (std::strncmp(line, kPrefix, kPrefixLen) != 0) return false;

        if (!optInWindowOpen) {
            lastAck = "ERR OT_WIFI_REJECTED reason=window_closed";
            return false;
        }
        if ((nowMs - windowOpenedMs) > WIFI_OPT_IN_WINDOW_MS) {
            closeAndClearSensitive();
            lastAck = "ERR OT_WIFI_REJECTED reason=window_expired";
            return false;
        }

        // Strict framing: OT_WIFI_SET <reqId> <b64Ssid> <b64Pass>
        const std::string rest(line + kPrefixLen);
        const size_t sp1 = rest.find(' ');
        if (sp1 == std::string::npos || sp1 == 0U || sp1 > 16U) {
            lastAck = "ERR OT_WIFI_REJECTED reason=bad_req_id";
            return false;
        }
        const std::string reqId = rest.substr(0U, sp1);
        for (char c : reqId) {
            if (!std::isalnum(static_cast<unsigned char>(c))) {
                lastAck = "ERR OT_WIFI_REJECTED reason=bad_req_id";
                return false;
            }
        }
        const size_t sp2 = rest.find(' ', sp1 + 1U);
        if (sp2 == std::string::npos || sp2 == sp1 + 1U) {
            lastAck = "ERR OT_WIFI_REJECTED req=" + reqId;
            return false;
        }
        const std::string b64Ssid = rest.substr(sp1 + 1U, sp2 - sp1 - 1U);
        const std::string b64Pass = rest.substr(sp2 + 1U);
        if (b64Pass.find(' ') != std::string::npos) {
            lastAck = "ERR OT_WIFI_REJECTED req=" + reqId;
            return false;
        }

        std::vector<uint8_t> ssidBytes;
        std::vector<uint8_t> passBytes;
        if (!detail::decodeBase64Strict(b64Ssid, ssidBytes) ||
            !detail::decodeBase64Strict(b64Pass, passBytes)) {
            lastAck = "ERR OT_WIFI_REJECTED req=" + reqId;
            return false;
        }
        if (ssidBytes.empty() || ssidBytes.size() >= sizeof(ssid) || passBytes.size() >= sizeof(passphrase)) {
            lastAck = "ERR OT_WIFI_REJECTED req=" + reqId;
            return false;
        }
        for (uint8_t ch : ssidBytes) {
            if (ch < 0x20U || ch == 0x7FU) {
                lastAck = "ERR OT_WIFI_REJECTED req=" + reqId;
                return false;
            }
        }
        for (uint8_t ch : passBytes) {
            if (ch == 0U || ch == '\r' || ch == '\n') {
                lastAck = "ERR OT_WIFI_REJECTED req=" + reqId;
                return false;
            }
        }

        std::memcpy(ssid, ssidBytes.data(), ssidBytes.size());
        ssid[ssidBytes.size()] = '\0';
        if (!passBytes.empty()) {
            std::memcpy(passphrase, passBytes.data(), passBytes.size());
        }
        passphrase[passBytes.size()] = '\0';
        std::memset(passBytes.data(), 0, passBytes.size());
        credentialsLoaded = true;
        optInWindowOpen = false;
        lastAck = "OK OT_WIFI_PROVISIONED req=" + reqId;
        return true;
    }

    std::string redactedSummary() const {
        return std::string("wifi_opt_in=") + (optInWindowOpen ? "1" : "0") +
               " wifi_creds=" + (credentialsLoaded ? "configured(redacted)" : "none");
    }
};

class OtaSessionPolicy {
public:
    explicit OtaSessionPolicy(
        const DeviceTargetSpec &target = DeviceTargetSpec{},
        const char *allowedOriginPrefix = "https://yury-g.github.io/OpenToy-Coursework/installer/releases/")
        : target_(target), allowedOriginPrefix_(allowedOriginPrefix) {}

    OtaStage stage() const { return stage_; }
    OtaRejectReason lastReject() const { return lastReject_; }
    uint8_t retriesUsed() const { return retriesUsed_; }
    uint32_t bytesStaged() const { return bytesStaged_; }
    uint32_t expectedBytes() const { return expectedBytes_; }
    bool slotActivated() const { return slotActivated_; }
    bool settingsMigrationDeferred() const { return settingsMigrationDeferred_; }
    bool pendingBootVerify() const { return pendingBootVerify_; }

    OtaRejectReason beginPull(
        const VerifiedManifest &m,
        const char *allowedOriginOverride = nullptr,
        bool allowCiTestKeys = false) {
        stage_ = OtaStage::ValidatingManifest;
        slotActivated_ = false;
        bytesStaged_ = 0U;
        expectedBytes_ = m.byteLength();
        retriesUsed_ = 0U;

        const char *originPrefix = allowedOriginOverride ? allowedOriginOverride : allowedOriginPrefix_;
        if (target_.inactiveSlotOffset == 0U ||
            target_.inactiveSlotOffset == target_.runningSlotOffset ||
            target_.inactiveSlotSize == 0U) {
            return fail_(OtaRejectReason::NoInactiveSlot);
        }
        if (!target_.bootloaderRollbackVerified) {
            return fail_(OtaRejectReason::BootloaderRollbackUnverified);
        }
        if (!m.isVerified()) {
            return fail_(OtaRejectReason::UntrustedOrInvalidSignature);
        }
        if (m.isCiTestKey() && !allowCiTestKeys) {
            return fail_(OtaRejectReason::CiKeyRejected);
        }
        if (!isCanonicalHttpsUrlAllowed(m.artifactUrl().c_str(), originPrefix)) {
            return fail_(OtaRejectReason::UrlOutsideAllowlist);
        }
        if (m.boardId() != target_.boardId ||
            m.revision() != target_.revision ||
            m.chip() != target_.chip) {
            return fail_(OtaRejectReason::BoardOrRevisionMismatch);
        }
        if (m.layoutId() != target_.layoutId) {
            return fail_(OtaRejectReason::LayoutMismatch);
        }
        if (m.assetCompat() != target_.assetCompat) {
            return fail_(OtaRejectReason::AssetIncompatible);
        }
        if (m.byteLength() < 256U || m.byteLength() > target_.inactiveSlotSize ||
            m.byteLength() > m.targetAppSlotSize()) {
            return fail_(OtaRejectReason::OversizeImage);
        }

        expectedMagic_ = m.expectedMagic();
        expectedSha256_ = m.expectedSha256Hex();
        stage_ = OtaStage::DownloadingToInactiveSlot;
        lastReject_ = OtaRejectReason::None;
        return OtaRejectReason::None;
    }

    bool ingestChunk(const uint8_t *chunk, size_t len) {
        if (stage_ != OtaStage::DownloadingToInactiveSlot) return false;
        if (chunk == nullptr || len == 0U) return false;
        if (bytesStaged_ == 0U && chunk[0] != expectedMagic_) {
            fail_(OtaRejectReason::InvalidImageMagic);
            return false;
        }
        if (bytesStaged_ + static_cast<uint32_t>(len) > expectedBytes_) {
            fail_(OtaRejectReason::OversizeImage);
            return false;
        }
        bytesStaged_ += static_cast<uint32_t>(len);
        return true;
    }

    void failDownloadStallOrTimeout() {
        bytesStaged_ = 0U;
        slotActivated_ = false;
        fail_(OtaRejectReason::DownloadTimeoutOrStall);
    }

    bool onNetworkInterruption() {
        if (stage_ != OtaStage::DownloadingToInactiveSlot) return false;
        bytesStaged_ = 0U;
        slotActivated_ = false;
        if (retriesUsed_ >= MAX_PULL_RETRIES) {
            fail_(OtaRejectReason::RetryExhausted);
            return false;
        }
        retriesUsed_++;
        stage_ = OtaStage::RetryWaitFromZero;
        return true;
    }

    bool restartTransferFromZero() {
        if (stage_ != OtaStage::RetryWaitFromZero) return false;
        bytesStaged_ = 0U;
        stage_ = OtaStage::DownloadingToInactiveSlot;
        return true;
    }

    OtaRejectReason finishAndActivate(const char *actualSha256Hex, bool structuralValid) {
        if (stage_ != OtaStage::DownloadingToInactiveSlot) {
            return OtaRejectReason::TruncatedOrCorruptImage;
        }
        stage_ = OtaStage::VerifyingStagedImage;
        if (bytesStaged_ != expectedBytes_ || !structuralValid || actualSha256Hex == nullptr ||
            expectedSha256_ != actualSha256Hex) {
            bytesStaged_ = 0U;
            slotActivated_ = false;
            return fail_(OtaRejectReason::TruncatedOrCorruptImage);
        }
        slotActivated_ = true;
        stage_ = OtaStage::ReadyToReboot;
        return OtaRejectReason::None;
    }

    void enterPendingBootVerification(uint32_t bootMs) {
        pendingBootVerify_ = true;
        settingsMigrationDeferred_ = true;
        bootStartMs_ = bootMs;
        healthySinceMs_ = 0U;
        hasHealthySince_ = false;
        stage_ = OtaStage::PendingFirstBootHealth;
    }

    bool canRunBreakingSettingsMigration() const {
        return !pendingBootVerify_;
    }

    OtaStage tickHealth(
        uint32_t nowMs,
        const HealthSignals &signals,
        uint32_t settleMs = DEFAULT_HEALTH_SETTLE_MS,
        uint32_t watchdogMs = DEFAULT_WATCHDOG_TIMEOUT_MS) {
        if (stage_ != OtaStage::PendingFirstBootHealth) {
            return stage_;
        }
        const bool coreHealthy = signals.displayReady &&
                                 signals.requiredPeripheralsReady &&
                                 signals.otaInterfaceReady;
        if (!coreHealthy) {
            hasHealthySince_ = false;
            if ((nowMs - bootStartMs_) >= watchdogMs) {
                pendingBootVerify_ = false;
                stage_ = OtaStage::RolledBack;
                return stage_;
            }
            return stage_;
        }
        if (!hasHealthySince_) {
            healthySinceMs_ = nowMs;
            hasHealthySince_ = true;
        }
        if ((nowMs - healthySinceMs_) >= settleMs) {
            pendingBootVerify_ = false;
            settingsMigrationDeferred_ = false;
            stage_ = OtaStage::Confirmed;
        }
        return stage_;
    }

    void triggerRollback() {
        pendingBootVerify_ = false;
        stage_ = OtaStage::RolledBack;
    }

private:
    OtaRejectReason fail_(OtaRejectReason reason) {
        lastReject_ = reason;
        slotActivated_ = false;
        stage_ = OtaStage::Rejected;
        return reason;
    }

    DeviceTargetSpec target_;
    const char *allowedOriginPrefix_;
    OtaStage stage_ = OtaStage::Idle;
    OtaRejectReason lastReject_ = OtaRejectReason::None;
    uint8_t retriesUsed_ = 0U;
    uint32_t bytesStaged_ = 0U;
    uint32_t expectedBytes_ = 0U;
    uint8_t expectedMagic_ = 0xE9U;
    std::string expectedSha256_;
    bool slotActivated_ = false;
    bool pendingBootVerify_ = false;
    bool settingsMigrationDeferred_ = false;
    uint32_t bootStartMs_ = 0U;
    uint32_t healthySinceMs_ = 0U;
    bool hasHealthySince_ = false;
};

} // namespace opentoy_ota
