"""Invoke as root only after the test gates open and the local fixture server is ready."""
import json
import os
import pwd
import re
import shutil
import subprocess
import sys
import threading
import time
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import urlsplit, parse_qs
from urllib.request import urlopen
from policy import LivePolicy, health, historical_summary, new_kernel_fault, device_holders

T = time.monotonic
FIX = Path(__file__).resolve().parent
if len(sys.argv) != 5:
    raise SystemExit('Usage: guard.py OUT BROWSER URL CACHE-CONDITION')
OUT, BINARY, URL, cache = Path(sys.argv[1]).resolve(), sys.argv[2], sys.argv[3], sys.argv[4]
parsed = urlsplit(URL)
query = parse_qs(parsed.query)
required = {'mode':{'h264','hevc','aquarium','all'}, 'pair':{'360','1080'}, 'fish':{'1000','10000'}, 'size':{'512','1024'}}
if (parsed.scheme, parsed.netloc, parsed.path) != ('http', '127.0.0.1:8765', '/') or set(query) != set(required) or any(len(query[k]) != 1 or query[k][0] not in allowed for k,allowed in required.items()):
    raise SystemExit('Expected explicit mode, pair, fish and size at the local fixture endpoint')
if not OUT.is_relative_to('/var/tmp/testgpu-guard-v2') or OUT.parent != Path('/var/tmp/testgpu-guard-v2'):
    raise SystemExit('Expected a fresh run directory directly under /var/tmp/testgpu-guard-v2')
if os.geteuid() != 0:
    raise SystemExit('Root needed for the kernel observer, telemetry and test unit')
if BINARY != 'private-r62-v3' and (not BINARY.startswith('/') or not Path(BINARY).is_file()):
    raise SystemExit('Pass the verified absolute stock Chromium launcher path')
OUT.mkdir(exist_ok=False)
OUT.chmod(0o755)
who = pwd.getpwnam('tablet')
browser_out = OUT / 'browser'
browser_out.mkdir(mode=0o750)
os.chown(browser_out, who.pw_uid, who.pw_gid)
unit = 'testgpu-baseline-' + str(os.getpid()) + '-' + str(int(T())) + '.service'
files = ['monitor.py', 'chrome_capture.py']
if not all((FIX / filename).is_file() for filename in files):
    raise SystemExit('Expected monitor.py and chrome_capture.py in fixture directory')
with urlopen(URL, timeout=2) as res:
    if res.status != 200:
        raise RuntimeError('Local dashboard returned %d' % res.status)
home = Path(who.pw_dir)
env = {'HOME': str(home), 'DISPLAY': ':0', 'XDG_RUNTIME_DIR': '/run/user/' + str(who.pw_uid),
       'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/run/user/%d/bus' % who.pw_uid}
# Match the active tablet desktop session's Xauthority if it uses a custom location.
auth = Path(env['XDG_RUNTIME_DIR']) / 'Xauthority'
if not auth.is_file():
    auth = home / '.Xauthority'
for entry in Path('/proc').glob('[0-9]*/environ'):
    try:
        if entry.stat().st_uid != who.pw_uid:
            continue
        pairs = dict(s.split(b'=',1) for s in entry.read_bytes().split(b'\0') if b'=' in s)
        if pairs.get(b'DISPLAY') in (b':0',b':0.0') and b'XAUTHORITY' in pairs:
            candidate = Path(os.fsdecode(pairs[b'XAUTHORITY']))
            if candidate.is_file():
                auth = candidate
                break
    except OSError:
        pass
if auth.is_file():
    env['XAUTHORITY'] = str(auth)
root_state = {'boot_id':Path('/proc/sys/kernel/random/boot_id').read_text().strip(), 'unit':unit,'policy':'v2','cache_condition':cache,'page_size_bytes':os.sysconf('SC_PAGE_SIZE'),'t':T(), 'utc':datetime.now(timezone.utc).isoformat(), 'url':URL, 'hertz':os.sysconf('SC_CLK_TCK'),
              'nproc':os.cpu_count(), 'tablet_env':env, 'browser':BINARY, 'observer_pid':os.getpid()}
(OUT / 'run.json').write_text(json.dumps(root_state, indent=2))
def save(name, txt):
    (OUT / name).write_text(txt)
def command(argv, **kwargs):
    return subprocess.run(argv, check=False, text=True, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, timeout=kwargs.get('timeout',4)).stdout.strip()
display_probe = ['xdpyinfo'] if shutil.which('xdpyinfo') else ['xset','q']
if not shutil.which(display_probe[0]):
    raise SystemExit('No X11 display probe available')
else:
    chk = subprocess.run(['runuser','-u','tablet','--','env',*[k+'='+v for k,v in env.items()],*display_probe],
                         stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=3)
    if chk.returncode:
        raise SystemExit('tablet user cannot open X11 display :0 with recovered credentials')

fault = threading.Event()
shutdown = threading.Event()
begun = threading.Event()
def halt():
    if begun.is_set():
        for argv in (['systemctl','kill','--signal=SIGKILL',unit], ['systemctl','--no-block','stop',unit]):
            try:
                command(argv, timeout=2)
            except (OSError,subprocess.TimeoutExpired):
                pass
# Anchor first. Historical lines only describe prior state. Every line after this
# record is replayed to the watcher, including lines generated during the history read.
journal = ['journalctl','-k','-b','0','--no-pager']
anchor = subprocess.run(journal+['-n','1','--show-cursor','-o','cat'],check=True,text=True,capture_output=True,timeout=5)
cursor = next((l[len('-- cursor: '):] for l in anchor.stdout.splitlines() if l.startswith('-- cursor: ')), None)
if not cursor:
    raise RuntimeError('Kernel cursor unavailable')
hist = subprocess.run(journal+['-o','short-monotonic'],check=True,text=True,capture_output=True,timeout=8)
save('preflight.json',json.dumps(dict(cursor=cursor,history=historical_summary(hist.stdout.splitlines()),health=health(),device_holders=device_holders(),t=T()),indent=2))
kernel = subprocess.Popen(journal+['--after-cursor='+cursor,'--follow','--no-tail','-o','short-monotonic'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, bufsize=0)
def watch():
    written = 0
    with (OUT / 'kernel-incremental.log').open('w',buffering=1) as log:
        while not shutdown.is_set():
            line = kernel.stdout.readline()
            if not line:
                if not shutdown.is_set():
                    fault.set()
                    save('guard-error.txt','Incremental kernel observer exited')
                    halt()
                return
            s = line.decode(errors='replace').rstrip()
            if written < 120000:
                row = '%.6f %s\n' % (T(),s)
                log.write(row)
                written += len(row)
            if new_kernel_fault(s) and not fault.is_set():
                fault.set()
                save('stop-reason.txt','first new kernel fault %.6f %s\n' % (T(),s))
                halt()
threading.Thread(target=watch, daemon=True).start()

def pids(cg):
    if not cg:
        return []
    path = Path('/sys/fs/cgroup') / cg.lstrip('/') / 'cgroup.procs'
    try:
        return [int(s) for s in path.read_text().split()]
    except (FileNotFoundError, ProcessLookupError):
        return []

def proc(pid, details):
    p = Path('/proc') / str(pid)
    try:
        stat = (p / 'stat').read_text()
        fields = stat[stat.rindex(')')+2:].split()
        argv = (p / 'cmdline').read_bytes().replace(b'\0', b' ').decode(errors='replace').strip()
        exe = os.readlink(p / 'exe')
        row = dict(pid=pid, utime=int(fields[11]), stime=int(fields[12]), starttime=int(fields[19]), uid=p.stat().st_uid, exe=exe, argv=argv)
        if details:
            row['libs'] = sorted(set(x.split(None,5)[-1] for x in (p / 'maps').read_text().splitlines()
                if re.search(r'(/dri/|libva|libv4l|libvulkan|libEGL|libGLES|libgbm|libgallium|libGLX|libdrm|libavcodec|/swiftshader/)', x, re.I)))
            devices = []
            drm_fdinfo = []
            for fd in (p / 'fd').iterdir():
                try:
                    dest = os.readlink(fd)
                except OSError:
                    continue
                if dest.startswith(('/dev/video','/dev/media','/dev/dri/')):
                    devices.append(dest)
                    if dest.startswith('/dev/dri/'):
                        try:
                            fdinfo = (p / 'fdinfo' / fd.name).read_text()
                            drm_fdinfo.append(dict(device=dest, fields=[s for s in fdinfo.splitlines() if s.startswith('drm-')]))
                        except OSError:
                            pass
            row['device_fds'] = sorted(set(devices))
            row['drm_fdinfo'] = drm_fdinfo
        return row
    except (OSError,ValueError,IndexError):
        return None

def sample(cg, details):
    now = T()
    cpus = [s for s in Path('/proc/stat').read_text().splitlines() if s.startswith('cpu')]
    plist = [r for pid in pids(cg) if (r:=proc(pid, details)) is not None]
    return dict(t=now, utc=time.time(), cpustat=cpus, online=Path('/sys/devices/system/cpu/online').read_text().strip(), procs=plist)

monitor_stdout = (OUT / 'monitor-stdout.log').open('w')
mon = subprocess.Popen(['python3','-u',str(FIX/'monitor.py'),'--seconds','90','--cgroup','/sys/fs/cgroup/system.slice/'+unit,'--out',str(OUT / 'resources.raw')],
                       stdout=monitor_stdout,stderr=subprocess.STDOUT)
cg = ''
policy=LivePolicy()
def check_health(row):
    current = health()
    row['health'] = current
    return policy.check(row['t'],current)
end_reason = 'unknown'
try:
    with (OUT / 'processes.ndjson').open('w',buffering=1) as raw:
        start = T()
        for sec in range(31):
            if fault.is_set() or mon.poll() is not None:
                end_reason='idle-observer-fault'
                raise RuntimeError('Observer or resource monitor failed during idle')
            time.sleep(max(0,start+sec-T()))
            row = sample('',False)
            reason = check_health(row)
            raw.write(json.dumps(row,separators=(',',':'))+'\n')
            if reason:
                end_reason=reason
                save('stop-reason.txt',reason)
                raise RuntimeError(reason)
        submitted = T()
        if fault.is_set():
            end_reason='prelaunch-kernel-watchdog'
            raise RuntimeError(end_reason)
        # This is a per-run unit under the normal desktop UID; only this unit can be stopped by the guard.
        launch = ['systemd-run','--quiet','--unit='+unit,'--uid=tablet','--gid='+str(who.pw_gid),
                  '--property=RuntimeMaxSec=55s','--property=TimeoutStopSec=2s','--property=KillMode=control-group',
                  *['--setenv='+k+'='+v for k,v in env.items()],
                  '/usr/bin/python3',str(FIX/'chrome_capture.py'),str(browser_out),URL,BINARY]
        begun.set()
        result = subprocess.run(launch, text=True, capture_output=True, timeout=5)
        save('unit-launch.txt',repr(launch)+'\n'+result.stdout+result.stderr)
        if result.returncode:
            raise RuntimeError('Transient Chromium test unit failed to start')
        if fault.is_set():
            end_reason='kernel-watchdog-during-launch'
            raise RuntimeError(end_reason)
        cg = command(['systemctl','show','-p','ControlGroup','--value',unit])
        if not cg or not cg.startswith('/'):
            raise RuntimeError('Dedicated browser cgroup unavailable')
        progress = {}
        last_sample = None
        for sec in range(56):
            if fault.is_set():
                end_reason='kernel-watchdog'
                break
            if mon.poll() is not None:
                raise RuntimeError('1Hz monitor exited early')
            time.sleep(max(0,submitted+sec-T()))
            row = sample(cg,sec%4==0)
            reason = check_health(row)
            raw.write(json.dumps(row, separators=(',',':'))+'\n')
            if reason:
                end_reason=reason
                save('stop-reason.txt',reason)
                break
            nav = browser_out / 'navigation.json'
            if nav.is_file():
                try:
                    start_work = json.loads(nav.read_text())['t']
                    snapshots = browser_out/'snapshots.ndjson'
                    sample_data = {}
                    if snapshots.is_file():
                        with snapshots.open() as stream:
                            for line in stream:
                                try:
                                    sample_data = json.loads(line)
                                except ValueError:
                                    pass
                    snap = sample_data.get('snapshot') or {}
                    if sample_data.get('t') != last_sample:
                        last_sample = sample_data.get('t')
                        for name,video in (snap.get('videos') or {}).items():
                            count = video.get('presentedFrames')
                            if count is None and video.get('frames') is not None:
                                count = video['frames'] - (video.get('dropped') or 0)
                            if count is not None and (count > 0 or video.get('readyState',0) >= 2) and progress.get(name,(None,None))[0] != count:
                                progress[name] = (count, last_sample)
                        aqua = snap.get('aquarium') or {}
                        if aqua.get('ready') and aqua.get('requestId') is not None:
                            count = aqua['requestId']
                            if progress.get('aquarium',(None,None))[0] != count:
                                progress['aquarium'] = (count,last_sample)
                    stalled = [name for name,(_,t0) in progress.items() if T()-t0 >= 10]
                    if stalled:
                        end_reason='10s-frame-stall-' + '-'.join(stalled)
                        save('stop-reason.txt',end_reason)
                        break
                    if T()-start_work >= 29:
                        end_reason='29s-workload-hard-limit'
                        break
                except (KeyError,ValueError):
                    pass
            if T()-submitted > 20 and not nav.is_file():
                end_reason='navigation-start-timeout'
                break
            if sec>0 and not pids(cg):
                end_reason='test-unit-ended'
                break
        if end_reason=='unknown':
            end_reason='outer-time-limit'
finally:
    halt()
    save('unit-state.txt', command(['systemctl','show',unit,'-p','ActiveState,SubState,ExecMainStatus,Result,ControlGroup']))
    save('unit-journal.log', command(['journalctl','-u',unit,'--no-pager','-n','60','-o','short-monotonic']))
    time.sleep(2)
    shutdown.set()
    kernel.terminate()
    try:
        kernel.wait(timeout=2)
    except subprocess.TimeoutExpired:
        kernel.kill()
    mon.terminate()
    try:
        mon.wait(timeout=2)
    except subprocess.TimeoutExpired:
        mon.kill()
    monitor_stdout.close()
    save('guard-end.json',json.dumps(dict(t=T(),reason=end_reason, fault=fault.is_set(), remaining_pids=pids(cg)),indent=2))
if fault.is_set() or end_reason != 'test-unit-ended' or not (browser_out/'capture-ok.json').is_file():
    raise SystemExit(2)
