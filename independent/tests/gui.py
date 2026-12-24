"""Linux X11 acceptance checks. Always start our own server and demo profile."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys
import tempfile
import time

bundle = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
scratch = tempfile.TemporaryDirectory(prefix='independent-gui-')
tmp = Path(scratch.name)
helper = tmp/'x11'
sp.run(['c++', Path(__file__).with_name('x11.cpp'), '-lX11', '-lXtst', '-o', helper], check=True)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def wait_for(test, timeout=12):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if test():
            return
        time.sleep(.08)
    raise TimeoutError(str(test))

def exercise(mode):
    display = sp.Popen([os.environ.get('XVFB','Xvfb'), '-displayfd','1','-screen','0',
                        '1440x1000x24','-nolisten','tcp'], stdout=sp.PIPE)
    proc = recorder = None
    record = mode == 'both' and os.getenv('RECORD')
    name = 'zOfflineTides'
    metrics = {}
    try:
        number = display.stdout.readline().strip()
        assert number.isdigit()
        screen = ':' + number.decode()
        env = dict(os.environ, DISPLAY=screen, INDEPENDENT_TEST_DISPLAY=screen,
                   HOME=str(tmp), XAUTHORITY=str(tmp/'no-cookies'))
        def run(*args):
            assert display.poll() is None
            return sp.check_output([str(v) for v in args], env=env, text=True)
        def x(*args):
            return run(helper, *args)
        def click(a,b):
            x('click',a,b)
        def show(window):
            wait_for(lambda:window in x('list'))
            x('raise',window)
            time.sleep(.25)
            x('raise',window)
            time.sleep(.2)
        def capture(title, tag):
            run('import','-window',title,out/f'{mode}-{tag}.png')
        def open_tool(kind, title):
            for attempt in range(3):
                if title in x('list'): break
                x('icon',kind)
                time.sleep(.6)
            show(title)
            time.sleep(.75)
            show(title)
        def rss():
            for p in Path('/proc').glob('[0-9]*/exe'):
                try:
                    if p.readlink() == app/'opencpn':
                        return int(re.search(r'VmRSS:\s+(\d+)', (p.parent/'status').read_text())[1])
                except (OSError, TypeError):
                    pass
            return None
        console = tmp/f'{mode}.stdout'
        launch_mode = 'core' if mode in ('real','pending','recovery') else mode
        if mode == 'preferences': launch_mode = 'adapter'
        launcher = bundle/'demo.sh'
        if mode == 'recovery':
            test = tmp/'recovery'
            test.mkdir()
            shutil.copytree(bundle/'resources',test/'resources')
            (test/'bin').mkdir()
            shutil.copytree(bundle/'modules',test/'modules')
            shutil.copy2(bundle/'bin/core',test/'bin/core')
            source = Path(__file__).resolve().parents[1]
            script = launcher.read_text()
            for bad in ('BadInit', 'ShortTable'):
                sp.run(['cc','-shared','-fPIC','-I',source.parent/'include',
                        '-DSHORT_TABLE' if bad=='ShortTable' else '-DFAIL_INIT',
                        source/'host'/'bad_module.c','-o',test/'modules'/(bad+'.ocpnmod')],check=True)
                script=script.replace('[Independent]',f'[PlugIns/{bad}.ocpnmod]\nbEnabled=1\n[Independent]')
            (test/'SHA256SUMS').write_text(''.join(sha(f)+'  '+str(f.relative_to(test))+'\n'
                for f in [test/'bin/core',*(test/'modules').iterdir()]))
            launcher=test/'demo.sh'
            launcher.write_text(script)
            launcher.chmod(0o700)
        if mode == 'pending':
            test = tmp/'pending'
            test.mkdir()
            shutil.copytree(bundle/'resources',test/'resources')
            (test/'bin').mkdir()
            (test/'modules').mkdir()
            shutil.copyfile(bundle/'modules/synthetic.xtdt',test/'modules/synthetic.xtdt')
            shutil.copy2(bundle/'bin/core',test/'bin/core')
            source = Path(__file__).resolve()
            plugin = test/'modules/PendingTest.ocpnmod'
            sp.run(['c++','-shared','-fPIC','-std=c++17','-I',source.parents[2]/'include',
                    source.with_name('pending.cpp'),'-o',plugin], check=True)
            (test/'SHA256SUMS').write_text(''.join(sha(f)+'  '+str(f.relative_to(test))+'\n'
                for f in [plugin,test/'bin/core',test/'modules/synthetic.xtdt']))
            name='PendingTest'
            script=launcher.read_text().replace('zOfflineTides',name)
            launcher=test/'demo.sh'
            launcher.write_text(script)
            launcher.chmod(0o700)
        t0=time.monotonic()
        with console.open('w') as stream:
            proc=sp.Popen([launcher,launch_mode],stdout=stream,stderr=stream,env=env)
        wait_for(lambda:'Isolated test profile ' in console.read_text())
        app=Path(re.search(r'Isolated test profile (\S+)',console.read_text())[1])
        assert re.fullmatch('/tmp/IndependentDemo[.][a-zA-Z0-9]+/app',str(app))
        log=app/'opencpn.log'
        wait_for(lambda:'Welcome to OpenCPN' in x('list'))
        metrics['launch_to_notice_ms']=round((time.monotonic()-t0)*1000)
        wait_for(lambda:log.exists() and str(app/'opencpn.conf') in log.read_text())
        assert '/.opencpn/opencpn.conf' not in log.read_text()
        click(326,506) if mode.endswith("34") else click(556,592)
        wait_for(lambda:'Finalize Canvases' in log.read_text(), 25)
        time.sleep(.65)
        metrics['idle_rss_kib']=rss()
        if mode in ('off','safe','release','legacy'):
            assert 'Independent Host: activated' not in log.read_text()
            if mode in ('legacy','off'): assert 'initialization complete; package_loaded=1' in log.read_text()
            capture('root','control')
        elif mode == 'pending':
            open_tool('tide',name)
            click(432,308)
            marker=app/'synthetic.xtdt.test'
            wait_for(lambda:marker.exists() and 'worker entered' in marker.read_text())
            capture(name,'calculating')
        elif mode == 'empty':
            click(27,62)
            show('Options')
            time.sleep(1)
            show("Options")
            click(688,199)
            time.sleep(.35)
            click(688,199)
            time.sleep(.6)
            show('Options')
            for i in range(2):
                click(650,772)
                show('Select plugin file')
                x('type','Select plugin file',str(app/'import'/ 'zOfflineTides.ocpnmod'))
                time.sleep(.7)
                if "Select plugin file" in x("list"):
                    click(1189,937)
                    time.sleep(.7)
                print("Trust prompt", x("list"),flush=True)
                capture("root",f"prompt{i}")
                installed=app/'independent'/'zOfflineTides.ocpnmod'
                old=installed.stat().st_ino if installed.exists() else None
                tick=time.monotonic()
                click(789,563 if i==0 else 588)
                wait_for(lambda:installed.exists() and installed.stat().st_ino!=old)
                metrics['replace_ms' if i else 'import_ms']=round((time.monotonic()-tick)*1000)
                time.sleep(.9)
                show('Options')
                capture('Options',f'import{i}')
                assert sha(app/'independent'/'zOfflineTides.ocpnmod')==sha(bundle/'modules'/'zOfflineTides.ocpnmod')
            for i in range(3):
                click(824,282)
                time.sleep(.5)
                show('Options')
            click(388,282)
            time.sleep(.3)
            capture('Options','selected')
            click(525,346)
            time.sleep(.5)
            click(730,536)
            time.sleep(.6)
            show('Options')
            assert not (app/'independent'/'zOfflineTides.ocpnmod').exists()
            assert log.read_text().count('Independent Host: activated')==2
            click(777,831)
            time.sleep(1)
        else:
            paths=re.findall(r'Independent Host: activated (\S+) with',log.read_text())
            assert len(paths)==2, paths
            for path in map(Path,paths):
                assert path.is_relative_to(app)
                metrics[path.name]=sha(path)
                assert sha(path)==sha(bundle/'modules'/path.name)
            if record:
                recorder=sp.Popen(['ffmpeg','-loglevel','error','-y','-f','x11grab','-framerate','12',
                   '-video_size','1040x900','-i',screen,'-an','-c:v','libx264','-preset','ultrafast',
                   '-pix_fmt','yuv420p',out/'demonstration.mp4'],env=env,stdin=sp.PIPE)
            if mode=='preferences':
                click(27,62)
                show('Options')
                time.sleep(1)
                show('Options')
                click(688,199)
                time.sleep(.35)
                click(688,199)
                time.sleep(.5)
                show('Options')
                click(388,282)
                time.sleep(.4)
                capture('Options','selected')
                click(385,346)
                show('Independent Host')
                capture('Independent Host','choices')
                for i in range(2):
                    click(329,497)
                    time.sleep(.2)
                    capture('Independent Host',f'toggle{i}')
                    click(912,588)
                    time.sleep(.6)
                    show('Options')
                    if i==0:
                        click(385,346)
                        show('Independent Host')
                assert log.read_text().count('zPosition.ocpnmod with wxWidgets') == 2
                assert log.read_text().count('zOfflineTides.ocpnmod with wxWidgets') == 1
                metrics['position_reactivated']=True
                click(778,831)
                time.sleep(.7)
            if mode=='coexist':
                assert 'initialization complete; package_loaded=1' in log.read_text()
                show('Tidal Height Forecast')
                capture('Tidal Height Forecast','conventional')
                x('move','Tidal Height Forecast',540,0)
                time.sleep(.4)
            if mode=='both':
                assert 'initialization complete' in log.read_text()
                click(27,62)
                show('Options')
                click(687,199)
                time.sleep(.6)
                show('Options')
                capture('Options','manager')
                time.sleep(1)
                click(778,831)
                time.sleep(1)
            open_tool('tide',name)
            if mode=='real':
                shutil.copyfile(os.environ['TIDE_REAL'],app/'real.xtdt')
                click(480,29)
                x('type',name,str(app/'real.xtdt'))
            click(480,229)
            x('type',name,'2026-12-24 09:58')
            click(432,308)
            wait_for(lambda:'series ready' in log.read_text())
            time.sleep(.5)
            capture(name,'forecast')
            if mode=='coexist':
                x('move',name,55,0)
                show('Tidal Height Forecast')
                capture('root','together')
                x('move',name,211,0)
                show(name)
            if mode=='real':
                for j in range(2,26):
                    click(432,308)
                    wait_for(lambda:log.read_text().count('series ready')>=j)
            metrics['forecast_rss_kib']=rss()
            assert '289 samples, 8 events' in log.read_text()
            time.sleep(.8)
            click(377,269)
            time.sleep(.3)
            capture(name,'local')
            open_tool('locator','zPosition')
            click(430,360)
            time.sleep(.6)
            capture('zPosition','locator')
            time.sleep(.8)
            show(name)
            click(432,308)
        x('close')
        exit_code = proc.wait(timeout=15)
        assert exit_code == 0
        if mode=='recovery':
            assert 'Plugin initialization failed' in log.read_text()
            assert 'Incompatible independent plugin ABI' in log.read_text()
            for bad in ('BadInit','ShortTable'):
                assert '[PlugIns/'+bad+'.ocpnmod]\nbEnabled=0' in (app/'opencpn.conf').read_text()
            metrics['failed_modules_disabled']=True
        if mode=='pending':
            assert 'worker drained' in marker.read_text()
            metrics['worker_drained']=True
        assert 'MyApp exiting cleanly' in log.read_text()
        print(mode,metrics,flush=True)
        (out/f'{mode}.json').write_text(json.dumps(metrics,indent=2)+'\n')
    except Exception:
        if display.poll() is None: capture('root','failure')
        print(console.read_text()[:550],flush=True)
        raise
    finally:
        if recorder is not None: recorder.communicate(input=b'q',timeout=10)
        if proc is not None and proc.poll() is None:
            x('close')
            try: proc.wait(timeout=3)
            except sp.TimeoutExpired: pass
        if 'log' in locals() and log.exists():
            lines=[l for l in log.read_text().splitlines() if re.search(
                r'Config_File|OpenCPN version|wxWidgets version|Independent Host:|Deactivating PlugIn|initialization complete|exiting cleanly',l)]
            (out/f'{mode}.log').write_text('\n'.join(lines)+'\n')
        display.terminate()
        display.wait()

for scenario in sys.argv[3:]:
    exercise(scenario)
