"""Build the public-C-ABI plugin with an existing MinGW toolchain; no game process access."""
from __future__ import annotations
import argparse
import base64
import hashlib
import json
import shutil
import shlex
import subprocess
import sys
from pathlib import Path
from verify_package import verify

ROOT = Path(__file__).resolve().parent

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument('--sdk', type=Path, default=ROOT.parent / 'Cabbird-1.2.0' / 'include')
    parser.add_argument('--deploy', type=Path, help='Copy the verified package to this new plugin directory')
    args = parser.parse_args()
    compiler = shutil.which('gcc')
    if not compiler:
        raise SystemExit('gcc is required; use the installed MinGW toolchain')
    if not (args.sdk / 'cabbird/sdk/cabbird_sdk.h').is_file():
        raise SystemExit('Pass --sdk with the Cabbird 1.2.0 public include directory')
    targets = json.loads((ROOT / 'targets.json').read_text(encoding='utf-8'))['availableTargets']
    if len(targets) > 256 or len({t['configId'] for t in targets}) != len(targets):
        raise SystemExit('Target catalog exceeds capacity or contains duplicate IDs')
    lines = ['/* Generated game data from targets.json; names are not UI messages. */',
             'static const SweepTarget sweep_available_targets[] = {']
    for target in targets:
        name = ''.join('\\x%02x' % byte for byte in target['name'].encode('utf-8'))
        lines.append('    {%d, %d, %du, "%s"},' % (target['configId'], target['petId'], target['family'], name))
    lines.extend(['};', '#define SWEEP_AVAILABLE_COUNT (sizeof(sweep_available_targets)/sizeof(sweep_available_targets[0]))', ''])
    (ROOT / 'target_catalog.h').write_text('\n'.join(lines), encoding='utf-8', newline='\n')
    mail_script = (ROOT / 'mail_sender.ps1').read_text(encoding='utf-8')
    encoded = base64.b64encode(mail_script.encode('utf-16-le')).decode('ascii')
    if len(encoded) > 15000:
        raise SystemExit('Embedded mail script exceeds the process command limit')
    (ROOT / 'mail_script.h').write_text('/* Generated from mail_sender.ps1 by build.py. */\nstatic const wchar_t butterfly_mail_script[] = L\"' + encoded + '\";\n', encoding='utf-8', newline='\n')
    script = (ROOT / 'damage.lua').read_text(encoding='utf-8')
    (ROOT / 'damage_script.h').write_text('/* Generated from damage.lua by build.py. */\nstatic const char butterfly_damage_script[] =\n' +
        '\n'.join(json.dumps(line, ensure_ascii=True) for line in script.splitlines(keepends=True)) + ';\n', encoding='utf-8', newline='\n')
    sources = [ROOT / name for name in ('plugin.c', 'tests/test_policy.c', 'tests/test_plugin.c',
               '.temp/test_roundtrip.c', '.temp/test_hotkeys.c', '.temp/test_roundtrip_stop.c',
               '.temp/test_tracking_settings_queue.c', '.temp/test_route_arrival_clock.c', '.temp/test_route_player_wait.c',
               '.temp/test_route_motion.c', '.temp/test_route_scan_wait.c', '.temp/test_route_export.c', 'tests/test_route_target_wait.c',
               '.temp/test_daily_stats.c', '.temp/test_daily_clock.c', 'tests/test_start_command_gap.c',
                '.temp/test_ui_repair.c', 'tests/test_damage_bridge.c', 'tests/test_route_recovery.c', 'tests/test_continuous_recovery.c', 'tests/test_stop_lifecycle.c', 'tests/test_pause_mail.c', 'tests/test_report_mail.c', 'tests/test_report_state.c', 'tests/test_mail.c', 'tests/test_mail_plugin.c', 'tests/test_route_library.c', '.temp/test_target_selection.c')]
    subprocess.run([sys.executable, str(ROOT / 'tests/test_numeric_guard.py')], check=True)
    inputs = {ROOT / name for name in ('build.py', 'verify_package.py', 'manifest.json', 'targets.json', 'README.md', 'damage.lua', 'mail_sender.ps1', 'tests/test_mail_sender.ps1', 'tests/test_numeric_guard.py', '.temp/test_damage_lua.py', '.temp/verify_route_export.py')}
    inputs.update((ROOT / 'locales').glob('*.json'))
    for source in sources:
        dependencies = subprocess.run([compiler, '-std=c11', '-M', '-MT', 'input', '-I', args.sdk.as_posix(),
                                       source.as_posix()], check=True, capture_output=True, text=True).stdout
        inputs.update(Path(name).resolve() for name in shlex.split(dependencies.partition(':')[2].replace('\\\n', ' ')))
    before = {str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in sorted(inputs)}
    out = ROOT / 'out' / 'ButterflySweep'
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-Werror=implicit-function-declaration', '-I', str(args.sdk),
                    '-shared', '-nostartfiles', '-Wl,--entry,0,--no-insert-timestamp,--image-base,0x180000000',
                    '-static-libgcc', str(ROOT / 'plugin.c'), '-o', str(out / 'plugin.dll'),
                    '-lkernel32', '-lmsvcrt', '-luser32'], check=True)
    compiled_sha = hashlib.sha256((out / 'plugin.dll').read_bytes()).hexdigest()
    test = ROOT / 'out' / 'test_policy.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    str(ROOT / 'tests/test_policy.c'), '-o', str(test)], check=True)
    subprocess.run([str(test)], check=True)
    roundtrip_test = ROOT / '.temp' / 'test_roundtrip.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    str(ROOT / '.temp/test_roundtrip.c'), '-o', str(roundtrip_test)], check=True)
    subprocess.run([str(roundtrip_test)], check=True)
    library_test = ROOT / 'out' / 'test_route_library.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_route_library.c'),
                    '-o', str(library_test), '-lkernel32'], check=True)
    subprocess.run([str(library_test), str(out / 'plugin.dll'), str(ROOT / '.temp')], check=True)
    subprocess.run([str(library_test), str(out / 'plugin.dll'), str(ROOT / '.temp'), 'reload'], check=True)
    integration = ROOT / 'out' / 'test_plugin.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_plugin.c'),
                    '-o', str(integration), '-lkernel32'], check=True)
    subprocess.run([str(integration), str(out / 'plugin.dll')], check=True)
    hotkey_test = ROOT / '.temp' / 'test_hotkeys.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_hotkeys.c'),
                    '-o', str(hotkey_test), '-lkernel32'], check=True)
    subprocess.run([str(hotkey_test), str(out / 'plugin.dll')], check=True)
    stop_test = ROOT / '.temp/test_roundtrip_stop.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_roundtrip_stop.c'),
                    '-o', str(stop_test), '-lkernel32'], check=True)
    subprocess.run([str(stop_test), str(out / 'plugin.dll')], check=True)
    arrival_test = ROOT / '.temp/test_route_arrival_clock.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_route_arrival_clock.c'),
                    '-o', str(arrival_test), '-lkernel32'], check=True)
    subprocess.run([str(arrival_test), str(out / 'plugin.dll')], check=True)
    player_wait_test = ROOT / '.temp/test_route_player_wait.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_route_player_wait.c'),
                    '-o', str(player_wait_test), '-lkernel32'], check=True)
    subprocess.run([str(player_wait_test), str(out / 'plugin.dll')], check=True)
    motion_test = ROOT / '.temp/test_route_motion.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_route_motion.c'),
                    '-o', str(motion_test), '-lkernel32'], check=True)
    subprocess.run([str(motion_test), str(out / 'plugin.dll')], check=True)
    scan_wait_test = ROOT / '.temp/test_route_scan_wait.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_route_scan_wait.c'),
                    '-o', str(scan_wait_test), '-lkernel32'], check=True)
    subprocess.run([str(scan_wait_test), str(out / 'plugin.dll')], check=True)
    queue_test = ROOT / '.temp/test_tracking_settings_queue.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_tracking_settings_queue.c'),
                    '-o', str(queue_test), '-lkernel32', '-luser32'], check=True)
    subprocess.run([str(queue_test)], check=True)
    target_wait_test = ROOT / 'out/test_route_target_wait.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_route_target_wait.c'),
                    '-o', str(target_wait_test), '-lkernel32'], check=True)
    subprocess.run([str(target_wait_test), str(out / 'plugin.dll')], check=True)
    export_test = ROOT / '.temp/test_route_export.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_route_export.c'),
                    '-o', str(export_test), '-lkernel32'], check=True)
    subprocess.run([str(export_test), str(out / 'plugin.dll'), str(ROOT / '.temp')], check=True)
    subprocess.run([sys.executable, str(ROOT / '.temp/verify_route_export.py'), str(ROOT / '.temp')], check=True)
    daily_test = ROOT / '.temp/test_daily_stats.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_daily_stats.c'),
                    '-o', str(daily_test), '-lkernel32'], check=True)
    subprocess.run([str(daily_test), str(out / 'plugin.dll')], check=True)
    daily_clock_test = ROOT / '.temp/test_daily_clock.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_daily_clock.c'),
                    '-o', str(daily_clock_test), '-lkernel32', '-lmsvcrt', '-luser32'], check=True)
    subprocess.run([str(daily_clock_test)], check=True)
    ui_repair_test = ROOT / '.temp/test_ui_repair.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_ui_repair.c'),
                    '-o', str(ui_repair_test), '-lkernel32'], check=True)
    subprocess.run([str(ui_repair_test), str(out / 'plugin.dll')], check=True)
    start_gap_test = ROOT / 'out/test_start_command_gap.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_start_command_gap.c'),
                    '-o', str(start_gap_test), '-lkernel32'], check=True)
    subprocess.run([str(start_gap_test), str(out / 'plugin.dll')], check=True)
    bridge_test = ROOT / 'out/test_damage_bridge.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_damage_bridge.c'),
                    '-o', str(bridge_test), '-lkernel32'], check=True)
    subprocess.run([str(bridge_test), str(out / 'plugin.dll')], check=True)
    recovery_test = ROOT / 'out/test_route_recovery.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_route_recovery.c'),
                    '-o', str(recovery_test), '-lkernel32'], check=True)
    subprocess.run([str(recovery_test), str(out / 'plugin.dll')], check=True)
    for name in ('test_continuous_recovery', 'test_stop_lifecycle', 'test_pause_mail', 'test_report_mail'):
        test = ROOT / 'out' / (name + '.exe')
        subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                        '-I', str(args.sdk), str(ROOT / 'tests' / (name + '.c')),
                        '-o', str(test), '-lkernel32'], check=True)
        subprocess.run([str(test), str(out / 'plugin.dll')], check=True)
    report_state_test = ROOT / 'out/test_report_state.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_report_state.c'),
                    '-o', str(report_state_test), '-lkernel32', '-lmsvcrt', '-luser32'], check=True)
    subprocess.run([str(report_state_test)], check=True)
    selection_test = ROOT / 'out/test_target_selection.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / '.temp/test_target_selection.c'),
                    '-o', str(selection_test), '-lkernel32'], check=True)
    subprocess.run([str(selection_test), str(out / 'plugin.dll')], check=True)
    mail_test = ROOT / 'out/test_mail.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    str(ROOT / 'tests/test_mail.c'), '-o', str(mail_test), '-lkernel32', '-lmsvcrt'], check=True)
    subprocess.run([str(mail_test)], check=True)
    mail_plugin_test = ROOT / 'out/test_mail_plugin.exe'
    subprocess.run([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-municode',
                    '-I', str(args.sdk), str(ROOT / 'tests/test_mail_plugin.c'),
                    '-o', str(mail_plugin_test), '-lkernel32'], check=True)
    subprocess.run([str(mail_plugin_test), str(out / 'plugin.dll')], check=True)
    subprocess.run(['powershell.exe', '-NoProfile', '-NonInteractive', '-File', str(ROOT / 'tests/test_mail_sender.ps1')], check=True)
    shutil.copy2(ROOT / 'manifest.json', out / 'manifest.json')
    shutil.copytree(ROOT / 'locales', out / 'locales', dirs_exist_ok=True)
    binary = out / 'plugin.dll'
    checks = verify(out, ROOT)
    after = {name: hashlib.sha256(Path(name).read_bytes()).hexdigest() for name in before}
    changed = [name for name in before if before[name] != after[name]]
    if changed:
        raise SystemExit('Build inputs changed during verification; rebuild required: ' + ', '.join(changed))
    if hashlib.sha256(binary.read_bytes()).hexdigest() != compiled_sha:
        raise SystemExit('DLL changed during verification; rebuild required')
    print(json.dumps({'package': str(out), 'dll_sha256': compiled_sha,
                      'dll_bytes': binary.stat().st_size, 'policy_tests': 'passed', 'route_state_tests': 'passed',
                      'public_abi_scenarios': 'passed', 'hotkey_abi_scenarios': 'passed',
                      'stop_interleaving': 'passed', 'settings_contention': 'passed', 'arrival_clock': 'passed', 'transient_player_wait': 'passed', 'route_motion_hold': 'passed', 'transient_scan_wait': 'passed', 'route_export': 'passed', 'route_library_and_import_abi': 'passed', 'route_library_new_process_reload': 'passed', 'two_round_target_wait': 'passed', 'daily_stats': 'passed', 'daily_clock': 'passed', 'start_command_player_gap': 'passed', 'ui_repair': 'passed', 'lua_damage_scenarios': 'passed', 'lua_damage_bridge': 'passed', 'route_teleport_recovery': 'passed', 'continuous_recovery': 'passed', 'stop_lifecycle': 'passed', 'target_selection_abi': 'passed', 'mail_transport_and_dpapi': 'passed', 'mail_public_abi': 'passed', 'mail_message_validation': 'passed', 'abnormal_pause_mail_abi': 'passed', 'scheduled_report_mail_abi': 'passed', 'report_state_and_timer': 'passed', 'nonfinite_lua_values': 'passed',
                      'build_input_count': len(before), 'build_inputs_unchanged': True,
                      'source_sha256': {Path(name).relative_to(ROOT).as_posix(): digest for name, digest in before.items()
                                        if Path(name).is_relative_to(ROOT)}, 'package_checks': checks}, indent=2))
    if args.deploy:
        if args.deploy.name != 'ButterflySweep' or args.deploy.resolve() in (ROOT.resolve(), ROOT.parent.resolve()):
            raise SystemExit('Deployment must name the ButterflySweep plugin package directory')
        existing = args.deploy / 'manifest.json'
        if existing.exists() and json.loads(existing.read_text(encoding='utf-8'))['id'] != 'local.butterfly-sweep':
            raise SystemExit('The deployment destination belongs to another plugin')
        if args.deploy.exists() and any(args.deploy.iterdir()) and not existing.exists():
            raise SystemExit('The deployment destination is not an existing ButterflySweep package')
        shutil.copytree(out, args.deploy, dirs_exist_ok=True)
        verify(args.deploy, ROOT)
        print('Installed package:', args.deploy)

if __name__ == '__main__':
    main()
