"""Run in a dedicated transient unit as tablet. Chrome's debugging pipe is private."""
import base64
import json
import os
import queue
import subprocess
import sys
import threading
import time
from pathlib import Path

OUT, URL, BINARY = Path(sys.argv[1]), sys.argv[2], sys.argv[3]
T = time.monotonic

def dump(name, value):
    (OUT / name).write_text(json.dumps(value, indent=2) + "\n")

class DevTools:
    def __init__(self, process_pid, reader, writer):
        self.pid = process_pid
        self.inbox = queue.Queue()
        self.writer = writer
        self.serial = 0
        self.session = None
        self.start = T()
        threading.Thread(target=self.pump, args=(reader,), daemon=True).start()

    def pump(self, reader):
        pending = bytearray()
        try:
            with (OUT / 'browser-events.ndjson').open('w', buffering=1) as logfile:
                while True:
                    data = os.read(reader, 65536)
                    if not data:
                        break
                    pending.extend(data)
                    while 0 in pending:
                        index = pending.index(0)
                        packet = json.loads(pending[:index])
                        del pending[:index + 1]
                        if 'id' in packet:
                            self.inbox.put(packet)
                        elif packet.get('method', '').startswith(('Media.', 'Log.', 'Runtime.consoleAPICalled', 'Runtime.exceptionThrown', 'Inspector.', 'Target.targetCrashed')):
                            logfile.write(json.dumps(dict(t=T(), event=packet), separators=(',', ':')) + '\n')
        finally:
            self.inbox.put(None)

    def call(self, method, params=None, target=False, timeout=4):
        self.serial += 1
        packet = dict(id=self.serial, method=method, params=params or {})
        if target:
            packet['sessionId'] = self.session
        self.writer.write(json.dumps(packet).encode('utf8') + b'\0')
        end = T() + timeout
        while T() < end:
            response = self.inbox.get(timeout=max(.01, end - T()))
            if response is None:
                raise EOFError('Chromium closed the debugging pipe')
            if response.get('id') == packet['id']:
                if 'error' in response:
                    raise RuntimeError(str(response['error']))
                return response['result']
        raise TimeoutError(method)

    def evaluate(self, expression):
        result = self.call('Runtime.evaluate', dict(expression=expression, returnByValue=True, awaitPromise=True), True, 2)
        if 'exceptionDetails' in result:
            return dict(exception=result['exceptionDetails'])
        return result.get('result', {}).get('value')

# Sending source pipe FDs separately avoids aliasing an inherited FD during setup.
import fcntl
r0, writer = os.pipe()
reader, w0 = os.pipe()
rchild = fcntl.fcntl(r0, fcntl.F_DUPFD_CLOEXEC, 10)
wchild = fcntl.fcntl(w0, fcntl.F_DUPFD_CLOEXEC, 10)
os.close(r0)
os.close(w0)
profile = OUT / 'browser-profile'
flags = ['--autoplay-policy=no-user-gesture-required']
if BINARY == 'private-r62-v3':
    from private_config import select
    BINARY, extra, settings = select(OUT)
    flags.extend(extra)
    os.environ.update(settings)

args = [BINARY, *flags, '--remote-debugging-pipe', '--no-first-run', '--no-default-browser-check',
        '--ozone-platform=x11', '--user-data-dir=' + str(profile), 'about:blank']
dump('browser-requested.json', dict(argv=args, env={k: os.environ.get(k) for k in
    ('HOME','DISPLAY','XAUTHORITY','XDG_RUNTIME_DIR','LIBVA_DRIVER_NAME','LIBVA_DRIVERS_PATH','LD_LIBRARY_PATH','LIBGL_DRIVERS_PATH','MESA_LOADER_DRIVER_OVERRIDE','GALLIUM_DRIVER','VK_DRIVER_FILES','LD_PRELOAD')}))
redirect = 'exec 3<&"$1" 4>&"$2"; shift 2; exec "$@"'
with (OUT / 'chromium.stderr').open('w') as chrome_err:
    child = subprocess.Popen(['/bin/bash','-c',redirect,'browser-pipe',str(rchild),str(wchild),*args],
                             pass_fds=(rchild,wchild), stdout=chrome_err, stderr=chrome_err)
os.close(rchild)
os.close(wchild)
cdp = DevTools(child.pid, reader, os.fdopen(writer, 'wb', buffering=0))
try:
    dump('browser-version.json', cdp.call('Browser.getVersion', timeout=8))
    limits = T() + 5
    while True:
        pages = [x for x in cdp.call('Target.getTargets')['targetInfos'] if x['type'] == 'page' and x['url'] == 'about:blank']
        if pages:
            break
        if T() > limits:
            raise RuntimeError('The blank test window did not appear')
        time.sleep(.15)
    cdp.session = cdp.call('Target.attachToTarget', dict(targetId=pages[0]['targetId'], flatten=True))['sessionId']
    for domain in ('Page', 'Runtime', 'Media', 'Log'):
        cdp.call(domain + '.enable', target=True)
    dump('gpu-info.json', cdp.call('SystemInfo.getInfo', timeout=5))
    started = T()
    dump('navigation.json', dict(t=started, url=URL, response=cdp.call('Page.navigate', dict(url=URL), True)))
    # Bound separation between initial navigation and final close including a screenshot.
    # The host supervisor enforces a 30 s cutoff independently.
    evidence = {}
    from urllib.parse import urlsplit, parse_qs
    mode = parse_qs(urlsplit(URL).query)['mode'][0]
    expected = {'h264','hevc','aquarium'} if mode == 'all' else {mode}
    with (OUT / 'snapshots.ndjson').open('w', buffering=1) as log:
        for offset in range(1,23):
            time.sleep(max(0, started + offset - T()))
            now = T()
            if now >= started + 24:
                break
            try:
                val = cdp.evaluate('window.testgpu ? window.testgpu.snapshot() : ({ready:document.readyState, url:location.href})')
                log.write(json.dumps(dict(t=now, finished=T(), snapshot=val), separators=(',', ':')) + '\n')
                if isinstance(val,dict):
                    for name,v in (val.get('videos') or {}).items():
                        count=v.get('presentedFrames')
                        if count is None and v.get('frames') is not None:
                            count=v['frames']-(v.get('dropped') or 0)
                        if count is not None:
                            evidence.setdefault(name,[]).append(count)
                    scene=val.get('aquarium') or {}
                    if scene.get('ready') and scene.get('models',0) > 0 and scene.get('requestId') is not None:
                        evidence.setdefault('aquarium',[]).append(scene['requestId'])
            except (TimeoutError, queue.Empty, RuntimeError) as exc:
                log.write(json.dumps(dict(t=now, error=str(exc))) + '\n')
    if T() - started < 25:
        try:
            shot = cdp.call('Page.captureScreenshot', dict(format='jpeg', quality=65), True, 2)
            (OUT / 'dashboard.jpg').write_bytes(base64.b64decode(shot['data'], validate=True))
        except (TimeoutError, queue.Empty, RuntimeError) as exc:
            dump('screenshot-error.json', str(exc))
    progressed = {k for k,values in evidence.items() if len(set(values)) > 1}
    dump('workload-progress.json',dict(t=T(),expected=sorted(expected),progressed=sorted(progressed)))
    if not expected <= progressed:
        raise RuntimeError('Expected frame progress missing: '+','.join(sorted(expected-progressed)))
    dump('capture-ok.json',dict(t=T()))
finally:
    dump('capture-ended.json', dict(t=T()))
    try:
        cdp.call('Browser.close', timeout=1)
    except Exception:
        pass
    try:
        child.wait(timeout=1)
    except subprocess.TimeoutExpired:
        child.terminate()
