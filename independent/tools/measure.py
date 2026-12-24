"""Measure time to copy and load or calculate the complete 48-hour record.
Run inside a fresh build/test profile. The CLI tests include process creation.
"""
import json, shutil, subprocess, sys, statistics, tempfile, time
from pathlib import Path

tides, a32, a34, real = map(Path, sys.argv[1:])
guest = tides / 'zOfflineTides.ocpnmod'
def measure(fn, n=25):
    readings = []
    for _ in range(n):
        t = time.perf_counter()
        fn()
        readings.append((time.perf_counter() - t) * 1000)
    return {'n': n, 'median_ms': round(statistics.median(readings), 3),
            'p95_ms': round(sorted(readings)[int(.95*n)], 3)}
results = {}
with tempfile.TemporaryDirectory() as directory:
    def copy():
        file = Path(directory)/guest.name
        shutil.copy2(guest,file)
        if file.read_bytes() != guest.read_bytes():
            raise ValueError('Copy mismatch')
        file.unlink()
    results['copy_and_compare'] = measure(copy)
for key, data in [('synthetic',tides/'synthetic.xtdt'),('real',real)]:
    reference = subprocess.check_output([tides/'tide_reference',data])
    for name, cmd in [('direct',[tides/'tide_reference',data]),
                      ('wx32',[a32/'series_check',guest,data,'predict']),
                      ('wx34',[a34/'series_check',guest,data,'predict'])]:
        def run():
            if subprocess.check_output(cmd) != reference:
                raise ValueError('Prediction mismatch')
        results[key+'_'+name] = measure(run)
print(json.dumps(results,indent=2))
