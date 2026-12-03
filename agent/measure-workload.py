#!/usr/bin/env python3
"""Run one workload and record Linux CPU, RAM and A10 counters at 1 Hz."""
import argparse
import json
import os
import re
import resource
import threading
import signal
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

JOBS = Path("/sys/kernel/debug/dri/0/apple_jobs")
FREQ = Path("/sys/class/devfreq/201000000.gpu/cur_freq")
INTERRUPTS = Path("/proc/interrupts")
VXD_LABEL = "208100000.video-codec"
BACKLIGHT = Path("/sys/class/backlight")
HZ = os.sysconf("SC_CLK_TCK")
PAGE_MIB = os.sysconf("SC_PAGE_SIZE") / 1048576


def read(path):
    try:
        return path.read_text()
    except OSError:
        return ""


def vxd_irq(path=INTERRUPTS):
    try:
        with path.open() as stream:
            cpus = stream.readline().split()
            if not cpus or not all(re.fullmatch(r"CPU\d+", cpu) for cpu in cpus):
                return None
            for line in stream:
                if VXD_LABEL not in line:
                    continue
                irq, _, rest = line.partition(":")
                fields = rest.split()
                if not irq.strip().isdecimal() or len(fields) <= len(cpus):
                    continue
                # Shared IRQ lines cannot isolate this device's interrupt count.
                if fields[-1] != VXD_LABEL or fields[-2].endswith(","):
                    continue
                counts = fields[:len(cpus)]
                if all(count.isdecimal() for count in counts):
                    per_cpu = dict(zip(cpus, map(int, counts)))
                    return dict(irq=int(irq), label=VXD_LABEL, per_cpu=per_cpu,
                                total=sum(per_cpu.values()))
    except OSError:
        pass
    return None


def backlight_devices(root=BACKLIGHT):
    try:
        entries = sorted(root.iterdir())
    except OSError:
        return None
    devices = []
    for entry in entries:
        try:
            device_path = str(entry.resolve(strict=True))
        except (OSError, RuntimeError):
            device_path = None
        device = dict(name=entry.name, path=device_path)
        for attr in ("brightness", "actual_brightness", "max_brightness", "bl_power"):
            raw = read(entry / attr).strip()
            device[attr] = int(raw) if raw.isdecimal() else None
        devices.append(device)
    return devices


def process_family(root):
    # One read per process. Include descendants which changed session, as well
    # as processes still in our dedicated session that were reparented.
    infos = {}
    children = {}
    for entry in os.scandir("/proc"):
        if not entry.name.isdecimal():
            continue
        fields = read(Path(entry.path) / "stat").rpartition(") ")[2].split()
        if len(fields) < 22:
            continue
        pid = int(entry.name)
        parent, session = int(fields[1]), int(fields[3])
        ticks = sum(map(int, fields[11:15]))
        infos[pid] = (session, ticks, int(fields[21]))
        children.setdefault(parent, []).append(pid)
    selected = {pid for pid, (session, _, _) in infos.items() if session == root}
    if root in infos:
        selected.add(root)
    pending = list(selected)
    while pending:
        for child in children.get(pending.pop(), ()):
            if child not in selected:
                selected.add(child)
                pending.append(child)
    return (len(selected), sum(infos[p][1] for p in selected),
            sum(infos[p][2] for p in selected) * PAGE_MIB)


def snapshot(root=None):
    cpu_lines = Path("/proc/stat").read_text().splitlines()
    cpu = list(map(int, cpu_lines[0].split()[1:9]))
    mem = {line.split(":")[0]: int(line.split()[1])
           for line in Path("/proc/meminfo").read_text().splitlines()
           if line.startswith(("MemTotal:", "MemAvailable:"))}
    jobs = read(JOBS)
    gpu = {k: int(v) for k, v in re.findall(
        r"^(retired_total|fault) (\d+)$", jobs, re.M)}
    for eng, submit, done, pending in re.findall(
            r"^(compute|geometry|fragment) submitted (\d+) done (\d+) pending (\d+)$",
            jobs, re.M):
        gpu[eng] = dict(submitted=int(submit), done=int(done), pending=int(pending))
    freq = read(FREQ).strip()
    procs, ticks, rss = process_family(root) if root is not None else (0, 0, 0)
    return dict(cpu_ticks=sum(cpu), idle_ticks=cpu[3] + cpu[4],
                cpu_count=sum(bool(re.match(r"cpu\d+ ", l)) for l in cpu_lines),
                ram_used_mib=(mem["MemTotal"] - mem["MemAvailable"]) / 1024,
                ram_available_mib=mem["MemAvailable"] / 1024,
                process_count=procs, process_ticks=ticks, rss_sum_mib=round(rss, 3),
                gpu_freq_hz=int(freq) if freq.isdecimal() else None,
                gpu_jobs=gpu or None, gpu_util_pct=None,
                vxd_irq=vxd_irq(), backlights=backlight_devices())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="new JSONL path; never overwritten")
    parser.add_argument("command", nargs=argparse.REMAINDER, help="-- command [args...]")
    args = parser.parse_args()
    cmd = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not cmd:
        parser.error("a command is required")

    with args.log.open("x", buffering=1) as stream:
        def emit(event, **row):
            row.update(event=event, utc=datetime.now(timezone.utc).isoformat())
            stream.write(json.dumps(row, separators=(",", ":")) + "\n")

        prev = snapshot()
        emit("baseline", **prev)
        start = time.monotonic()
        with subprocess.Popen(cmd, start_new_session=True) as proc:
            def forward(signum, _frame):
                try:
                    os.killpg(proc.pid, signum)
                except ProcessLookupError:
                    pass
            for sig in (signal.SIGINT, signal.SIGTERM):
                signal.signal(sig, forward)
            finished = threading.Event()

            def wait_for_exit():
                # Keep the command waitable so its final /proc counters survive.
                os.waitid(os.P_PID, proc.pid, os.WEXITED | os.WNOWAIT)
                finished.set()

            threading.Thread(target=wait_for_exit, daemon=True).start()
            last = start
            deadline = start + 1
            prior_self = time.process_time()
            while True:
                done = finished.wait(max(0, deadline - time.monotonic()))
                now = time.monotonic()
                elapsed, interval = now - start, now - last
                cur = snapshot(proc.pid)
                total = cur["cpu_ticks"] - prev["cpu_ticks"]
                idle = cur["idle_ticks"] - prev["idle_ticks"]
                ticks = cur["process_ticks"] - prev["process_ticks"]
                cores = ticks / (interval * HZ) if interval > 0 and ticks >= 0 else None
                current_self = time.process_time()
                emit("end_sample" if done else "sample", elapsed_s=round(elapsed, 6),
                     interval_s=round(interval, 6),
                     host_cpu_pct=round(100 * (total - idle) / total, 3) if total else None,
                     process_cpu_cores=round(cores, 4) if cores is not None else None,
                     process_cpu_pct_machine=round(cores * 100 / cur["cpu_count"], 3)
                     if cores is not None and cur["cpu_count"] else None,
                     sampler_cpu_ms=round((current_self - prior_self) * 1000, 3), **cur)
                prev, last, prior_self = cur, now, current_self
                if done:
                    break
                deadline = start + int(time.monotonic() - start) + 1
            code = proc.wait()
            usage = resource.getrusage(resource.RUSAGE_CHILDREN)
            emit("result", elapsed_s=round(elapsed, 6), exit_code=code,
                 child_user_s=usage.ru_utime, child_system_s=usage.ru_stime,
                 max_child_rss_kib=usage.ru_maxrss)
    return 128 - code if code < 0 else code


if __name__ == "__main__":
    sys.exit(main())
