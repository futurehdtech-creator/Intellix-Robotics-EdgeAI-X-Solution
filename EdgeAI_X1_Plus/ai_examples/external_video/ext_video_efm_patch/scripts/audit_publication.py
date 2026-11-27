"""Verify sealed patch payloads and extracted launchers without target hardware."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import struct
import subprocess
import tarfile
import tempfile

R = Path(__file__).resolve().parents[1]
BASE_VALUE = os.environ.get('BASE_PACKAGE_ROOT')
if not BASE_VALUE:
    raise RuntimeError('Set BASE_PACKAGE_ROOT to the extracted base package directory')
BASE = Path(BASE_VALUE)


def sha(p):
    with p.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def run(args, **kwargs):
    p = subprocess.run(list(map(str, args)), capture_output=True, text=True, **kwargs)
    assert p.returncode == 0, (args, p.stdout, p.stderr)
    return p.stdout


def main():
    published = json.loads((R / 'archives/manifest.json').read_text())
    checked = []
    for row in published['archives']:
        path = R / 'archives' / row['file']
        assert sha(path) == row['sha256']
        with tempfile.TemporaryDirectory(prefix='ext17-extracted-') as temp:
            with tarfile.open(path) as archive:
                archive.extractall(temp, filter='data')
            package = Path(temp) / path.name.removesuffix('.tar.gz')
            for line in (package / 'SHA256SUMS.txt').read_text().splitlines():
                digest, name = line.split('  ', 1)
                assert sha(package / name) == digest, name
            manifest = json.loads((package / 'manifest.json').read_text())
            if 'target' not in manifest:
                continue
            chip = manifest['target']
            base = BASE / 'dist' / f'{chip}_ext_video_efm_20261118_v1'
            assert manifest['decoder_default'] == 'software'
            assert manifest['pipeline_default'] == 'parallel'
            assert manifest['decode_ahead_default'] == 0
            assert manifest['rtsp_latency_ms_default'] == 500 and manifest['rtsp_drop_on_latency'] is False
            assert manifest['rtsp_raw_queue_buffers'] == 2
            assert manifest['color_format_default'] == 'rgb'
            assert manifest['arch'] == {'cv72': 8, 'cv75': 9}[chip]
            assert manifest['models_included'] is False and manifest['runtime_included'] is False
            assert manifest['base_manifest_sha256'] == sha(base / 'manifest.json')
            assert sha(package / 'run.sh') == sha(R / 'templates/run_patch.sh')
            for folder in ['source', 'templates', 'tests', 'scripts', 'docs', 'tools']:
                for p in (R / folder).rglob('*'):
                    if p.is_file() and '__pycache__' not in p.parts:
                        assert sha(p) == sha(package / p.relative_to(R)), p
            for elf in manifest['elf_files']:
                assert sha(package / elf['file']) == elf['sha256']
                assert 'AArch64' in run(['readelf', '-h', package / elf['file']])
            models = []
            catalog = json.loads((base / 'config/catalog.json').read_text())
            assert len(catalog['profiles']) == 8
            for profile in catalog['profiles']:
                model = base / profile['model_file']
                assert sha(model) == profile['model_sha256']
                assert struct.unpack_from('<II', model.read_bytes(), 8) == (0xfeedbeef, manifest['arch'])
                models.append(profile['id'])
            # Launch the real extracted shell with argv-only stubs, never a target executable.
            for name in ['ext_video_efm', 'probe_efm']:
                exe = package / 'bin' / name
                exe.write_text('#!/usr/bin/python3\nimport json,sys\nprint(json.dumps(sys.argv[1:]))\n')
                exe.chmod(0o755)
            for model in models:
                output = json.loads(run([package / 'run.sh', '--base-package', base, 'run',
                    '--model', model, '--mode', 'infer', '--source', 'rtsp://example.invalid/input',
                    '--out-dir', Path(temp) / model]).splitlines()[-1])
                for name, value in [('--efm-verify-copy', '0'), ('--rtsp-latency-ms', '500'), ('--pipeline', 'parallel'), ('--decode-ahead', '0'),
                                    ('--color-format', 'rgb'), ('--copy-mode', 'row'), ('--efm-me', 'mapped')]:
                    assert output[output.index(name) + 1] == value, output
                assert '--decoded-output' not in output and '--raw-output' not in output
                assert output[output.index('--model') + 1] == str(base / 'models' / (model + '.bin'))
            rejected = subprocess.run([str(package / 'run.sh'), '--base-package', str(base), 'run',
                '--decoder', 'amba'], capture_output=True, text=True)
            assert rejected.returncode != 0 and 'Only software decoding' in rejected.stderr
            other = 'cv72' if chip == 'cv75' else 'cv75'
            rejected = subprocess.run([str(package / 'run.sh'), '--base-package',
                str(BASE / 'dist' / f'{other}_ext_video_efm_20261118_v1'), 'list'], capture_output=True, text=True)
            assert rejected.returncode != 0 and 'target or version mismatch' in rejected.stderr
            checked.append({'target': chip, 'models': models, 'extracted_launcher_profiles': len(models),
                            'defaults_checked': True, 'hardware_and_wrong_chip_rejected': True})
    original = json.loads((R / 'build/validation/previous_release_hashes.json').read_text())
    assert all(sha(R.parents[2] / name) == digest for name, digest in original.items()), 'Previous release changed'
    result = {'passed': True, 'date': '2026-11-25', 'previous_release_files_unchanged': len(original),
              'checks': checked, 'archives': published['archives'], 'new_board_test': False,
              'scope': 'sealed payload/hash/ISA/profile/ARCH and extracted shell argv guards, no NN or IAV access'}
    (R / 'build/validation/final_publication_audit.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
