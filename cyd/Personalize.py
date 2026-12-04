"""Populate the reserved CYD image slot locally and repair the ESP32 image checksum/digest."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

MARKER = b'PLEXMONITOR_CYD_CONFIG_V1'.ljust(32, b'\0')
FIELDS = [('ssid',33), ('password',65), ('host',81), ('key',65)]

def inspect_image(raw):
    assert raw[0] == 0xe9, 'Invalid ESP32 application header'
    end = 24
    checksum = 0xef
    ranges = []
    for _ in range(raw[1]):
        _, length = struct.unpack_from('<II', raw, end)
        start = end + 8
        end = start + length
        assert end <= len(raw), 'Truncated application'
        ranges.append((start,end))
        for byte in raw[start:end]:
            checksum ^= byte
    check_at = (end // 16 + 1) * 16 - 1
    assert raw[check_at] == checksum, 'Application checksum mismatch'
    if raw[23]:
        assert raw[check_at+1:check_at+33] == hashlib.sha256(raw[:check_at+1]).digest(), 'Application digest mismatch'
    return ranges, check_at

def personalize(app, settings):
    ranges, check_at = inspect_image(app)
    assert app.count(MARKER) == 1, 'Expected exactly one embedded settings slot'
    slot = app.index(MARKER)
    size = 32 + sum(size for _,size in FIELDS)
    assert any(start <= slot and slot+size <= end for start,end in ranges), 'Settings slot outside image segments'
    fields = bytearray()
    for name, length in FIELDS:
        value = settings[name].encode('utf-8')
        assert value and len(value)<length and b'\0' not in value, f'Invalid {name} length'
        fields.extend(value.ljust(length,b'\0'))
    assert len(settings['password'].encode('utf-8')) >= 8, 'Wi-Fi password too short'
    assert 24 <= len(settings['key']) <= 64 and settings['key'].isascii() and settings['key'].isalnum(), 'Invalid pairing key'
    assert settings['host'].endswith(':8787'), 'Expected bridge port 8787'
    result = bytearray(app)
    result[slot+32:slot+size] = fields
    checksum = 0xef
    for start,end in ranges:
        for byte in result[start:end]:
            checksum ^= byte
    result[check_at] = checksum
    if result[23]:
        result[check_at+1:check_at+33] = hashlib.sha256(result[:check_at+1]).digest()
    inspect_image(result)
    assert result[slot+32:slot+size] == fields
    return result

if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--template-dir',type=Path,required=True)
    p.add_argument('--settings',type=Path,required=True)
    p.add_argument('--output-dir',type=Path,required=True)
    p.add_argument('--version',default='1.0.1')
    args=p.parse_args()
    base=f'PlexMonitor-CYD-{args.version}'
    app=(args.template_dir/f'{base}-app.bin').read_bytes()
    full=bytearray((args.template_dir/f'{base}-full.bin').read_bytes())
    assert full[0x10000:]==app, 'Template merge mismatch'
    patched=personalize(app,json.loads(args.settings.read_text(encoding='utf-8-sig')))
    full[0x10000:]=patched
    args.output_dir.mkdir(parents=True,exist_ok=True)
    for suffix,data in [('app',patched),('full',full)]:
        (args.output_dir/f'{base}-{suffix}.bin').write_bytes(data)
    print('PASS: embedded settings inserted locally; ESP32 checksum, SHA-256 digest, and merged image verified.')
