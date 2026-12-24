"""Verify a completed Linux demo and its evidence without executing plugins."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tarfile


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


root = Path(sys.argv[1]).resolve()
evidence = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else root/'evidence'
subprocess.run(['sha256sum', '--check', '--quiet', 'SHA256SUMS'], cwd=root, check=True)
packages = root/'packages'
catalog = json.loads((packages/'independent-catalog.json').read_text())
expected = {}
for item in catalog['modules']:
    name = item['file']
    expected[name] = item['sha256']
    for prefix in (packages, root/'modules'):
        require(sha(prefix/name) == expected[name], f'Package mismatch for {name}')
require(set(expected) == {'zOfflineTides.ocpnmod', 'zPosition.ocpnmod'}, 'Missing guests')
for version in ('32', '34'):
    top = 'independent_host_pi-wx' + version
    with tarfile.open(packages/(top+'.tar.gz')) as archive:
        archive.getmember(top+'/metadata.xml')
        path = top+'/usr/local/lib/opencpn/libindependent_host_pi.so'
        require(archive.extractfile(path).read() == (root/'bin'/f'adapter{version}.so').read_bytes(),
                f'Wrong adapter version {version}')
modes = 'adapter core adapter34 core34 both coexist legacy off safe release empty pending recovery preferences'.split()
if (evidence/'real.json').exists():
    modes.append('real')
for mode in modes:
    data = json.loads((evidence/f'{mode}.json').read_text())
    log = (evidence/f'{mode}.log').read_text()
    version = '3.4.0' if mode.endswith('34') else '3.2.12'
    host = '5.15.0' if mode.endswith('34') else '5.14.2'
    require('OpenCPN version '+host in log and 'wxWidgets version: wxWidgets '+version in log, mode)
    require('Config_File: /tmp/IndependentDemo.' in log and 'MyApp exiting cleanly' in log, mode)
    if mode in ('both', 'coexist', 'legacy', 'off'):
        require('initialization complete; package_loaded=1' in log, mode)
    if mode in ('release', 'legacy', 'off', 'safe'):
        require('Independent Host: activated' not in log, mode)
    elif mode == 'empty':
        require(log.count('Independent Host: activated') == 2 and 'replace_ms' in data, mode)
    elif mode == 'pending':
        require(data['worker_drained'], mode)
    else:
        for name, digest in expected.items():
            require(data[name] == digest and f'/{name} with wxWidgets {version}' in log, mode)
        require('289 samples, 8 events' in log, mode)
        if mode == 'preferences':
            require(data['position_reactivated'], mode)
        if mode == 'recovery':
            require(data['failed_modules_disabled'], mode)
    print(mode, 'OK')
for original, copies in [('direct-real.txt', ['adapter32.real', 'adapter34.real']),
                         ('direct-synthetic.txt', ['wx32-synthetic.txt', 'wx34-synthetic.txt'])]:
    if (evidence/original).is_file():
        reference = (evidence/original).read_bytes()
        require(len(reference.splitlines()) == 300, original)
        for copy in copies:
            require((evidence/copy).read_bytes() == reference, copy)
        print(original, 'exact match on both toolkits')
