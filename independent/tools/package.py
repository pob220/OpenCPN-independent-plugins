"""Create local Arch x64 preview packages from a verified test bundle."""
import hashlib
import io
import json
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tarfile
from xml.etree import ElementTree as ET

bundle = Path(sys.argv[1]).resolve()
kit = Path(sys.argv[2]).resolve()
packages = bundle / 'packages'
packages.mkdir(exist_ok=True)
if platform.system() != 'Linux' or platform.machine() != 'x86_64':
    raise SystemExit('This packaging example targets Linux x86-64 only')
subprocess.run(['sha256sum','--check','--quiet','SHA256SUMS'],check=True,cwd=bundle)
catalog = {'schema': 'independent-preview-1', 'modules': []}
for name, service in [('zOfflineTides','series-v1'),('zPosition','position-v1')]:
    path = bundle/'modules'/(name+'.ocpnmod')
    needed = re.findall(r'NEEDED.*?\[(.*?)\]', subprocess.check_output(
        ['readelf','-d',path],text=True))
    if any(re.search('wx|gtk|opencpn',lib,re.I) for lib in needed):
        raise ValueError('Unexpected GUI library')
    shutil.copyfile(path,packages/path.name)
    catalog['modules'].append(dict(kind='native-independent', id=name,
        version='0.1.0', platform='linux', arch='x86_64', runtime='arch-rolling',
        abi=1, requires=[service], dependencies=needed, file=path.name,
        sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
(packages/'independent-catalog.json').write_text(json.dumps(catalog,indent=2)+'\n')
with tarfile.open(packages/'Independent-SDK.tar.gz','w:gz') as tar:
    tar.add(kit,arcname='Independent-SDK')
for v in ('32','34'):
    top='independent_host_pi-wx'+v
    xml=ET.Element('plugin',version='1')
    for key,value in {'name':'Independent Host','version':'0.1.0.0','release':'0',
            'summary':'Local preview for trusted native modules',
            'description':'Use Preferences to enable modules in independent-preview.',
            'api-version':'1.18','open-source':'yes','author':'OpenCPN Independent Plugins experiment',
            'target':'arch-x86_64','build-target':'arch','build-gtk':'gtk3',
            'target-version':'rolling','target-arch':'x86_64'}.items():
        ET.SubElement(xml,key).text=value
    data=ET.tostring(xml,encoding='utf-8',xml_declaration=True)
    with tarfile.open(packages/(top+'.tar.gz'),'w:gz') as tar:
        info=tarfile.TarInfo(top+'/metadata.xml')
        info.size=len(data)
        tar.addfile(info,io.BytesIO(data))
        tar.add(bundle/'bin'/f'adapter{v}.so',
                arcname=top+'/usr/local/lib/opencpn/libindependent_host_pi.so')
print('Created standalone SDK, local module catalog and matching adapter archives.')
