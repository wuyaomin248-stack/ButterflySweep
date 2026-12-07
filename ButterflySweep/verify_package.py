"""Check the installed PE against the Cabbird mapper contract and validate package metadata."""
from __future__ import annotations
import ctypes
import json
import re
from pathlib import Path
import pefile  # Already installed in the workspace Python environment.


def verify(package: Path, source: Path) -> dict:
    dll = package / 'plugin.dll'
    with pefile.PE(str(dll)) as pe:
        if pe.FILE_HEADER.Machine != 0x8664 or not pe.FILE_HEADER.Characteristics & 0x2000:
            raise ValueError('Expected an x64 DLL')
        if pe.OPTIONAL_HEADER.AddressOfEntryPoint:
            raise ValueError('The C plugin must not require a CRT startup entry point')
        tls = getattr(pe, 'DIRECTORY_ENTRY_TLS', None)
        if tls and (tls.struct.StartAddressOfRawData != tls.struct.EndAddressOfRawData or tls.struct.SizeOfZeroFill):
            raise ValueError('Loader-managed static TLS is incompatible with the host mapper')
        exports = [s.name.decode() for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name]
        if exports != ['CabbirdPluginEntryV1']:
            raise ValueError(f'Unexpected public exports: {exports}')
        imports = []
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            name = entry.dll.decode()
            # Cabbird's native_dependency.cpp explicitly admits api-ms-win/ext-ms-win sets.
            if name.lower() not in ('kernel32.dll', 'msvcrt.dll', 'ucrtbase.dll', 'user32.dll') and not name.lower().startswith(('api-ms-win-crt-', 'ext-ms-win-crt-')):
                raise ValueError(f'Unexpected non-system dependency: {name}')
            module = ctypes.WinDLL(name, winmode=0x800)  # LOAD_LIBRARY_SEARCH_SYSTEM32
            for function in entry.imports:
                if function.name:
                    getattr(module, function.name.decode())
                else:
                    raise ValueError('Unexpected ordinal-only dependency')
            imports.append(name)
    targets = json.loads((source / 'targets.json').read_text(encoding='utf-8'))['targets']
    if {x['configId'] for x in targets} != {310014, 310015, 310016, 310857, 310858, 310859} or len(targets) != 6:
        raise ValueError('The fixed six-creature whitelist changed')
    if len(re.findall(r'^\s*\{\d+,', (source / 'targets.h').read_text(encoding='utf-8'), re.M)) != 6:
        raise ValueError('The default six targets must remain unchanged')
    available = json.loads((source / 'targets.json').read_text(encoding='utf-8'))['availableTargets']
    compiled = re.findall(r'^\s*\{(\d+), (\d+), (\d+)u, "([^"]+)"\},', (source / 'target_catalog.h').read_text(encoding='utf-8'), re.M)
    if len(available) != 189 or len({t['petId'] for t in available}) != 185 or len(compiled) != len(available):
        raise ValueError('The verified selection catalog is incomplete')
    for row, (config, pet, family, name) in zip(available, compiled):
        encoded = ''.join('\\x%02x' % b for b in row['name'].encode('utf-8'))
        if (int(config), int(pet), int(family), name) != (row['configId'], row['petId'], row['family'], encoded):
            raise ValueError('Compiled target catalog differs from its source')
        if not 310000 <= row['configId'] < 320000:
            raise ValueError('Non-regular table range in the selection catalog')
    manifest = json.loads((package / 'manifest.json').read_text(encoding='utf-8'))
    if manifest['id'] != 'local.butterfly-sweep' or manifest['entry'] != 'plugin.dll' or manifest['version'] != '0.7.2+local.pause-mail.1':
        raise ValueError('Wrong plugin identity or entry')
    expected = {
        'cabbird.core': 'memory-read', 'cabbird.ui': 'ui', 'cabbird.window': 'ui-window',
        'cabbird.input': 'input', 'cabbird.localization': 'ui', 'cabbird.unity.player': 'unity-player-snapshot',
        'cabbird.unity.entities': 'unity-entities', 'cabbird.unity.il2cpp': 'unity-il2cpp',
        'cabbird.unity.overlay': 'unity-overlay',
        'cabbird.unity.player-teleport': 'unity-player-teleport',
        'cabbird.unity.player-motion': 'unity-player-motion',
        'cabbird.config': 'configuration', 'cabbird.json': 'json', 'cabbird.scheduler': 'scheduler',
        'cabbird.storage': 'storage', 'cabbird.plugin-state': 'configuration',
    }
    services = {s['id'] for s in manifest['services']}
    if services != set(expected) or not set(expected.values()).issubset(manifest['capabilities']):
        raise ValueError('Service/capability contract mismatch')
    doc = json.loads((package / 'locales/zh-CN.json').read_text(encoding='utf-8'))
    messages = doc['messages']
    code = (source / 'plugin.c').read_text(encoding='utf-8')
    used = set(re.findall(r'"((?:window|plugin|settings|action|state|stats|table|special|scan|target|activity|tracking|roundtrip|route|hotkey|mail)\.[a-z_.-]+)"', code))
    used.discard("roundtrip.h")
    if not used.issubset(messages):
        raise ValueError(f'Missing locale keys: {sorted(used - set(messages))}')

    def slots(value: str) -> set[str]:
        # Literal braces must be escaped; the host rejects the entire catalog otherwise.
        tokens = re.findall(r'\{\{|\}\}|\{[0-7]\}|[^{}]+', value)
        if ''.join(tokens) != value:
            raise ValueError(f'Invalid locale placeholders: {value}')
        return {token for token in tokens if re.fullmatch(r'\{[0-7]\}', token)}

    for key, value in messages.items():
        if not value or '。' in value or not re.fullmatch(r'[a-z0-9_.-]+', key):
            raise ValueError(f'Invalid locale entry: {key}')
        slots(value)
    for key in used:
        fallback = re.search(r'"' + re.escape(key) + r'"\s*,\s*"([^"\n]+)"', code)
        if fallback and slots(fallback[1]) != slots(messages[key]):
            raise ValueError(f'Locale placeholder mismatch: {key}')
        if not fallback and slots(messages[key]):
            raise ValueError(f'Missing formatted fallback: {key}')
    for filename in ('plugin.c', 'roundtrip.h', 'daily_stats.h'):
        if re.search(r'[\u4e00-\u9fff]', (source / filename).read_text(encoding='utf-8')):
            raise ValueError(f'Unexpected hard-coded Chinese in {filename}')
    if re.search(r'[\u4e00-\u9fff]', code):
        raise ValueError('Unexpected hard-coded Chinese in plugin source')
    return {'machine': 'x64', 'crt_entrypoint': 0, 'loader_static_tls': False,
            'imports': imports, 'exports': exports, 'locale_keys': len(messages),
            'service_contract': 'passed'}
