// SPDX-License-Identifier: MIT
/**
 * Real fail-closed ESP32 app-slot browser flash adapter backed by pinned esptool-js@0.7.1.
 * Enforces backup review, fresh firmware identity, ROM continuity & security info,
 * installed partition-table digest & app-entry bounds, exact byte readback, fresh post-boot
 * verification, and post-intent unknown/recovery failure handling (never auto-write retry).
 */

import { evaluateInstallGate, evaluatePostBootVersion, sha256Hex } from './manifest_policy.js';

export const PARTITION_TABLE_OFFSET = 0x8000;
export const PARTITION_TABLE_SIZE = 0x1000;
export const MIN_APP_OFFSET = 0x10000;

async function defaultLoadEsptool() {
  return import('../vendor/esptool-js/bundle.js');
}

export function normalizeChipName(name) {
  if (typeof name !== 'string') {
    return '';
  }
  return name.toLowerCase().replace(/[^a-z0-9]/g, '');
}

export function findFirstMismatchOffset(expected, actual) {
  if (!(expected instanceof Uint8Array) || !(actual instanceof Uint8Array)) {
    return 0;
  }
  const len = Math.min(expected.length, actual.length);
  for (let i = 0; i < len; i += 1) {
    if (expected[i] !== actual[i]) {
      return i;
    }
  }
  if (expected.length !== actual.length) {
    return len;
  }
  return -1;
}

function sameUsbPortInfo(a, b) {
  if (!a || !b) {
    return true;
  }
  if (a.usbVendorId !== undefined && b.usbVendorId !== undefined && a.usbVendorId !== b.usbVendorId) {
    return false;
  }
  if (a.usbProductId !== undefined && b.usbProductId !== undefined && a.usbProductId !== b.usbProductId) {
    return false;
  }
  return true;
}

export async function parseEspPartitionTable(rawBytes) {
  if (!(rawBytes instanceof Uint8Array) || rawBytes.length < 0xC00) {
    return { ok: false, entries: [], sha256: null, sha256Core3k: null, reasons: ['Partition table readback truncated (<3072 bytes)'] };
  }
  const sha256 = await sha256Hex(rawBytes);
  const sha256Core3k = await sha256Hex(rawBytes.subarray(0, 0xC00));
  const view = new DataView(rawBytes.buffer, rawBytes.byteOffset, rawBytes.byteLength);
  const entries = [];
  const reasons = [];

  for (let off = 0; off + 32 <= 0xC00; off += 32) {
    const magic = view.getUint16(off, true);
    if (magic === 0xFFFF) {
      let allFf = true;
      for (let i = 0; i < 32; i += 1) {
        if (rawBytes[off + i] !== 0xFF) {
          allFf = false;
          break;
        }
      }
      if (allFf) break;
      reasons.push(`Invalid erased partition marker at +0x${off.toString(16)}`);
      break;
    }
    if (magic === 0xEBEB) {
      // Standard ESP-IDF MD5 checksum entry terminates the partition list.
      break;
    }
    if (magic !== 0x50AA) {
      reasons.push(`Invalid partition magic 0x${magic.toString(16)} at +0x${off.toString(16)}`);
      break;
    }

    const type = rawBytes[off + 2];
    const subtype = rawBytes[off + 3];
    const pOffset = view.getUint32(off + 4, true);
    const pSize = view.getUint32(off + 8, true);
    let labelEnd = off + 28;
    for (let i = off + 12; i < off + 28; i += 1) {
      if (rawBytes[i] === 0) {
        labelEnd = i;
        break;
      }
    }
    const label = new TextDecoder().decode(rawBytes.subarray(off + 12, labelEnd));
    const flags = view.getUint32(off + 28, true);

    if (pSize === 0 || (pOffset % 0x1000) !== 0 || (pSize % 0x1000) !== 0) {
      reasons.push(`Unaligned or zero-size partition '${label}' (${pOffset.toString(16)}/${pSize.toString(16)})`);
    }

    entries.push({
      type,
      subtype,
      offset: pOffset,
      size: pSize,
      label,
      flags,
      isApp: type === 0x00,
    });
  }

  if (entries.length === 0) {
    reasons.push('No valid partition entries decoded from 0x8000');
  } else {
    const sorted = [...entries].sort((a, b) => a.offset - b.offset);
    for (let i = 1; i < sorted.length; i += 1) {
      if (sorted[i].offset < sorted[i - 1].offset + sorted[i - 1].size) {
        reasons.push(`Overlapping partitions '${sorted[i - 1].label}' and '${sorted[i].label}'`);
      }
    }
  }

  return {
    ok: reasons.length === 0,
    entries,
    sha256,
    sha256Core3k,
    reasons,
  };
}

export function evaluateRomSecurityInfo(securityInfo) {
  if (!securityInfo || typeof securityInfo !== 'object') {
    return { ok: false, reasons: ['Missing ROM GET_SECURITY_INFO response'] };
  }
  const reasons = [];
  const rawFlags = Number.isFinite(securityInfo.flags) ? securityInfo.flags : 0;
  const parsed = securityInfo.parsedFlags || {
    SECURE_BOOT_EN: Boolean(rawFlags & 0x01),
    SECURE_BOOT_AGGRESSIVE_REVOKE: Boolean(rawFlags & 0x02),
    SECURE_DOWNLOAD_ENABLE: Boolean(rawFlags & 0x04),
    DIS_USB: Boolean(rawFlags & 0x100),
  };

  if (parsed.SECURE_BOOT_EN) {
    reasons.push('Target has hardware Secure Boot enabled (unqualified unsigned bootloader/app writes blocked)');
  }
  if (parsed.SECURE_DOWNLOAD_ENABLE) {
    reasons.push('Target has SECURE_DOWNLOAD_ENABLE active');
  }
  if (parsed.DIS_USB) {
    reasons.push('Target has DIS_USB fuse set');
  }
  const cryptCnt = Number(securityInfo.flashCryptCnt || 0);
  if (!Number.isFinite(cryptCnt) || cryptCnt !== 0) {
    reasons.push(`Target flash encryption fuses active (flashCryptCnt=${String(securityInfo.flashCryptCnt)})`);
  }

  return { ok: reasons.length === 0, reasons };
}

export class EsptoolAppSlotAdapter {
  constructor({
    port = null,
    serialDriver = null,
    targetProfile = null,
    loadEsptool = defaultLoadEsptool,
    transportFactory = null,
    loaderFactory = null,
    terminal = null,
    baudRate = 115200,
    flashBaudRate = 460800,
    nowFn = () => Date.now(),
  } = {}) {
    this.port = port;
    this.serialDriver = serialDriver;
    this.targetProfile = targetProfile;
    this.loadEsptool = loadEsptool;
    this.transportFactory = transportFactory;
    this.loaderFactory = loaderFactory;
    this.terminal = terminal || {
      clean() {},
      writeLine() {},
      write() {},
    };
    this.baudRate = baudRate;
    this.flashBaudRate = flashBaudRate;
    this.nowFn = nowFn;

    this.state = 'idle';
    this.writeIntentEntered = false;
    this.recoveryRequired = false;
    this.canAutoRetryWrite = false;
    this.stages = this._freshStages();
  }

  _freshStages() {
    return {
      connected: Boolean(this.serialDriver?.connected),
      preflightIdentity: false,
      releaseGate: false,
      backupReviewed: false,
      romIdentityAndSecurity: false,
      partitionTableVerified: false,
      writeComplete: false,
      readbackVerified: false,
      rebooted: false,
      runningVersionConfirmed: false,
    };
  }

  _blockBeforeWrite(reasonList) {
    this.state = 'blocked_before_write';
    return {
      ok: false,
      state: this.state,
      recoveryRequired: false,
      canAutoRetryWrite: false,
      stages: { ...this.stages },
      reasons: Array.isArray(reasonList) ? reasonList : [String(reasonList)],
    };
  }

  _failPostIntentUnknown(reasonList) {
    this.state = 'failed_post_intent_unknown_recovery';
    this.recoveryRequired = true;
    this.canAutoRetryWrite = false;
    return {
      ok: false,
      state: this.state,
      recoveryRequired: true,
      canAutoRetryWrite: false,
      stages: { ...this.stages },
      reasons: Array.isArray(reasonList) ? reasonList : [String(reasonList)],
    };
  }

  async flashAppSlot({
    manifest,
    trustStore,
    artifactBytes,
    backupReview = null,
    selectedBoard = null,
    selectedChannel = null,
    pinnedReleaseId = null,
    allowExperimental = false,
    onProgress = null,
  } = {}) {
    if (this.recoveryRequired || this.state === 'failed_post_intent_unknown_recovery') {
      return {
        ok: false,
        state: this.state,
        recoveryRequired: true,
        canAutoRetryWrite: false,
        stages: { ...this.stages },
        reasons: [
          'Previous flash attempt failed after write intent; flash state is unknown/recovery-required and automatic write retry is strictly blocked.',
        ],
      };
    }

    this.writeIntentEntered = false;
    this.stages = this._freshStages();

    // Gate 1: Explicit reviewed backup & recovery confirmation BEFORE touching port or ROM
    if (!backupReview || backupReview.confirmed !== true || backupReview.backupVerified !== true || backupReview.recoveryGuideReviewed !== true) {
      return this._blockBeforeWrite(['Verified private backup confirmation and recovery guide review are required before ROM access']);
    }
    this.stages.backupReviewed = true;

    if (!this.serialDriver?.connected || !this.port) {
      return this._blockBeforeWrite(['No connected USB Web Serial port for preflight identity check']);
    }
    if (!this.targetProfile?.expectedPartitionTableSha256) {
      return this._blockBeforeWrite(['Target board profile lacks an enrolled partition table SHA-256 baseline']);
    }
    if (!(artifactBytes instanceof Uint8Array) || artifactBytes.length < 256) {
      return this._blockBeforeWrite(['Artifact bytes missing or too short']);
    }

    const prePortInfo = typeof this.port.getInfo === 'function' ? this.port.getInfo() : {};

    // Gate 2: Fresh running firmware identity (?) + strict production release gate BEFORE ROM entry
    this.state = 'preflight_identity';
    const freshId = await this.serialDriver.identify({ timeoutMs: 2500 });
    if (!freshId?.confirmed || freshId.fresh === false) {
      return this._blockBeforeWrite([freshId?.reason || 'Fresh pre-flash running firmware identity (?) failed']);
    }
    this.stages.preflightIdentity = true;

    this.state = 'gate_check';
    const gate = await evaluateInstallGate({
      manifest,
      trustStore,
      deviceIdentity: freshId,
      selectedBoard,
      selectedChannel,
      pinnedReleaseId,
      allowExperimental,
      allowCiTestKeys: false,
      allowSimulatedWrite: false,
      artifactBytes,
    });
    if (!gate.allowed) {
      return this._blockBeforeWrite(gate.reasons);
    }

    const targetOffset = Number.parseInt(String(manifest?.target?.appSlotOffset || ''), 16);
    if (!Number.isInteger(targetOffset) || targetOffset < MIN_APP_OFFSET) {
      return this._blockBeforeWrite([`Refusing non-app offset ${String(manifest?.target?.appSlotOffset)}`]);
    }
    if (this.targetProfile.expectedAppOffset) {
      const profileOffset = Number.parseInt(String(this.targetProfile.expectedAppOffset), 16);
      if (targetOffset !== profileOffset) {
        return this._blockBeforeWrite([`Manifest offset 0x${targetOffset.toString(16)} mismatches enrolled profile offset 0x${profileOffset.toString(16)}`]);
      }
    }
    this.stages.releaseGate = true;

    let transport = null;
    let loader = null;
    try {
      // Gate 3: Transition cleanly to ROM bootloader and verify same device continuity
      this.state = 'rom_sync';
      if (typeof this.serialDriver.suspendForRom === 'function') {
        await this.serialDriver.suspendForRom();
      }
      const postSuspendPortInfo = typeof this.port.getInfo === 'function' ? this.port.getInfo() : {};
      if (!sameUsbPortInfo(prePortInfo, postSuspendPortInfo)) {
        return this._blockBeforeWrite(['USB VID/PID changed across ROM entry; refusing flash']);
      }

      const mod = (!this.transportFactory || !this.loaderFactory) ? await this.loadEsptool() : null;
      transport = this.transportFactory ? this.transportFactory(this.port) : new mod.Transport(this.port, false);
      loader = this.loaderFactory
        ? this.loaderFactory({ transport, baudrate: this.flashBaudRate, romBaudrate: this.baudRate, terminal: this.terminal })
        : new mod.ESPLoader({ transport, baudrate: this.flashBaudRate, romBaudrate: this.baudRate, terminal: this.terminal });

      const resetMode = this.targetProfile.resetMode || 'usb_reset';
      await loader.main(resetMode);
      if (loader.IS_STUB !== true) {
        return this._blockBeforeWrite(['esptool stub flasher is required for bounded partition/byte readback verification']);
      }
      if (normalizeChipName(loader.chip?.CHIP_NAME) !== normalizeChipName(manifest.target.chip)) {
        return this._blockBeforeWrite([`ROM chip '${loader.chip?.CHIP_NAME}' disagrees with manifest chip '${manifest.target.chip}'`]);
      }

      if (typeof transport.getVid === 'function' || typeof transport.getPid === 'function') {
        const romVid = typeof transport.getVid === 'function' ? transport.getVid() : undefined;
        const romPid = typeof transport.getPid === 'function' ? transport.getPid() : undefined;
        if (!sameUsbPortInfo(prePortInfo, { usbVendorId: romVid, usbProductId: romPid })) {
          return this._blockBeforeWrite(['Transport USB VID/PID changed during ROM sync']);
        }
      }

      const expectedMac = (this.targetProfile.expectedMac || freshId.rawKv?.mac || '').toLowerCase();
      if (typeof loader.chip?.readMac === 'function') {
        const observedMac = String(await loader.chip.readMac(loader) || '').toLowerCase();
        if (expectedMac && observedMac !== expectedMac) {
          return this._blockBeforeWrite([`ROM MAC '${observedMac}' does not match pre-flash target MAC '${expectedMac}'`]);
        }
      }

      // Gate 4: ROM Security State
      this.state = 'rom_inspect';
      const secInfo = await loader.getSecurityInfo();
      const secCheck = evaluateRomSecurityInfo(secInfo);
      if (!secCheck.ok) {
        return this._blockBeforeWrite(secCheck.reasons);
      }
      this.stages.romIdentityAndSecurity = true;

      // Gate 5: Verify installed partition table digest, entry offset, type (app), label & capacity
      const ptBytes = await loader.readFlash(PARTITION_TABLE_OFFSET, PARTITION_TABLE_SIZE);
      const pt = await parseEspPartitionTable(ptBytes);
      if (!pt.ok) {
        return this._blockBeforeWrite(pt.reasons);
      }
      if (pt.sha256 !== this.targetProfile.expectedPartitionTableSha256) {
        return this._blockBeforeWrite([
          `Installed partition table SHA-256 ${pt.sha256} does not match expected ${this.targetProfile.expectedPartitionTableSha256}`,
        ]);
      }

      const appEntry = pt.entries.find((e) => e.offset === targetOffset);
      if (!appEntry) {
        return this._blockBeforeWrite([`No partition entry starts at 0x${targetOffset.toString(16)}`]);
      }
      if (!appEntry.isApp) {
        return this._blockBeforeWrite([`Refusing write to non-app partition '${appEntry.label}' (type=0x${appEntry.type.toString(16)})`]);
      }
      if (this.targetProfile.expectedAppPartitionLabel && appEntry.label !== this.targetProfile.expectedAppPartitionLabel) {
        return this._blockBeforeWrite([`App partition label '${appEntry.label}' != expected '${this.targetProfile.expectedAppPartitionLabel}'`]);
      }
      if (appEntry.size !== manifest.target.appSlotSize || artifactBytes.length > appEntry.size) {
        return this._blockBeforeWrite([`Partition capacity (${appEntry.size} B) disagrees with manifest/artifact (${manifest.target.appSlotSize}/${artifactBytes.length} B)`]);
      }
      this.stages.partitionTableVerified = true;

      // Post-Intent Phase: App-slot-only write (never eraseAll, never multiple entries, never non-app)
      this.writeIntentEntered = true;
      this.state = 'writing_app_slot';
      await loader.writeFlash({
        fileArray: [{ data: artifactBytes, address: targetOffset }],
        flashSize: 'keep',
        flashMode: 'keep',
        flashFreq: 'keep',
        eraseAll: false,
        compress: true,
        reportProgress: onProgress || undefined,
      });
      this.stages.writeComplete = true;

      // Exact byte-for-byte & SHA-256 readback verification
      this.state = 'reading_back';
      const readback = await loader.readFlash(targetOffset, artifactBytes.length);
      const mismatchAt = findFirstMismatchOffset(artifactBytes, readback);
      if (mismatchAt !== -1) {
        return this._failPostIntentUnknown([`Readback byte mismatch at +0x${mismatchAt.toString(16)} (manual recovery required; auto-retry blocked)`]);
      }
      const rbSha = await sha256Hex(readback);
      if (rbSha !== manifest.artifact.sha256) {
        return this._failPostIntentUnknown([`Readback SHA-256 mismatch: ${rbSha} != ${manifest.artifact.sha256}`]);
      }
      this.stages.readbackVerified = true;

      // Reboot & verify fresh post-boot board + running version
      this.state = 'rebooting';
      const rebootIssuedAtMs = this.nowFn();
      await loader.after('hard_reset');
      await transport.disconnect();
      transport = null;
      this.stages.rebooted = true;

      this.state = 'confirming_post_boot';
      if (typeof this.serialDriver.resumeAfterRom === 'function') {
        await this.serialDriver.resumeAfterRom({ baudRate: this.baudRate, expectedPortInfo: prePortInfo });
      }
      const postId = await this.serialDriver.identify({ timeoutMs: 5000 });
      const postBoot = evaluatePostBootVersion({
        expectedVersion: manifest.version,
        expectedBoardId: manifest.target.boardId,
        observedTelemetry: postId
          ? {
              boardId: postId.boardId,
              version: postId.version,
              freshPostBoot: Boolean(postId.confirmed && postId.fresh),
              observedAtMs: postId.observedAtMs,
            }
          : null,
        rebootIssuedAtMs,
      });
      if (!postBoot.confirmed) {
        return this._failPostIntentUnknown([postBoot.reason]);
      }

      this.stages.runningVersionConfirmed = true;
      this.state = 'verified_complete';
      return {
        ok: true,
        state: this.state,
        recoveryRequired: false,
        canAutoRetryWrite: false,
        stages: { ...this.stages },
        postBoot,
        reasons: [],
      };
    } catch (err) {
      const msg = err?.message || String(err);
      if (this.writeIntentEntered) {
        return this._failPostIntentUnknown([`Post-intent failure (${msg}); device flash state unknown — manual recovery required`]);
      }
      return this._blockBeforeWrite([`Pre-flash aborted before write: ${msg}`]);
    } finally {
      if (transport && typeof transport.disconnect === 'function') {
        try {
          await transport.disconnect();
        } catch {
          // ignore cleanup disconnect failure
        }
      }
    }
  }
}
