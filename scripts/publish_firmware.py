"""Publish verified firmware assets into the separate public distribution checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import uuid
import zipfile


def read_checksums(path: Path):
    checksums = {}
    for line in path.read_text(encoding='utf-8-sig').splitlines():
        digest, name = line.split(maxsplit=1)
        checksums[name.lstrip('*')] = digest.lower()
    return checksums


def publish(assets: Path, output: Path, metadata: dict, repository: str, *, append_profiles=False):
    version = metadata['tag_name']
    if not re.fullmatch(r'v\d+\.\d+\.\d+', version) or metadata.get('draft') or metadata.get('prerelease'):
        raise ValueError('Only published stable version tags can be distributed')
    manifest = json.loads((assets / 'manifest.json').read_text(encoding='utf-8-sig'))
    if manifest['version'] != version or not manifest['firmware']:
        raise ValueError('Manifest does not match release')
    expected = read_checksums(assets / 'SHA256SUMS')
    names = {'manifest.json', 'SHA256SUMS'}
    for profile in manifest['firmware']:
        if not re.fullmatch(r'c3_(?:transponder|decoder_(?:minimal|oled|w5500|lengkap))', profile['id']):
            raise ValueError('Unknown firmware profile')
        if profile['chipFamily'] != 'ESP32-C3' or {p['address'].lower() for p in profile['parts']} != {'0x0', '0x8000', '0xe000', '0x10000'}:
            raise ValueError('Incomplete ESP32-C3 firmware')
        for part in profile['parts']:
            name = part['asset']
            if not re.fullmatch(re.escape(profile['id']) + r'-(bootloader|partitions|boot_app0|firmware)\.bin', name):
                raise ValueError('Unexpected firmware filename')
            if hashlib.sha256((assets / name).read_bytes()).hexdigest() != expected.get(name):
                raise ValueError('Firmware checksum mismatch: ' + name)
            names.add(name)
    index_path = output / 'releases.json'
    index = json.loads(index_path.read_text()) if index_path.exists() else []
    destination = output / version
    existing = None
    previous = None
    previous_checksums = {}
    if destination.exists():
        existing = next((r for r in index if r['tag_name'] == version), None)
        previous_manifest = destination / 'manifest.json'
        if not existing or not previous_manifest.exists():
            raise ValueError('Published firmware versions are immutable')
        previous = json.loads(previous_manifest.read_text(encoding='utf-8-sig'))
        if not append_profiles:
            if previous != manifest:
                raise ValueError('Published firmware versions are immutable')
            for name in names - {'manifest.json', 'SHA256SUMS'}:
                if not (destination / name).exists() or (destination / name).read_bytes() != (assets / name).read_bytes():
                    raise ValueError('Published firmware versions are immutable')
            return existing
        if previous['version'] != version or previous['schemaVersion'] != manifest['schemaVersion']:
            raise ValueError('Existing release manifest does not match version')
        old_profiles = {profile['id']: profile for profile in previous['firmware']}
        incoming_ids = {profile['id'] for profile in manifest['firmware']}
        overlap = incoming_ids & old_profiles.keys()
        if overlap:
            # An identical retry is safe, but an existing profile cannot be replaced.
            if overlap != incoming_ids or any(old_profiles[profile['id']] != profile for profile in manifest['firmware']):
                raise ValueError('Published firmware profiles are immutable')
            for name in names - {'manifest.json', 'SHA256SUMS'}:
                if not (destination / name).exists() or (destination / name).read_bytes() != (assets / name).read_bytes():
                    raise ValueError('Published firmware profiles are immutable')
            return existing
        previous_checksums = read_checksums(destination / 'SHA256SUMS')
        for profile in previous['firmware']:
            for part in profile['parts']:
                name = part['asset']
                if hashlib.sha256((destination / name).read_bytes()).hexdigest() != previous_checksums.get(name):
                    raise ValueError('Existing firmware checksum mismatch: ' + name)
        if (names - {'manifest.json', 'SHA256SUMS'}) & previous_checksums.keys():
            raise ValueError('Published firmware profiles are immutable')
    output.mkdir(parents=True, exist_ok=True)
    # Stage and validate everything before replacing the version or public index.
    staged = output / ('.staging-' + uuid.uuid4().hex)
    staged.mkdir()
    try:
        for name in sorted(names):
            shutil.copyfile(assets / name, staged / name)
        for profile in manifest['firmware']:
            archive_name = profile['id'] + '.zip'
            with zipfile.ZipFile(staged / archive_name, 'w', zipfile.ZIP_DEFLATED) as archive:
                archive.writestr('manifest.json', json.dumps({**manifest, 'firmware': [profile]}, indent=2))
                profile_names = [p['asset'] for p in profile['parts']]
                archive.writestr('SHA256SUMS', '\n'.join(f'{expected[name]}  {name}' for name in profile_names) + '\n')
                for name in profile_names:
                    archive.write(staged / name, name)
            names.add(archive_name)
        base = f'https://raw.githubusercontent.com/{repository}/main/{version}'
        release = {
            'id': metadata['id'], 'tag_name': version, 'name': metadata.get('name') or version,
            'published_at': metadata.get('published_at'), 'body': metadata.get('body') or '',
            'html_url': f'https://github.com/{repository}/tree/main/{version}',
            'prerelease': False, 'draft': False,
            'assets': [{'name': name, 'browser_download_url': f'{base}/{name}', 'size': (staged / name).stat().st_size} for name in sorted(names)],
        }
        if previous is not None:
            # Extend the release index and manifest without recreating published ZIPs or binaries.
            combined = {**previous, 'firmware': previous['firmware'] + manifest['firmware']}
            (staged / 'manifest.json').write_text(json.dumps(combined, indent=2) + '\n', encoding='utf-8')
            combined_checksums = {**previous_checksums, **expected}
            (staged / 'SHA256SUMS').write_text('\n'.join(f'{digest}  {name}' for name, digest in sorted(combined_checksums.items())) + '\n')
            combined_assets = {asset['name']: asset for asset in existing['assets']}
            for name in names:
                old_file = destination / name
                if name not in {'manifest.json', 'SHA256SUMS'} and old_file.exists() and old_file.read_bytes() != (staged / name).read_bytes():
                    raise ValueError('Published firmware profiles are immutable')
                combined_assets[name] = {'name': name, 'browser_download_url': f'{base}/{name}', 'size': (staged / name).stat().st_size}
            release = {**existing, 'assets': [combined_assets[name] for name in sorted(combined_assets)]}
        index = [r for r in index if r['tag_name'] != version] + [release]
        index.sort(key=lambda r: tuple(map(int, r['tag_name'][1:].split('.'))), reverse=True)
        destination.mkdir(exist_ok=True)
        for name in sorted(names):
            shutil.copyfile(staged / name, destination / name)
        next_index = output / 'releases.json.tmp'
        next_index.write_text(json.dumps(index, indent=2) + '\n', encoding='utf-8')
        next_index.replace(index_path)
    finally:
        shutil.rmtree(staged)
    return release


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--metadata', type=Path, required=True)
    parser.add_argument('--repository', default='LuminixDevs/idlap-firmware')
    parser.add_argument('--append-profiles', action='store_true', help='Add new profiles to an existing version without replacing published binaries')
    args = parser.parse_args()
    release = publish(args.assets, args.output, json.loads(args.metadata.read_text(encoding='utf-8-sig')), args.repository, append_profiles=args.append_profiles)
    print('Published public firmware assets:', release['tag_name'])
