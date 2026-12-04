#!/usr/bin/env python3
"""Unit, provenance, baseline-invariance, and Pages export tests for ModMount v0.2 (R2) & /modmount/."""

from __future__ import annotations

import hashlib
import json
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MOD_DIR = ROOT / "projects/3d-printed-designs/modular-accessory-mounts"
REV_V02 = MOD_DIR / "revisions/v0.2"
VIEWER_DIR = MOD_DIR / "viewer"


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def find_working_esm_runner() -> list[str]:
    node = shutil.which("node")
    if node:
        probe = subprocess.run([node, "-e", "process.exit(0)"], capture_output=True, text=True)
        if probe.returncode == 0:
            return [node]
    jsc = Path("/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/Helpers/jsc")
    if jsc.is_file():
        return [str(jsc), "-m"]
    raise RuntimeError("Neither working `node` nor macOS `jsc -m` ES module runner found")


class ModMountDashboardTest(unittest.TestCase):
    def test_v01_archive_and_case_baselines_untouched(self) -> None:
        v01_geom = json.loads((MOD_DIR / "verification/geometry-verification.json").read_text())
        v01_slice = json.loads((MOD_DIR / "verification/slicer-verification.json").read_text())

        self.assertEqual(
            sha256_file(MOD_DIR / "cad/modmount.scad"),
            v01_geom["source_sha256"]["modmount.scad"],
        )
        self.assertEqual(
            sha256_file(MOD_DIR / "cad/parameters.json"),
            v01_geom["source_sha256"]["parameters.json"],
        )
        for minfo in v01_geom["meshes"].values():
            self.assertEqual(sha256_file(MOD_DIR / minfo["file"]), minfo["sha256"])
        for pinfo in v01_slice["exported_3mf_plates"].values():
            self.assertEqual(sha256_file(MOD_DIR / pinfo["file"]), pinfo["sha256"])

        dc_dir = ROOT / "projects/3d-printed-designs/ditherCam"
        dc_expected = json.loads((dc_dir / "verification/model-sha256.json").read_text())
        for fname, exp in dc_expected.items():
            sub = "print" if fname.startswith("Camera-print") else "cad"
            self.assertEqual(sha256_file(dc_dir / sub / fname), exp)

        rm_step = (
            ROOT
            / "projects/3d-printed-designs/retro-mini/reference/cad/Retro-Mini-Original-Unibody-Rounded.step"
        )
        self.assertEqual(
            sha256_file(rm_step),
            "710243468fe371c17e774491d1e734467db921cebe1966710e5d382b2798022d",
        )

    def test_v02_part_ids_provenance_and_dual_printer_reports(self) -> None:
        part_ids = json.loads((REV_V02 / "part-ids.json").read_text())
        prov = json.loads((VIEWER_DIR / "provenance.json").read_text())
        slicer = json.loads((REV_V02 / "verification/slicer-verification.json").read_text())
        text_tp = json.loads((REV_V02 / "verification/text-legibility-and-toolpaths.json").read_text())

        self.assertEqual(part_ids["part_revision"], "R2")
        self.assertEqual(part_ids["interface_version"], "opentoy-modmount-v0.1")
        self.assertEqual(len(part_ids["parts"]), 12)

        seen_codes = set()
        for pid, pmeta in part_ids["parts"].items():
            code = pmeta["short_code"]
            self.assertTrue(code.endswith(" R2"), f"{pid} short_code missing R2: {code}")
            self.assertNotIn(code, seen_codes)
            seen_codes.add(code)
            stl_rel = f"projects/3d-printed-designs/modular-accessory-mounts/{pmeta['stl_file']}"
            self.assertEqual(sha256_file(ROOT / stl_rel), pmeta["stl_sha256"])
            self.assertEqual(prov["sourceSha256"][stl_rel], pmeta["stl_sha256"])
            self.assertEqual(pmeta["shells"], 1)
            self.assertTrue(text_tp["parts"][pid]["snapmaker_u1_toolpaths"]["all_characters_resolved_in_gcode"])
            self.assertTrue(text_tp["parts"][pid]["bambu_a1_mini_toolpaths"]["all_characters_resolved_in_gcode"])

        for rel_path, exp_sha in prov["sourceSha256"].items():
            self.assertEqual(sha256_file(ROOT / rel_path), exp_sha, f"Provenance mismatch: {rel_path}")

        self.assertIn("snapmaker_u1", slicer["printers"])
        self.assertIn("bambu_a1_mini", slicer["printers"])
        for plate_meta in slicer["exported_3mf_plates"].values():
            self.assertTrue(plate_meta["fits_bambu_a1_mini_180x180"])
            self.assertTrue(plate_meta["fits_snapmaker_u1_270x270"])
            self.assertFalse(plate_meta["contains_gcode_or_machine_credentials"])

    def test_viewer_offline_safety_and_acceptance_wording(self) -> None:
        acceptance = (MOD_DIR / "ACCEPTANCE.md").read_text()
        self.assertIn("insulated, non-conductive", acceptance)
        self.assertIn("never bare exposed metal coins or washers", acceptance)
        self.assertNotIn("dummy mass (e.g., coins/washers)", acceptance)

        for js_file in sorted(VIEWER_DIR.glob("*.js")):
            src = js_file.read_text()
            for forbidden_sink in ("innerHTML", "outerHTML", "insertAdjacentHTML", "document.write", "eval("):
                self.assertNotIn(forbidden_sink, src, f"Unsafe DOM/JS sink in {js_file.name}: {forbidden_sink}")
            self.assertIsNone(
                re.search(r"https?://", src),
                f"Runtime viewer module {js_file.name} must not depend on external URLs",
            )

        html = (VIEWER_DIR / "index.html").read_text()
        self.assertIsNone(re.search(r"https?://", html), "Source viewer index.html must stay 100% offline/relative")

    def test_pages_exporter_bundles_modmount_assets_and_links(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            out = Path(td) / "site"
            proc = subprocess.run(
                ["python3", str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(out)],
                cwd=ROOT,
                capture_output=True,
                text=True,
                check=True,
            )
            self.assertIn("local links passed", proc.stdout)
            mm_out = out / "modmount"
            self.assertTrue((mm_out / "index.html").is_file())
            bundle = json.loads((mm_out / 'runtime-bundle.json').read_text())
            entry = mm_out / bundle['module']
            self.assertTrue(entry.is_file())
            self.assertTrue((entry.parent / 'vendor/three.core.min.js').is_file())
            exported_html = (mm_out / 'index.html').read_text()
            self.assertIn('./'+bundle['module'], exported_html)
            self.assertIn('runtime/'+bundle['bundle']+'/styles.css', exported_html)
            for module in entry.parent.rglob('*.js'):
                for imported in re.findall(r'''["'](\./[^"']+\.js)["']''', module.read_text()):
                    self.assertTrue((module.parent / imported).is_file(), f'Missing bundled module: {imported}')
            self.assertTrue((mm_out / "revisions/v0.2/part-ids.json").is_file())
            self.assertEqual(
                sha256_file(mm_out / "revisions/v0.2/part-ids.json"),
                sha256_file(REV_V02 / "part-ids.json"),
            )
            self.assertEqual(len(list((mm_out / "revisions/v0.2/print").glob("*.stl"))), 12)
            self.assertEqual(len(list((mm_out / "revisions/v0.2/print").glob("*.3mf"))), 3)
            self.assertEqual(len(list((mm_out / "revisions/v0.2/cad/sim").glob("*.stl"))), 4)

    def test_javascript_bench_state_isolation_persistence_and_xss_safety(self) -> None:
        runner = find_working_esm_runner()
        part_ids_json_str = (REV_V02 / "part-ids.json").read_text()
        bench_state_url = (VIEWER_DIR / "bench-state.js").as_uri()
        storage_url = (VIEWER_DIR / "storage.js").as_uri()
        bench_data_url = (VIEWER_DIR / "bench-data.js").as_uri()
        scene_url = (VIEWER_DIR / "scene-controller.js").as_uri()

        js_test = f"""
import {{ createSceneController }} from {json.dumps(scene_url)};
import {{ createBenchController }} from {json.dumps(bench_state_url)};
import {{ createStorageAdapter, sanitizePlainText }} from {json.dumps(storage_url)};
import {{ BENCH_STEPS, computeKinematicState }} from {json.dumps(bench_data_url)};

function assert(cond, msg) {{
  if (!cond) throw new Error('JS ASSERT FAILED: ' + msg);
}}

const manifest = {part_ids_json_str};

// Variant-specific guides must never instruct a comparator user to install a clip.
const variantCtrl=createBenchController({{partIdsManifest:manifest,storageAdapter:createStorageAdapter(null)}});
variantCtrl.selectVariant('duplo_comparator');
let variantSnap=variantCtrl.getSnapshot();
assert(variantSnap.stepCount === 3, 'comparator needs its own three tests');
assert(variantSnap.stepSummaries.every(s=>s.id.startsWith('comparator_')), 'comparator cannot inherit clip tests');
assert(variantSnap.activeStep.action.includes('underneath'), 'comparator base ID is underneath');
assert(variantSnap.selectedParts.every(p=>p.labelBbox.length===6), 'source ID bounds must reach renderer');
let rejected=false;
try {{variantCtrl.saveStepObservation({{stepId:'step_02_clip_install_and_pinch',result:'Pass'}});}} catch(e) {{rejected=true;}}
assert(rejected,'irrelevant coupon test cannot be saved on comparator');
for(const variantId of ['retromini_slot_C','retromini_slot_L','dithercam_rear_sole']) {{
  variantCtrl.selectVariant(variantId);
  const actual=variantCtrl.getSnapshot();
  assert(actual.variantId === variantId, 'case variant must exist');
  assert(actual.stepCount===3 && actual.stepSummaries.every(s=>s.id.startsWith('case_')), 'case guide must omit 32mm coupon test');
  variantCtrl.selectStep(999);
  assert(variantCtrl.getSnapshot().activeStepIndex===2,'case step navigation clamps correctly');
  assert(variantCtrl.exportCurrentRecordJson().tests.length===3,'case export must match visible tests');
}}
assert(variantCtrl.exportCurrentRecordJson().benchGuideVersion==='0.2.1','export needs guide version');

// 1. Mock working localStorage
function makeMemoryStorage() {{
  const map = new Map();
  return {{
    getItem: (k) => (map.has(k) ? map.get(k) : null),
    setItem: (k, v) => map.set(k, String(v)),
    removeItem: (k) => map.delete(k),
  }};
}}

const backing = makeMemoryStorage();
const ctrl = createBenchController({{
  partIdsManifest: manifest,
  storageAdapter: createStorageAdapter(backing),
  nowFn: () => '2026-12-03T23:30:00Z',
}});

// Default T2 nominal scene + R2 IDs + all steps Not tested
let snap = ctrl.getSnapshot();
assert(snap.variantId === 'coupon_T2', 'must default to coupon_T2');
const codes = snap.selectedParts.map((p) => p.shortCode);
assert(
  JSON.stringify(codes) === JSON.stringify(['SUB R2', 'FT2 R2', 'CLP R2']),
  'unexpected default T2 codes: ' + JSON.stringify(codes)
);
assert(snap.activeObservation.result === 'Not tested', 'default observation must be Not tested');
assert(snap.stepSummaries.every((s) => s.result === 'Not tested'), 'all 9 steps must start Not tested');

// 2. Animating poses & full Retro Mini two-leg route NEVER auto-passes any physical test
ctrl.selectVariant('retromini_slot_C');
snap = ctrl.getSnapshot();
assert(snap.kinematics.attachmentStatus === 'attachment_unqualified', 'Retro Mini must flag attachment_unqualified');
for (const t of [0.0, 0.2, 0.45, 0.68, 0.84, 1.0]) {{
  ctrl.setTimelineProgress(t);
}}
snap = ctrl.getSnapshot();
assert(snap.kinematics.designedState === 'removable', 't=1.0 must reach removable state');
assert(Math.abs(snap.kinematics.carrierPos[1] - 52.0) < 1e-6, 'Retro Mini must reach Y_local=+52 (Y_case=150)');
assert(Math.abs(snap.kinematics.carrierPos[2] - 18.2) < 1e-6, 'Retro Mini must hold dz=16 (Z_local=18.2)');
assert(snap.stepSummaries.every((s) => s.result === 'Not tested'), 'animation must NEVER set Pass');

// Regression: hold full pinch until seated; early release intersects keeper rails.
for (const v of ['coupon_T1', 'coupon_T2', 'coupon_T3', 'retromini_slot_C']) {{
  for (let n=0; n<54; n++) {{
    const k=computeKinematicState(v, 'timeline', 0.18+n*0.005);
    assert(k.clipMeshKind === 'pinched', 'insertion must hold full pinch until seated');
  }}
}}
// Getter access itself can throw SecurityError, not only setItem/getItem.
Object.defineProperty(globalThis, 'localStorage', {{configurable:true,get(){{throw new Error('Denied getter');}}}});
const deniedGetter = createStorageAdapter();
assert(!deniedGetter.isAccessible(), 'denied getter must enter memory fallback');
deniedGetter.saveAll({{scopes:{{example:{{result:'Not tested'}}}}}});
assert(deniedGetter.loadAll().scopes.example.result === 'Not tested', 'memory fallback must work');
delete globalThis.localStorage;

// Wrong-orientation poka-yoke pose
ctrl.setPosePreset('wrong_90');
assert(ctrl.getSnapshot().kinematics.designedState === 'orientation_blocked', 'wrong_90 must be blocked');

// 3. Per-variant, per-specimen, per-printer, per-material, and per-hash isolation
ctrl.selectVariant('coupon_T2');
ctrl.setSetupContext({{
  printerProfileId: 'snapmaker_u1_0p4_0p20_pla',
  materialLot: 'Snapmaker White PLA Lot A',
  specimenLabel: 'Clip #1',
}});
ctrl.saveStepObservation({{
  stepId: 'step_01_first_layer_and_id',
  result: 'Pass',
  measuredValue: '32.02',
  notes: 'Clean first layer',
}});
ctrl.saveStepObservation({{
  stepId: 'step_04_seat_play_and_release',
  result: 'Fail',
  measuredValue: '0.45',
  notes: '<img src=x onerror=alert(1)>\\u0000Slight corner burr',
}});
assert(ctrl.getSnapshot().stepSummaries[0].result === 'Pass', 'saved step 1 should be Pass');
assert(ctrl.getSnapshot().stepSummaries[3].result === 'Fail', 'saved step 4 should be Fail');

// Switch T2 -> T1: must NOT carry Pass!
ctrl.selectVariant('coupon_T1');
assert(ctrl.getSnapshot().selectedParts[1].shortCode === 'FT1 R2', 'T1 must select FT1 R2');
assert(ctrl.getSnapshot().stepSummaries.every((s) => s.result === 'Not tested'), 'T1 must be Not tested');

// Back to T2, switch Clip #1 -> Clip #2: must NOT carry Pass!
ctrl.selectVariant('coupon_T2');
ctrl.setSetupContext({{ specimenLabel: 'Clip #2' }});
assert(ctrl.getSnapshot().stepSummaries.every((s) => s.result === 'Not tested'), 'Clip #2 must be Not tested');
ctrl.saveStepObservation({{
  stepId: 'step_01_first_layer_and_id',
  result: 'Stopped',
  measuredValue: '',
  notes: 'Stopped on stringing',
}});

// Switch printer U1 -> A1 mini on Clip #1: must NOT carry Pass!
ctrl.setSetupContext({{ specimenLabel: 'Clip #1', printerProfileId: 'bambu_a1m_0p4_0p20_pla' }});
assert(ctrl.getSnapshot().stepSummaries.every((s) => s.result === 'Not tested'), 'A1 mini must start Not tested');

// Switch back to U1, change material lot: must NOT carry Pass!
ctrl.setSetupContext({{ printerProfileId: 'snapmaker_u1_0p4_0p20_pla', materialLot: 'Matte Gray PLA Lot B' }});
assert(ctrl.getSnapshot().stepSummaries.every((s) => s.result === 'Not tested'), 'New material must start Not tested');

// Restore exact setup -> reload persistence in a brand-new controller instance!
const ctrlReloaded = createBenchController({{
  partIdsManifest: manifest,
  storageAdapter: createStorageAdapter(backing),
  nowFn: () => '2026-12-03T23:35:00Z',
}});
assert(ctrlReloaded.getSnapshot().materialLot === 'Matte Gray PLA Lot B', 'reload must restore selected setup');
assert(ctrlReloaded.getSnapshot().stepSummaries.every(s => s.result === 'Not tested'), 'restored new lot must remain untested');
ctrlReloaded.setSetupContext({{
  printerProfileId: 'snapmaker_u1_0p4_0p20_pla',
  materialLot: 'Snapmaker White PLA Lot A',
  specimenLabel: 'Clip #1',
}});
const exp = ctrlReloaded.exportCurrentRecordJson();
assert(exp.schema === 'opentoy-modmount-bench-record-v0.2', 'export schema mismatch');
assert(exp.partRevision === 'R2' && exp.interfaceVersion === 'opentoy-modmount-v0.1', 'version metadata mismatch');
assert(exp.tests[0].result === 'Pass' && exp.tests[0].measuredValue === 32.02, 'exported Pass mismatch');
assert(exp.tests[1].result === 'Not tested' && exp.tests[1].measuredValue === null && exp.tests[1].recordedAt === null, 'untested step must not invent values');
assert(exp.tests[3].result === 'Fail' && exp.tests[3].notes === '<img src=x onerror=alert(1)>Slight corner burr', 'notes control-char strip / plain text roundtrip failed');

// Mutating STL hash invalidates old revision scope
const mutatedManifest = JSON.parse(JSON.stringify(manifest));
mutatedManifest.parts.coupon_foot_T2.stl_sha256 = 'ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff';
ctrlReloaded.setManifest(mutatedManifest);
assert(ctrlReloaded.getSnapshot().stepSummaries.every((s) => s.result === 'Not tested'), 'changed STL hash must isolate records');
ctrlReloaded.setManifest(manifest);

// Resetting Clip #1 leaves Clip #2 untouched
ctrlReloaded.resetCurrentScopeRecords();
assert(ctrlReloaded.getSnapshot().stepSummaries.every((s) => s.result === 'Not tested'), 'Clip #1 should be cleared');
ctrlReloaded.setSetupContext({{ specimenLabel: 'Clip #2' }});
assert(ctrlReloaded.getSnapshot().stepSummaries[0].result === 'Stopped', 'Clip #2 record must survive Clip #1 reset');

// 4. Inaccessible / throwing localStorage + reduced motion compliance
const blockedStorage = {{
  getItem: () => {{ throw new Error('SecurityError: storage disabled'); }},
  setItem: () => {{ throw new Error('SecurityError: storage disabled'); }},
  removeItem: () => {{ throw new Error('SecurityError: storage disabled'); }},
}};
const ctrlBlocked = createBenchController({{
  partIdsManifest: manifest,
  storageAdapter: createStorageAdapter(blockedStorage),
  reducedMotion: true,
}});
assert(ctrlBlocked.getSnapshot().storageAccessible === false, 'must detect blocked storage');
assert(Boolean(ctrlBlocked.getSnapshot().lastStorageWarning), 'must surface storage warning');
ctrlBlocked.setPlaying(true);
assert(ctrlBlocked.getSnapshot().isPlaying === false, 'reducedMotion must block continuous autoplay');
const ws = ctrlBlocked.saveStepObservation({{
  stepId: 'step_01_first_layer_and_id',
  result: 'Fail',
  measuredValue: null,
  notes: 'Session-only failure record',
}});
assert(ws.persistedToLocalStorage === false, 'blocked storage must report persistedToLocalStorage=false');
assert(ctrlBlocked.exportCurrentRecordJson().tests[0].result === 'Fail', 'in-memory export must still work when storage blocked');
assert(sanitizePlainText('  hello\\u0007world  ') === 'helloworld', 'sanitizePlainText failed');
"""
        with tempfile.TemporaryDirectory() as td:
            mjs = Path(td) / "modmount_suite.mjs"
            mjs.write_text(js_test)
            res = subprocess.run([*runner, str(mjs)], capture_output=True, text=True)
            self.assertEqual(
                res.returncode,
                0,
                f"JS bench suite failed under {runner}:\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}",
            )


if __name__ == "__main__":
    unittest.main()
