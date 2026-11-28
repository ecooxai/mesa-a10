"""Iteration 2 live guard policy; Linux CMA pool counters are expressed in pages."""
import glob
import os
import re
from pathlib import Path

FAULT = re.compile(r'(?:apple[-_ ]?vxd|vxd[-_ ]?dec|powervr|pvr[-_ ]?drm|rogue|apple[-_ ]?adbe|\bgpu\b).*?(?:fail|cannot allocate|out of memory|fault|hang|time[d ]?out|reset|recover)|(?:hardware|GPU) (?:fault|hang|reset)|cma_alloc.*fail|oom-kill:|Out of memory:|Killed process [0-9]+', re.I)

HEVC_PICTURE_REFUSED = re.compile(
    r'\bapple-vxd\b[^\n]*\bhevc\s+decode\s*:\s*picture\s+refused\b', re.I
)

def read(path):
    try:
        return Path(path).read_text().strip()
    except OSError:
        return None

def integer(path):
    value = read(path)
    return int(value) if value and value.isdecimal() else None

def pressure():
    psi = {}
    for line in (read('/proc/pressure/memory') or '').splitlines():
        kind, *rest = line.split()
        psi[kind] = dict(item.split('=') for item in rest)
    return psi

def health():
    mem = dict(re.findall(r'^(\w+):\s+(\d+) kB', read('/proc/meminfo') or '', re.M))
    pools = {}
    for directory in glob.glob('/sys/kernel/mm/cma/*'):
        name = Path(directory).name
        counters = {k:integer(Path(directory)/k) for k in ('available_pages','total_pages','alloc_pages_fail','alloc_pages_success')}
        counters['maxchunk_pages'] = integer(Path('/sys/kernel/debug/cma')/name/'maxchunk')
        pools[name] = counters
    jobs = read('/sys/kernel/debug/dri/0/apple_jobs') or ''
    fault = re.search(r'^fault (\d+)$',jobs,re.M)
    return dict(mem_available_kib=int(mem['MemAvailable']), cma_free_kib=int(mem['CmaFree']) if 'CmaFree' in mem else None,
                memory_psi=pressure(), cma_pools=pools or None, gpu_faults=int(fault[1]) if fault else None)

class LivePolicy:
    def __init__(self):
        self.previous = None
        self.pressure_start = None

    def check(self, now, current):
        prior, self.previous = self.previous or {}, current
        old_fault, new_fault = prior.get('gpu_faults'), current.get('gpu_faults')
        if old_fault is not None and new_fault is not None and new_fault > old_fault:
            return 'GPU fault counter increased'
        for name, pool in (current.get('cma_pools') or {}).items():
            old = ((prior.get('cma_pools') or {}).get(name) or {}).get('alloc_pages_fail')
            new = pool.get('alloc_pages_fail')
            if old is not None and new is not None and new > old:
                return f'CMA failed allocation counter increased in {name} ({old} -> {new} pages)'
        # A low amount of unused CMA alone says nothing about reclaimable file cache.
        full = current['memory_psi'].get('full',{}).get('avg10')
        if current['mem_available_kib'] < 128*1024 and (full is None or float(full) >= 1):
            if self.pressure_start is None:
                self.pressure_start = now
            if now-self.pressure_start >= 3:
                return 'MemAvailable below 128 MiB with sustained full PSI or unavailable PSI'
        else:
            self.pressure_start = None

def new_kernel_fault(line):
    return bool(FAULT.search(line) or HEVC_PICTURE_REFUSED.search(line))

def historical_summary(lines):
    matches = [line for line in lines if new_kernel_fault(line)]
    return dict(count=len(matches), latest=matches[-10:])

def device_holders():
    holders = []
    for proc in Path('/proc').glob('[0-9]*'):
        try:
            paths = set()
            for fd in (proc/'fd').iterdir():
                try:
                    target = os.readlink(fd)
                except OSError:
                    continue
                if target.startswith(('/dev/dri/', '/dev/media', '/dev/video')):
                    paths.add(target)
            if paths:
                holders.append(dict(pid=int(proc.name),comm=read(proc/'comm'),devices=sorted(paths)))
        except OSError:
            pass
    return holders
