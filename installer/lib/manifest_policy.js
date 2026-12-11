// SPDX-License-Identifier: MIT
/**
 * Signed release manifest policy, WebCrypto ECDSA P-256 verification, and install gating.
 * Shared verbatim between the GitHub Pages browser app and automated Node/Chrome tests.
 */

export const SCHEMA_VERSION = 'opentoy.release.v1';
export const ALGORITHM = 'ecdsa-p256-sha256';
export const DEFAULT_ALLOWED_ORIGINS = Object.freeze([
  'https://yury-g.github.io/OpenToy-Coursework/installer/releases/',
  'https://yury-g.github.io/OpenToy-Coursework/releases/',
  'https://github.com/yury-g/OpenToy-Coursework/releases/',
]);
const BAD_URL_PCT_RE = /%(?:2e|2f|5c|00)/i;

function sortValue(value) {
  if (Array.isArray(value)) {
    return value.map(sortValue);
  }
  if (value && typeof value === 'object') {
    const out = {};
    for (const key of Object.keys(value).sort()) {
      out[key] = sortValue(value[key]);
    }
    return out;
  }
  return value;
}

export function canonicalizePayload(manifest) {
  const unsigned = {};
  for (const key of Object.keys(manifest || {})) {
    if (key !== 'signature') {
      unsigned[key] = manifest[key];
    }
  }
  return new TextEncoder().encode(JSON.stringify(sortValue(unsigned)));
}

export function base64ToBytes(b64) {
  if (typeof b64 !== 'string' || !b64.length) {
    throw new Error('Empty Base64 signature');
  }
  if (typeof Buffer !== 'undefined') {
    return new Uint8Array(Buffer.from(b64, 'base64'));
  }
  const bin = atob(b64);
  const bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i += 1) {
    bytes[i] = bin.charCodeAt(i);
  }
  return bytes;
}

export function bytesToHex(bytes) {
  let out = '';
  for (let i = 0; i < bytes.length; i += 1) {
    out += bytes[i].toString(16).padStart(2, '0');
  }
  return out;
}

function getSubtleCrypto() {
  const cryptoObj = globalThis.crypto;
  if (!cryptoObj || !cryptoObj.subtle) {
    throw new Error('WebCrypto SubtleCrypto is unavailable in this context (HTTPS required)');
  }
  return cryptoObj.subtle;
}

export async function sha256Hex(bytes) {
  const buf = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
  const digest = await getSubtleCrypto().digest('SHA-256', buf);
  return bytesToHex(new Uint8Array(digest));
}

export async function verifyManifestSignature(manifest, trustStore, { allowCiTestKeys = false } = {}) {
  const reasons = [];
  if (!manifest || typeof manifest !== 'object') {
    return { ok: false, keyEntry: null, reasons: ['Missing manifest object'] };
  }
  const sec = manifest.security || {};
  if (sec.algorithm !== ALGORITHM) {
    reasons.push(`Unsupported security algorithm: ${String(sec.algorithm)}`);
  }
  const keys = Array.isArray(trustStore?.keys) ? trustStore.keys : [];
  const keyEntry = keys.find((k) => k && k.keyId === sec.keyId) || null;
  if (!keyEntry) {
    reasons.push(`Untrusted or unknown keyId: ${String(sec.keyId)}`);
    return { ok: false, keyEntry: null, reasons };
  }
  if (keyEntry.trustTier !== sec.trustTier) {
    reasons.push('Manifest trustTier does not match trust store key tier');
  }
  if (keyEntry.trustTier === 'ci-test' && !allowCiTestKeys) {
    reasons.push('CI test fixture key rejected in production mode');
  }
  if (!keyEntry.jwk || keyEntry.jwk.kty !== 'EC' || keyEntry.jwk.crv !== 'P-256') {
    reasons.push('Trusted key lacks valid P-256 JWK');
    return { ok: false, keyEntry, reasons };
  }
  try {
    const subtle = getSubtleCrypto();
    const cryptoKey = await subtle.importKey(
      'jwk',
      keyEntry.jwk,
      { name: 'ECDSA', namedCurve: 'P-256' },
      false,
      ['verify'],
    );
    const sigBytes = base64ToBytes(manifest.signature);
    if (sigBytes.length !== 64) {
      reasons.push(`Invalid ECDSA P-256 P1363 signature length: ${sigBytes.length}`);
      return { ok: false, keyEntry, reasons };
    }
    const payload = canonicalizePayload(manifest);
    const valid = await subtle.verify(
      { name: 'ECDSA', hash: { name: 'SHA-256' } },
      cryptoKey,
      sigBytes,
      payload,
    );
    if (!valid) {
      reasons.push('ECDSA P-256 signature verification failed');
    }
  } catch (err) {
    reasons.push(`Signature verification error: ${err?.message || String(err)}`);
  }
  return { ok: reasons.length === 0, keyEntry, reasons };
}

export function isUrlInAllowlist(urlStr, allowedOrigins = DEFAULT_ALLOWED_ORIGINS) {
  if (typeof urlStr !== 'string' || !urlStr.startsWith('https://')) {
    return false;
  }
  if (/[\s\\?#\u0000-\u001f\u007f]/.test(urlStr) || BAD_URL_PCT_RE.test(urlStr)) {
    return false;
  }
  const rest = urlStr.slice('https://'.length);
  const slashIdx = rest.indexOf('/');
  if (slashIdx <= 0) {
    return false;
  }
  const rawAuthority = rest.slice(0, slashIdx);
  if (rawAuthority.includes('@') || rawAuthority.includes(':')) {
    return false;
  }
  let parsed;
  try {
    parsed = new URL(urlStr);
  } catch {
    return false;
  }
  if (parsed.protocol !== 'https:' || parsed.username || parsed.password || parsed.port || parsed.search || parsed.hash) {
    return false;
  }
  const host = parsed.hostname.toLowerCase();
  const path = parsed.pathname || '';
  if (!path.startsWith('/') || path.includes('//')) {
    return false;
  }
  const segments = path.slice(1).split('/');
  if (segments.length === 0 || segments[segments.length - 1] === '' || segments.some((s) => s === '' || s === '.' || s === '..')) {
    return false;
  }
  const rules = Array.isArray(allowedOrigins) ? allowedOrigins : DEFAULT_ALLOWED_ORIGINS;
  return rules.some((prefix) => {
    if (typeof prefix !== 'string' || !prefix.startsWith('https://')) {
      return false;
    }
    try {
      const p = new URL(prefix);
      if (p.protocol !== 'https:' || !p.hostname || p.port || p.username || p.password) {
        return false;
      }
      const rulePath = p.pathname.endsWith('/') ? p.pathname : `${p.pathname}/`;
      return host === p.hostname.toLowerCase() && path.startsWith(rulePath) && path.length > rulePath.length;
    } catch {
      return false;
    }
  });
}

export async function evaluateInstallGate({
  manifest,
  trustStore,
  deviceIdentity = null,
  selectedBoard = null,
  selectedChannel = null,
  pinnedReleaseId = null,
  allowExperimental = false,
  allowCiTestKeys = false,
  allowSimulatedWrite = false,
  allowedOrigins = DEFAULT_ALLOWED_ORIGINS,
  artifactBytes = null,
}) {
  const reasons = [];
  const warnings = [];

  if (!manifest || typeof manifest !== 'object') {
    return { allowed: false, reasons: ['Missing release manifest'], warnings };
  }
  if (manifest.schemaVersion !== SCHEMA_VERSION) {
    reasons.push(`Unsupported schemaVersion: ${String(manifest.schemaVersion)}`);
  }

  const channel = manifest.channel;
  if (!['classroom-pinned', 'stable', 'experimental'].includes(channel)) {
    reasons.push(`Unsupported channel: ${String(channel)}`);
  }
  if (selectedChannel && channel !== selectedChannel) {
    reasons.push(`Manifest channel ${channel} does not match selected ${selectedChannel}`);
  }
  if (channel === 'experimental' && !allowExperimental) {
    reasons.push('Experimental channel requires explicit student opt-in confirmation');
  }
  if (pinnedReleaseId && manifest.releaseId !== pinnedReleaseId) {
    reasons.push(`Release ID ${manifest.releaseId} does not match pinned release ${pinnedReleaseId}`);
  }

  const sigCheck = await verifyManifestSignature(manifest, trustStore, { allowCiTestKeys });
  if (!sigCheck.ok) {
    reasons.push(...sigCheck.reasons);
  }

  const artifact = manifest.artifact || {};
  const target = manifest.target || {};
  const prov = manifest.provenance || {};

  if (!isUrlInAllowlist(artifact.url, allowedOrigins)) {
    reasons.push(`Artifact URL outside release origin allowlist: ${String(artifact.url)}`);
  }

  if (!Number.isInteger(artifact.byteLength) || artifact.byteLength < 256) {
    reasons.push(`Invalid artifact byteLength: ${String(artifact.byteLength)}`);
  } else if (!Number.isInteger(target.appSlotSize) || artifact.byteLength > target.appSlotSize) {
    reasons.push(`Oversize artifact (${artifact.byteLength} B) exceeds target appSlotSize (${target.appSlotSize} B)`);
  }

  if (!/^[0-9a-f]{64}$/.test(String(artifact.sha256 || ''))) {
    reasons.push('Malformed artifact SHA-256 digest in manifest');
  }

  if (prov.verificationStage === 'ci-fixture' && !allowSimulatedWrite) {
    reasons.push('CI verification fixture is not bootable device firmware; hardware flashing is blocked');
  }

  // USB VID/PID or board name inference NEVER suffices: require fresh explicitly observed identity, revision, chip, and layout/slot.
  const hasExplicitIdentity = Boolean(
    deviceIdentity &&
    deviceIdentity.confirmed === true &&
    deviceIdentity.layoutQualified === true &&
    deviceIdentity.boardId &&
    deviceIdentity.revision &&
    deviceIdentity.chip &&
    deviceIdentity.layoutId &&
    deviceIdentity.appSlotOffset,
  );
  if (!hasExplicitIdentity || deviceIdentity.identitySource === 'inferred-from-board-name' || deviceIdentity.fresh === false) {
    reasons.push('Fresh explicitly observed board firmware identity, revision, chip, and partition layout/slot are required before enabling writes');
  } else {
    if (deviceIdentity.boardId !== target.boardId) {
      reasons.push(`Board mismatch: device=${deviceIdentity.boardId}, manifest=${target.boardId}`);
    }
    if (deviceIdentity.revision !== target.revision) {
      reasons.push(`Revision mismatch: device=${deviceIdentity.revision}, manifest=${target.revision}`);
    }
    if (deviceIdentity.chip !== target.chip) {
      reasons.push(`Chip mismatch: device=${deviceIdentity.chip}, manifest=${target.chip}`);
    }
    if (deviceIdentity.layoutId !== target.layoutId || deviceIdentity.appSlotOffset !== target.appSlotOffset) {
      reasons.push(`Partition layout mismatch: device=${deviceIdentity.layoutId}@${deviceIdentity.appSlotOffset}, manifest=${target.layoutId}@${target.appSlotOffset}`);
    }
    if (selectedBoard && selectedBoard.boardId && selectedBoard.boardId !== target.boardId) {
      reasons.push(`Selected UI board (${selectedBoard.boardId}) disagrees with manifest target (${target.boardId})`);
    }
  }

  if (artifactBytes !== null) {
    const bytes = artifactBytes instanceof Uint8Array ? artifactBytes : new Uint8Array(artifactBytes);
    if (bytes.length !== artifact.byteLength) {
      reasons.push(`Artifact length mismatch/truncated download: got ${bytes.length} B, expected ${artifact.byteLength} B`);
    }
    const actualSha = await sha256Hex(bytes);
    if (actualSha !== artifact.sha256) {
      reasons.push(`Artifact SHA-256 mismatch: got ${actualSha}, expected ${artifact.sha256}`);
    }
    const magic = Number.parseInt(String(artifact.imageMagic || '0xe9'), 16);
    if (bytes.length < 1 || bytes[0] !== magic) {
      reasons.push(`Invalid image header byte 0x${bytes[0]?.toString(16) || '??'} (expected ${artifact.imageMagic})`);
    }
  }

  if (target.dualSlotOta === false) {
    warnings.push('Target board uses a 1-slot layout: USB app-slot writes only; device-pull OTA is unsupported.');
  }

  return {
    allowed: reasons.length === 0,
    reasons,
    warnings,
    trustTier: sigCheck.keyEntry?.trustTier || null,
  };
}

export function evaluatePostBootVersion({ expectedVersion, expectedBoardId, observedTelemetry, rebootIssuedAtMs = null }) {
  if (!observedTelemetry || typeof observedTelemetry !== 'object') {
    return { confirmed: false, reason: 'No post-reboot serial telemetry observed' };
  }
  if (!expectedBoardId) {
    return { confirmed: false, reason: 'Missing expectedBoardId for post-boot verification' };
  }
  if (!observedTelemetry.boardId) {
    return { confirmed: false, reason: 'Post-boot telemetry missing observed boardId (version-only sample rejected)' };
  }
  if (!observedTelemetry.version) {
    return { confirmed: false, reason: 'Device telemetry missing running version' };
  }
  if (observedTelemetry.freshPostBoot !== true) {
    return { confirmed: false, reason: 'Post-boot telemetry lacks fresh post-reboot event confirmation' };
  }
  if (rebootIssuedAtMs !== null && (!Number.isFinite(observedTelemetry.observedAtMs) || observedTelemetry.observedAtMs <= rebootIssuedAtMs)) {
    return { confirmed: false, reason: 'Observed telemetry predates or equals reboot request timestamp (stale sample rejected)' };
  }
  if (observedTelemetry.boardId !== expectedBoardId) {
    return {
      confirmed: false,
      reason: `Post-boot board mismatch: observed ${observedTelemetry.boardId}, expected ${expectedBoardId}`,
    };
  }
  if (observedTelemetry.version !== expectedVersion) {
    return {
      confirmed: false,
      reason: `Post-boot version mismatch: observed ${observedTelemetry.version}, expected ${expectedVersion}`,
    };
  }
  return { confirmed: true, reason: `Observed fresh post-boot running ${observedTelemetry.version} on ${observedTelemetry.boardId}` };
}
