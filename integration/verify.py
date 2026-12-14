"""Read-only check of a Carmelita Standard package or SafeHouse root."""
import argparse
import hashlib
import json
from pathlib import Path
import stat
import zipfile

RELEASE = json.loads(Path(__file__).with_name('release.json').read_text('utf-8'))


def fingerprint(stream):
    return hashlib.file_digest(stream, 'sha256').hexdigest()


def check_file(path, expected):
    if not path.is_file() or path.stat().st_size != expected['bytes']:
        raise ValueError(f'Missing file or wrong size: {path}')
    with path.open('rb') as stream:
        if fingerprint(stream) != expected['sha256']:
            raise ValueError(f'Unexpected SHA-256: {path}')


def check_archive(path):
    archive = RELEASE['archive']
    check_file(path, archive)
    with zipfile.ZipFile(path) as z:
        if sorted(z.namelist()) != sorted(archive['files']):
            raise ValueError('Unexpected ZIP contents')
        for name, expected in archive['files'].items():
            with z.open(name) as stream:
                if fingerprint(stream) != expected['sha256']:
                    raise ValueError(f'Unexpected ZIP member: {name}')


def check_install(root):
    for name in [RELEASE['stockMarker'], *RELEASE['required']]:
        path = root
        for part in [None, *Path(name).parts]:
            if part:
                path /= part
            info = path.lstat()
            if stat.S_ISLNK(info.st_mode) or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                raise ValueError(f'Unexpected link or reparse point: {path}')
        if not path.is_file():
            raise ValueError(f'Expected a file: {path}')
        if name != RELEASE['stockMarker']:
            check_file(path, RELEASE['archive']['files'][name])


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument('--zip', type=Path, help='Original 0.155.5 Standard player ZIP')
    mode.add_argument('--root', type=Path, help='SafeHouse folder containing bin')
    args = cli.parse_args()
    try:
        if args.zip:
            check_archive(args.zip)
        else:
            check_install(args.root)
    except (OSError, ValueError, zipfile.BadZipFile) as exc:
        cli.exit(1, f'Check failed: {exc}\n')
    print('Carmelita 0.155.5 Standard file check passed.')
