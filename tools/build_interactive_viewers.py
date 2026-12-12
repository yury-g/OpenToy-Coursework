#!/usr/bin/env python3
"""Export only interactive HTML viewers for GitHub Pages. READMEs remain the home."""
import argparse, hashlib, json, re, shutil, subprocess
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
REPO = 'https://github.com/yury-g/OpenToy-Coursework'

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', required=True, type=Path, help='Empty output directory')
    args = parser.parse_args()
    # Refuse to publish cached browser renderers after their canonical sources change.
    prov_paths = list((ROOT / 'devices').glob('*/wasm/provenance.json'))
    vibes_prov = ROOT / 'projects/vibes/viewer/wasm/provenance.json'
    if vibes_prov.is_file():
        prov_paths.append(vibes_prov)
    modmount_prov = ROOT / 'projects/3d-printed-designs/modular-accessory-mounts/viewer/provenance.json'
    if modmount_prov.is_file():
        prov_paths.append(modmount_prov)
    tour_dir = ROOT / 'projects/waveshare-7/app-suite/viewer'
    if (tour_dir / 'tour.html').is_file():
        tour_prov = tour_dir / 'tour-build.json'
        prov_paths.append(tour_prov)
        outputs = json.loads(tour_prov.read_text())['outputs']
        for name in ('tour-core.js', 'tour-core.wasm'):
            if hashlib.sha256((tour_dir / name).read_bytes()).hexdigest() != outputs.get(name):
                raise SystemExit(f'Rebuild Waveshare Grand Tour browser artifacts. Mismatch in {name}')
    for provenance in prov_paths:
        metadata = json.loads(provenance.read_text())
        if not metadata.get('sourceSha256'):
            raise SystemExit(f'Missing source hashes: {provenance.relative_to(ROOT)}')
        for relative, expected in metadata['sourceSha256'].items():
            source = ROOT / relative
            if not source.is_file() or hashlib.sha256(source.read_bytes()).hexdigest() != expected:
                raise SystemExit(f'Stale viewer WASM: {relative}; rebuild {provenance.parent.relative_to(ROOT)}')
    out = args.output.resolve()
    if out.exists() and any(out.iterdir()):
        parser.error('Output must be empty.')
    out.mkdir(parents=True, exist_ok=True)
    def write(path, text):
        p = out / path
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text)
    def copy(source, target):
        p = out / target
        p.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / source, p)
    flip = (ROOT/'projects/3d-printed-designs/ditherCam/index.html').read_text()
    flip = flip.replace('https://dithercam-assembly.narwhal2025.chatgpt.site/', 'assembly/')
    write('dithercam/index.html', flip)
    assembly = (ROOT/'projects/3d-printed-designs/ditherCam/assembly/index.html').read_text()
    assembly = assembly.replace('https://dithercam-assembly.narwhal2025.chatgpt.site/flip/', '../')
    assembly = assembly.replace('https://github.com/yury-g/OpenToy/', REPO+'/')
    write('dithercam/assembly/index.html', assembly)
    for p in (ROOT/'projects/3d-printed-designs/cyd-trifold/Folio Dashboard').glob('*.html'):
        copy(p.relative_to(ROOT), 'cyd-trifold/'+p.name)
    copy('projects/3d-printed-designs/cyd-trifold/Hinge comparison/Compare hinges.html', 'cyd-trifold/hinges.html')
    copy('companions/nearby-buddy/main/enclosure/viewer/index.html', 'nearby-buddy/index.html')
    copy('projects/reterminal-e1002/delsarte-loop/viewer/index.html', 'delsarte-eye/index.html')
    copy('projects/nesso-n1/delsarte-loop/simulator/index.html', 'delsarte-eye/nesso-simulator/index.html')
    installer_root = ROOT / 'installer'
    if (installer_root / 'index.html').is_file():
        installer_exts = {'.html', '.js', '.css', '.json', '.bin', '.svg', '.txt'}
        for p in sorted(installer_root.rglob('*')):
            if not p.is_file() or p.name.startswith('.') or p.suffix not in installer_exts:
                continue
            rel = p.relative_to(ROOT)
            if p.name == 'index.html':
                ihtml = p.read_text().replace('href="../LICENSE"', 'href="../LICENSE.txt"')
                write(rel, ihtml)
            else:
                copy(rel, rel)
    face=(ROOT/'docs/simulations/face-v2-fragment.html').read_text()
    write('face-v2/index.html', '''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>OpenToy · Doodle face</title><style>body{margin:0 auto;padding:28px;max-width:960px;background:#0b1017;color:#eef4f7;font:16px/1.5 system-ui}button{font:inherit;padding:8px 14px;margin:3px;border:1px solid #465563;border-radius:6px;background:#1c2835;color:inherit;cursor:pointer}button[aria-pressed=true]{background:#bcebd5;color:#122821}.viz-row{margin:12px 0}label{display:block}input[type=range]{width:100%;accent-color:#bcebd5}legend{font-weight:bold}select{font:inherit}a{color:#bcebd5}</style><a href="'''+REPO+'''/tree/main/projects/animatronic-eyes">Animatronic Eyes guide</a>'''+face+'</html>')
    devices_root = ROOT / 'devices'
    runtime_extensions = {'.html', '.js', '.css', '.json', '.wasm', '.txt', '.png', '.gif', '.svg', '.webp'}
    if (devices_root / 'shared').is_dir():
        for p in sorted((devices_root / 'shared').rglob('*')):
            if p.is_file() and not p.name.startswith('.') and p.suffix in runtime_extensions:
                copy(p.relative_to(ROOT), p.relative_to(ROOT))
        for dev_dir in sorted(devices_root.iterdir()):
            if not dev_dir.is_dir() or dev_dir.name == 'shared' or not (dev_dir / 'index.html').is_file():
                continue
            for p in sorted(dev_dir.rglob('*')):
                if not p.is_file() or p.name.startswith('.') or p.suffix not in runtime_extensions:
                    continue
                rel_in_dev = p.relative_to(dev_dir)
                if 'tools' in rel_in_dev.parts or p.suffix in {'.cpp', '.py', '.md'}:
                    continue
                if p.name == 'index.html':
                    dev_html = p.read_text()
                    dev_html = re.sub(
                        r'href="\.\./\.\./((?:projects|hardware|docs)/[^"]+)"',
                        lambda m: f'href="{REPO}/blob/main/{m.group(1)}"',
                        dev_html,
                    )
                    dev_html = dev_html.replace('href="../../LICENSE"', 'href="../../LICENSE.txt"')
                    write(p.relative_to(ROOT), dev_html)
                else:
                    copy(p.relative_to(ROOT), p.relative_to(ROOT))
    vibes_viewer = ROOT / 'projects/vibes/viewer'
    if (vibes_viewer / 'index.html').is_file():
        for p in sorted(vibes_viewer.rglob('*')):
            if not p.is_file() or p.name.startswith('.') or p.suffix not in runtime_extensions:
                continue
            rel_in_vibes = p.relative_to(vibes_viewer)
            if p.name == 'index.html':
                vhtml = p.read_text()
                vhtml = re.sub(
                    r'href="\.\./\.\./\.\./((?:projects|hardware|docs|library)/[^"]+)"',
                    lambda m: f'href="{REPO}/blob/main/{m.group(1)}"',
                    vhtml,
                )
                vhtml = vhtml.replace('href="../../../LICENSE"', 'href="../LICENSE.txt"')
                write(Path('vibes') / rel_in_vibes, vhtml)
            else:
                copy(p.relative_to(ROOT), Path('vibes') / rel_in_vibes)
    ws7_suite_viewer = ROOT / 'projects/waveshare-7/app-suite/viewer'
    if (ws7_suite_viewer / 'index.html').is_file():
        for p in sorted(ws7_suite_viewer.rglob('*')):
            if not p.is_file() or p.name.startswith('.') or p.suffix not in runtime_extensions:
                continue
            rel_in_ws7 = p.relative_to(ws7_suite_viewer)
            if p.name == 'index.html':
                whtml = p.read_text()
                whtml = whtml.replace(
                    'href="../README.md"',
                    f'href="{REPO}/blob/main/projects/waveshare-7/app-suite/README.md"',
                )
                whtml = whtml.replace('href="../../../LICENSE"', 'href="../LICENSE.txt"')
                write(Path('waveshare-7-suite') / rel_in_ws7, whtml)
            else:
                copy(p.relative_to(ROOT), Path('waveshare-7-suite') / rel_in_ws7)
    modmount_root = ROOT / 'projects/3d-printed-designs/modular-accessory-mounts'
    modmount_viewer = modmount_root / 'viewer'
    if (modmount_viewer / 'index.html').is_file():
        mm_exts = runtime_extensions | {'.md'}
        # Publish one immutable module/CSS bundle. A fresh HTML document must
        # not mix updated guide code with modules cached from a prior deploy.
        mm_runtime_files = sorted(p for p in modmount_viewer.rglob('*')
                                  if p.is_file() and p.suffix in {'.js', '.css'})
        mm_digest = hashlib.sha256()
        for p in mm_runtime_files:
            mm_digest.update(str(p.relative_to(modmount_viewer)).encode())
            mm_digest.update(p.read_bytes())
        mm_bundle = mm_digest.hexdigest()[:20]
        mm_runtime = Path('modmount/runtime') / mm_bundle
        for p in sorted(modmount_viewer.rglob('*')):
            if not p.is_file() or p.name.startswith('.') or p.suffix not in mm_exts:
                continue
            rel_in_mm = p.relative_to(modmount_viewer)
            if p.name == 'index.html':
                mhtml = p.read_text()
                mhtml = mhtml.replace('src="./app.js"', f'src="./runtime/{mm_bundle}/app.js"')
                mhtml = mhtml.replace('href="./styles.css"', f'href="./runtime/{mm_bundle}/styles.css"')
                mhtml = mhtml.replace('data-asset-base="../revisions/v0.2"', 'data-asset-base="revisions/v0.2"')
                mhtml = mhtml.replace(
                    'href="../revisions/v0.2/README.md"',
                    f'href="{REPO}/blob/main/projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/README.md"',
                )
                mhtml = re.sub(
                    r'href="\.\./((?:README|SPEC|ACCEPTANCE|COMPARISON)\.md)"',
                    lambda m: f'href="{REPO}/blob/main/projects/3d-printed-designs/modular-accessory-mounts/{m.group(1)}"',
                    mhtml,
                )
                mhtml = mhtml.replace('href="../revisions/v0.2/', 'href="revisions/v0.2/')
                write(Path('modmount') / rel_in_mm, mhtml)
            elif p.suffix in {'.js', '.css'}:
                copy(p.relative_to(ROOT), mm_runtime / rel_in_mm)
            else:
                copy(p.relative_to(ROOT), Path('modmount') / rel_in_mm)
        copy((modmount_viewer / 'vendor/THREE-LICENSE.txt').relative_to(ROOT), mm_runtime / 'vendor/THREE-LICENSE.txt')
        write('modmount/runtime-bundle.json', json.dumps({'bundle':mm_bundle,
              'module':'runtime/'+mm_bundle+'/app.js'},indent=2)+'\n')
        mm_rev = modmount_root / 'revisions/v0.2'
        if (mm_rev / 'part-ids.json').is_file():
            copy((mm_rev / 'part-ids.json').relative_to(ROOT), 'modmount/revisions/v0.2/part-ids.json')
        for p in sorted((mm_rev / 'print').glob('*')):
            if p.is_file() and p.suffix in {'.stl', '.3mf'}:
                copy(p.relative_to(ROOT), Path('modmount/revisions/v0.2/print') / p.name)
        for p in sorted((mm_rev / 'cad/sim').glob('*.stl')):
            if p.is_file():
                copy(p.relative_to(ROOT), Path('modmount/revisions/v0.2/cad/sim') / p.name)
    sg90_root = ROOT / 'projects/3d-printed-designs/sg90-neck-fit'
    sg90_viewer = sg90_root / 'viewer'
    if (sg90_viewer / 'index.html').is_file():
        sg_runtime_files = sorted(p for p in sg90_viewer.rglob('*')
                                  if p.is_file() and p.suffix in {'.js', '.css'})
        sg_digest = hashlib.sha256()
        for p in sg_runtime_files:
            sg_digest.update(str(p.relative_to(sg90_viewer)).encode())
            sg_digest.update(p.read_bytes())
        sg_bundle = sg_digest.hexdigest()[:20]
        sg_runtime = Path('sg90-neck-fit/runtime') / sg_bundle
        for p in sorted(sg90_viewer.rglob('*')):
            if not p.is_file() or p.name.startswith('.'):
                continue
            rel_in_sg = p.relative_to(sg90_viewer)
            if p.name == 'index.html':
                shtml = p.read_text()
                shtml = shtml.replace('src="./app.js"', f'src="./runtime/{sg_bundle}/app.js"')
                shtml = shtml.replace('href="./styles.css"', f'href="./runtime/{sg_bundle}/styles.css"')
                shtml = shtml.replace('data-asset-base=".."', 'data-asset-base="."')
                shtml = re.sub(
                    r'href="\.\./((?:README|PRINT-FIRST|RESULT)\.md)"',
                    lambda m: f'href="{REPO}/blob/main/projects/3d-printed-designs/sg90-neck-fit/{m.group(1)}"',
                    shtml,
                )
                shtml = shtml.replace('href="../print/', 'href="print/')
                write(Path('sg90-neck-fit') / rel_in_sg, shtml)
            elif p.suffix in {'.js', '.css'}:
                copy(p.relative_to(ROOT), sg_runtime / rel_in_sg)
            elif p.suffix in {'.stl', '.txt', '.md'}:
                copy(p.relative_to(ROOT), Path('sg90-neck-fit/viewer') / rel_in_sg)
        copy((sg90_viewer / 'vendor/THREE-LICENSE.txt').relative_to(ROOT), sg_runtime / 'vendor/THREE-LICENSE.txt')
        write('sg90-neck-fit/runtime-bundle.json', json.dumps({'bundle': sg_bundle,
              'module': 'runtime/' + sg_bundle + '/app.js'}, indent=2) + '\n')
        for p in sorted((sg90_root / 'print').rglob('*')):
            if p.is_file() and (p.suffix in {'.stl', '.3mf'} or p.name.endswith('.gcode.3mf')):
                copy(p.relative_to(ROOT), Path('sg90-neck-fit/print') / p.relative_to(sg90_root / 'print'))
    rcd_root = ROOT / 'projects/3d-printed-designs/retro-command-deck'
    rcd_viewer = rcd_root / 'viewer'
    if (rcd_viewer / 'index.html').is_file():
        rcd_runtime_files = sorted(p for p in rcd_viewer.rglob('*')
                                   if p.is_file() and p.suffix in {'.js', '.css'})
        rcd_digest = hashlib.sha256()
        for p in rcd_runtime_files:
            rcd_digest.update(str(p.relative_to(rcd_viewer)).encode())
            rcd_digest.update(p.read_bytes())
        rcd_bundle = rcd_digest.hexdigest()[:20]
        rcd_runtime = Path('retro-command-deck/runtime') / rcd_bundle
        for p in sorted(rcd_viewer.rglob('*')):
            if not p.is_file() or p.name.startswith('.'):
                continue
            rel_in_rcd = p.relative_to(rcd_viewer)
            if p.name == 'index.html':
                rhtml = p.read_text()
                rhtml = rhtml.replace('src="./app.js"', f'src="./runtime/{rcd_bundle}/app.js"')
                rhtml = rhtml.replace('href="./styles.css"', f'href="./runtime/{rcd_bundle}/styles.css"')
                rhtml = rhtml.replace('data-asset-base=".."', 'data-asset-base="."')
                rhtml = rhtml.replace(
                    'data-gamepad-stl="../../../hardware/qwiic-oled/source/5743-mini-gamepad-qt.stl"',
                    'data-gamepad-stl="cad/sim/ref_adafruit_5743.stl"',
                )
                rhtml = re.sub(
                    r'href="\.\./((?:README|PRINT-FIRST)\.md)"',
                    lambda m: f'href="{REPO}/blob/main/projects/3d-printed-designs/retro-command-deck/{m.group(1)}"',
                    rhtml,
                )
                rhtml = rhtml.replace('href="../print/', 'href="print/')
                write(Path('retro-command-deck') / rel_in_rcd, rhtml)
            elif p.suffix in {'.js', '.css'}:
                copy(p.relative_to(ROOT), rcd_runtime / rel_in_rcd)
            elif p.suffix in {'.stl', '.txt', '.md'}:
                copy(p.relative_to(ROOT), Path('retro-command-deck/viewer') / rel_in_rcd)
        copy((rcd_viewer / 'vendor/THREE-LICENSE.txt').relative_to(ROOT), rcd_runtime / 'vendor/THREE-LICENSE.txt')
        write('retro-command-deck/runtime-bundle.json', json.dumps({'bundle': rcd_bundle,
              'module': 'runtime/' + rcd_bundle + '/app.js'}, indent=2) + '\n')
        for p in sorted((rcd_root / 'print').rglob('*')):
            if p.is_file() and (p.suffix in {'.stl', '.3mf'} or p.name.endswith('.gcode.3mf')):
                copy(p.relative_to(ROOT), Path('retro-command-deck/print') / p.relative_to(rcd_root / 'print'))
        for p in sorted((rcd_root / 'cad/sim').glob('*.stl')):
            if p.is_file():
                copy(p.relative_to(ROOT), Path('retro-command-deck/cad/sim') / p.name)
        copy('hardware/qwiic-oled/source/5743-mini-gamepad-qt.stl', 'retro-command-deck/cad/sim/ref_adafruit_5743.stl')
        # R4 folding comparison uses R1's vendored Three.js and the approved eye.
        lab = rcd_root / 'hinge-lab'
        if lab.is_dir():
            dest = Path('hinge-lab')
            for rel in ('index.html', 'BRIEF.md', 'viewer/lab.css', 'ports.html', 'viewer/ports.css', 'codex/board.json'):
                copy((lab / rel).relative_to(ROOT), dest / rel)
            art = 'projects/waveshare-7/delsarte-loop/previews/frames/05-center.png'
            copy(art, dest / 'eye.png')
            copy('hardware/qwiic-oled/licenses/Adafruit-CAD-MIT.txt', dest / 'Adafruit-CAD-MIT.txt')
            js = (lab / 'viewer/lab.js').read_text().replace('../../viewer/', './')
            write(dest / 'viewer/lab.js', js.replace('../../../' + art.removeprefix('projects/'), 'eye.png'))
            for module in ('board.js', 'ports.js'):
                write(dest / 'viewer' / module, (lab / 'viewer' / module).read_text().replace('../../viewer/', './'))
            for rel in ('stl-loader.js', 'vendor/OrbitControls.js', 'vendor/three.module.min.js',
                        'vendor/three.core.min.js', 'vendor/THREE-LICENSE.txt', 'vendor/THIRD-PARTY.md'):
                copy((rcd_viewer / rel).relative_to(ROOT), dest / 'viewer' / rel)
            for entry in ('codex', 'hydrogen'):
                for pattern in ('scene/*.stl', 'print/*.3mf', 'print/hinge.stl', 'print/right.stl',
                                '*.png', 'scene.json',
                                'slices.json', 'checks.json', 'walls.json'):
                    for src in sorted((lab / entry).glob(pattern)):
                        copy(src.relative_to(ROOT), dest / src.relative_to(lab))
    write('index.html', '<!doctype html><html lang="en"><meta charset="utf-8"><meta http-equiv="refresh" content="0;url='+REPO+'#readme"><title>OpenToy</title><a href="'+REPO+'#readme">OpenToy on GitHub</a></html>')
    write('.nojekyll', '')
    revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()
    write('source.json',json.dumps({'repository':REPO,'revision':revision,'generator':'tools/build_interactive_viewers.py'},indent=2)+'\n')
    copy('LICENSE','LICENSE.txt')
    # All copied viewers are self-contained. Check local navigation after rewriting hosting links.
    errors=[]
    for p in out.rglob('*.html'):
        for link in re.findall(r'(?:src|href)=[\"\']([^\"\']+)',p.read_text()):
            if link.startswith(('http:', 'https:', '#', 'data:', 'blob:')) or '${' in link:
                continue
            path=unquote(link.split('?')[0].split('#')[0])
            if path and not (p.parent/path).exists():
                errors.append((str(p.relative_to(out)),link))
    if errors:
        raise SystemExit('Broken local viewer links: '+repr(errors))
    print(f'Exported {len(list(out.rglob("*.html")))-1} viewer pages; local links passed. Source {revision}')

if __name__ == '__main__':
    main()
