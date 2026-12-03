#!/usr/bin/env python3
"""Bounded 1 Hz Linux telemetry. All absent counters are JSON null."""
import argparse
import json
import os
import re
import time
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--seconds", type=int, required=True)
p.add_argument("--out", type=Path, required=True)
p.add_argument("--pgid", type=int, help="isolated Chromium process group")
p.add_argument("--cgroup", type=Path, help="isolated Chromium cgroup v2 directory")
args = p.parse_args()
if not 1 <= args.seconds <= 86400:
    p.error("--seconds must be between 1 and 86400")

def read(path):
    try:
        return Path(path).read_text()
    except OSError:
        return ""

def number(value):
    try:
        return int(value)
    except (TypeError,ValueError):
        return None

def cpu():
    line = read("/proc/stat").splitlines()[0].split()[1:9]
    ticks = list(map(int,line))
    return sum(ticks), ticks[3]+ticks[4]

def memory():
    want = ("MemTotal","MemAvailable","SwapTotal","SwapFree","CmaTotal","CmaFree")
    lines = dict(re.findall(r"^(\w+):\s+(\d+) kB",read("/proc/meminfo"),re.M))
    return {key:number(lines.get(key)) for key in want}

def browser():
    result = {}
    rss_pages = 0
    if args.cgroup:
        ids = read(args.cgroup/"cgroup.procs").split()
    else:
        ids = (pid for pid in os.listdir("/proc") if pid.isdecimal())
    for pid in ids:
        stat = read(f"/proc/{pid}/stat")
        if ") " not in stat:
            continue
        name, rest = stat.rsplit(") ",1)
        fields = rest.split()
        if len(fields)<20:
            continue
        group = int(fields[2])
        if args.pgid is not None and group != args.pgid:
            continue
        try:
            exe = os.path.basename(os.readlink(f"/proc/{pid}/exe"))
        except OSError:
            continue
        if exe not in {"chrome","chromium","chromium-browser","chrome_crashpad_handler"}:
            continue
        result[(pid,int(fields[19]))] = int(fields[11])+int(fields[12])
        if len(fields) > 21:
            rss_pages += int(fields[21])
    return result, rss_pages * os.sysconf("SC_PAGE_SIZE") // 1024

def hardware():
    jobs = read("/sys/kernel/debug/dri/0/apple_jobs")
    irq = None
    interrupts = read("/proc/interrupts").splitlines()
    if interrupts:
        cpus = len(interrupts[0].split())
        for line in interrupts[1:]:
            if "208100000.video-codec" in line:
                values = line.split(":",1)[1].split()[:cpus]
                if len(values)==cpus and all(x.isdecimal() for x in values):
                    irq = sum(map(int,values))
                break
    freq = number(read("/sys/class/devfreq/201000000.gpu/cur_freq").strip())
    counters = dict(re.findall(r"^(retired_total|fault) (\d+)$",jobs,re.M))
    return {"gpu_frequency_hz":freq,"gpu_retired_jobs":number(counters.get("retired_total")),
            "gpu_fault_counter":number(counters.get("fault")),"gpu_busy_percent":None,
            "vxd_irq_total":irq}

def group_usage():
    if args.cgroup is None:
        return None
    match = re.search(r"^usage_usec (\d+)$",read(args.cgroup/"cpu.stat"),re.M)
    return int(match[1]) if match else None

clock_ticks = os.sysconf("SC_CLK_TCK")
start = time.monotonic()
previous = None
with args.out.open("x",buffering=1) as out:
    def emit(value):
        print(json.dumps(value, separators=(",",":")),file=out,flush=True)
    emit({"type":"metadata","start_utc":time.strftime("%Y-%m-%dT%H:%M:%SZ",time.gmtime()),
          "kernel":os.uname().release,"boot_id":read("/proc/sys/kernel/random/boot_id").strip(),
          "hz":clock_ticks,"online_cpu":os.cpu_count(),"pgid":args.pgid,"cgroup":str(args.cgroup) if args.cgroup else None,
          "browser_cpu_units":"one fully utilized CPU = 1 core; cgroup usage includes exited processes; proc estimate counts surviving and observed newly started processes",
          "gpu_busy_percent":"unavailable; retired jobs and clock are activity indicators","memory_units":"KiB"})
    for index in range(args.seconds+1):
        time.sleep(max(0,start+index-time.monotonic()))
        now = time.monotonic()
        boottime = time.clock_gettime(time.CLOCK_BOOTTIME)
        system = cpu()
        procs, rss = browser()
        usage = group_usage()
        busy = cores = group_cores = consistent = None
        if previous:
            old_now,old_boot,old_system,old_procs,old_usage = previous
            elapsed=now-old_now
            total=system[0]-old_system[0]
            idle=system[1]-old_system[1]
            expected=elapsed * clock_ticks * len(os.sched_getaffinity(0))
            consistent=total > 0 and 0 <= idle <= total and .65*expected <= total <= 1.35*expected
            if consistent:
                busy=100*(1-idle/total)
            ticks=sum(value-old_procs[key] for key,value in procs.items() if key in old_procs)
            ticks+=sum(value for key,value in procs.items() if key not in old_procs and key[1]/clock_ticks>=old_boot)
            cores=ticks/clock_ticks/elapsed
            if usage is not None and old_usage is not None and usage>=old_usage:
                group_cores=(usage-old_usage)/1e6/elapsed
        emit({"type":"sample","unix":time.time(),"monotonic":now,"elapsed":now-start,
              "host_total_ticks":system[0],"host_idle_ticks":system[1],"host_ticks_consistent":consistent,
              "browser_sum_rss_kib":rss,"cpu_busy_percent":busy,"browser_proc_cpu_cores":cores,"browser_cgroup_cpu_cores":group_cores,
              "browser_processes":len(procs),"memory_kib":memory(),**hardware()})
        previous=(now,boottime,system,procs,usage)
