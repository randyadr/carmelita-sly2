"""Restore only omitted build inputs from a local, digest-matched developer ZIP."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

root = Path(__file__).resolve().parents[1]
spec = json.loads((root / 'local-inputs.json').read_text('utf-8'))
cli = argparse.ArgumentParser(description=__doc__)
cli.add_argument('archive', type=Path, help=spec['archive'])
args = cli.parse_args()
with args.archive.open('rb') as src:
    if hashlib.file_digest(src, 'sha256').hexdigest() != spec['sha256']:
        cli.error('Expected the unmodified ' + spec['archive'])
    with zipfile.ZipFile(src) as z:
        pending = []
        for name, digest in spec['files'].items():
            dest = root / name
            if not dest.resolve().is_relative_to(root) or dest.is_symlink():
                cli.error(f'Unsafe destination {dest}')
            content = z.read(name)
            if hashlib.sha256(content).hexdigest() != digest:
                cli.error(f'Unexpected input {name}')
            if dest.exists():
                if dest.read_bytes() != content:
                    cli.error(f'Preserving existing file {name}')
            else:
                pending.append((dest, content))
        for dest, content in pending:
            dest.parent.mkdir(parents=True, exist_ok=True)
            with dest.open('xb') as output:
                output.write(content)
print(f'Restored {len(pending)} local inputs.')
