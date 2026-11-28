#!/usr/bin/env python3
"""Collect CDP evidence for one fresh copy of player.html on a loopback endpoint."""

import argparse
import json
import math
import os
import sys
import time
from pathlib import Path
from urllib.parse import urlsplit, urlunsplit
from urllib.request import HTTPRedirectHandler, ProxyHandler, build_opener


def stamp():
    return {"collectorWallNs": time.time_ns(), "collectorMonotonicNs": time.monotonic_ns()}


def save(path, value):
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, ensure_ascii=True, allow_nan=False) + "\n")
    os.replace(temporary, path)


def loopback_url(url, scheme):
    parsed = urlsplit(url)
    if (parsed.scheme != scheme or parsed.hostname not in {"localhost", "127.0.0.1", "::1"}
            or parsed.username is not None or parsed.password is not None
            or parsed.query or parsed.fragment):
        raise ValueError(f"Expected a loopback-only {scheme} URL without credentials, query or fragment")
    # Use numeric endpoints even when the caller supplies localhost.
    host = "[::1]" if parsed.hostname == "::1" else "127.0.0.1"
    authority = f"{host}:{parsed.port}" if parsed.port is not None else host
    return parsed, authority


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def discover(args):
    endpoint, authority = loopback_url(args.endpoint, "http")
    if endpoint.path not in {"", "/"}:
        raise ValueError("The endpoint must be the origin of the forwarded CDP port")
    http = build_opener(ProxyHandler({}), NoRedirect())
    with http.open(f"http://{authority}/json/list", timeout=10) as response:
        targets = json.load(response)
    field, value = ("id", args.target_id) if args.target_id else ("url", args.target_url)
    matches = [t for t in targets if t.get("type") == "page" and t.get(field) == value]
    if len(matches) != 1:
        raise ValueError(f"Expected exactly one matching page target, found {len(matches)}")
    target = matches[0]
    ws, _ = loopback_url(target["webSocketDebuggerUrl"], "ws")
    if ws.path != f"/devtools/page/{target['id']}":
        raise ValueError("Advertised WebSocket path does not identify the selected page")
    return target, urlunsplit(("ws", authority, ws.path, "", ""))


class ProtocolError(RuntimeError):
    pass


class Collector:
    def __init__(self, ws, log, target_id, timeout_error):
        self.ws = ws
        self.log = log
        self.target_id = target_id
        self.timeout_error = timeout_error
        self.sequence = 0

    def record(self, direction, message):
        row = {**stamp(), "targetId": self.target_id, "direction": direction, "message": message}
        if isinstance(message, dict):
            row["sessionId"] = message.get("sessionId")
            params = message.get("params", {})
            if isinstance(params, dict):
                if "playerId" in params:
                    row["playerId"] = params["playerId"]
                if "players" in params:
                    row["players"] = params["players"]
        self.log.write(json.dumps(row, ensure_ascii=True) + "\n")
        self.log.flush()

    def receive(self, seconds):
        self.ws.settimeout(seconds)
        try:
            frame = self.ws.recv()
        except self.timeout_error:
            return None
        if not frame:
            raise ConnectionError("CDP WebSocket closed")
        try:
            message = json.loads(frame)
        except (ValueError, UnicodeError):
            self.record("malformed", frame if isinstance(frame, str) else repr(frame))
            raise
        self.record("received", message)
        if not isinstance(message, dict):
            raise ValueError("Unexpected non-object CDP message")
        return message

    def call(self, method, params=None, timeout=10):
        self.sequence += 1
        command = {"id": self.sequence, "method": method, "params": params or {}}
        deadline = time.monotonic() + timeout
        self.ws.settimeout(timeout)
        self.record("sent", command)
        self.ws.send(json.dumps(command))
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError(f"Timed out waiting for {method} (request {command['id']})")
            message = self.receive(remaining)
            if message is None or message.get("id") != command["id"]:
                continue
            if "error" in message:
                raise ProtocolError(f"{method} failed: {message['error']}")
            return message["result"]

    def evaluate(self, expression, timeout=10):
        result = self.call("Runtime.evaluate", {
            "expression": expression, "awaitPromise": True, "returnByValue": True,
            "userGesture": True, "timeout": math.ceil(timeout * 1000)
        }, timeout)
        if "exceptionDetails" in result:
            details = result["exceptionDetails"]
            text = details.get("exception", {}).get("description") or details.get("text")
            raise ProtocolError(f"Runtime.evaluate exception: {text}")
        return result["result"]["value"]

    def await_ack(self, directory, number, timeout):
        ack = directory / f"capture-{number}.ack"
        deadline = time.monotonic() + timeout
        while not ack.is_file():
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError(f"Timed out waiting for {ack.name}")
            self.receive(min(0.25, remaining))


PREFLIGHT = """(() => {
  const m = window.measurement, v = document.getElementById('film');
  return {url: location.href, visibility: document.visibilityState, focused: document.hasFocus(),
    ready: typeof m?.run === 'function' && typeof m?.seekEvidence === 'function'
      && m.report?.phase === 'ready' && !!v && !v.currentSrc && !v.hasAttribute('src'),
    pageWallMs: Date.now(), pageMonotonicMs: performance.now()};
})()"""


def run(args, directory, summary, log):
    import websocket  # The pip distribution is websocket-client.

    target, url = discover(args)
    save(directory / "target.json", {"selectedTarget": target, "connectedUrl": url, **stamp()})
    summary["targetId"] = target["id"]
    ws = websocket.create_connection(url, timeout=10, suppress_origin=True,
                                     http_no_proxy=["127.0.0.1", "::1", "[::1]", "localhost"],
                                     redirect_limit=0)
    cdp = Collector(ws, log, target["id"], websocket.WebSocketTimeoutException)
    measuring = False
    try:
        cdp.call("Media.enable")
        cdp.call("Runtime.enable")
        try:
            cdp.call("Page.bringToFront")
        except ProtocolError as exc:
            summary["warnings"].append(str(exc))
        before = cdp.evaluate(PREFLIGHT)
        save(directory / "preflight.json", before)
        if (before["url"] != target["url"] or not before["ready"]
                or before["visibility"] != "visible" or not before["focused"]):
            raise ValueError("Page must match the selected URL and be fresh, visible and focused")
        measuring = True
        report = cdp.evaluate(f"measurement.run({json.dumps(args.codec)})", args.timeout)
        save(directory / "report.json", report)
        measuring = False
        if (not isinstance(report, dict) or report.get("codec") != args.codec
                or report.get("failure") or report.get("phase") != "complete"
                or not report.get("marks") or report["marks"][-1].get("phase") != "complete"):
            raise ValueError("Measurement did not complete successfully; see report.json")
        if args.skip_capture:
            return
        for number, seconds in enumerate((2.5, 6.5), 1):
            if (directory / f"capture-{number}.ack").exists():
                raise ValueError(f"Capture {number} was acknowledged before its seek")
            sample = cdp.evaluate(f"measurement.seekEvidence({seconds})")
            if (sample.get("paused") is not True or sample.get("visibility") != "visible"
                    or sample.get("seeking") is not False
                    or not math.isfinite(sample["framePts"]) or abs(sample["framePts"] - seconds) > 0.1):
                save(directory / f"capture-{number}.invalid.json", sample)
                raise ValueError(f"Unexpected capture-{number} frame or page state")
            save(directory / f"capture-{number}.ready.json", {
                "stage": f"capture-{number}", "state": "ready", "requestedSeconds": seconds,
                "requestId": cdp.sequence, "targetId": target["id"], "codec": args.codec,
                "sample": sample, **stamp(),
            })
            print(f"Capture {number} ready at {seconds}s", flush=True)
            cdp.await_ack(directory, number, args.capture_timeout)
            summary["captureAcknowledgments"].append({"stage": number, **stamp()})
    except BaseException:
        if measuring:
            try:
                save(directory / "report.partial.json", cdp.evaluate("measurement.report", 3))
            except Exception as exc:
                summary["warnings"].append(f"Reading partial report: {exc}")
        raise
    finally:
        try:
            ws.close(timeout=1)
        except Exception as exc:
            summary["warnings"].append(f"Closing socket: {exc}")


def positive(value):
    number = float(value)
    if not math.isfinite(number) or number <= 0:
        raise argparse.ArgumentTypeError("Expected a positive finite number")
    return number


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--endpoint", required=True)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--target-url")
    group.add_argument("--target-id")
    parser.add_argument("--codec", choices=("h264", "h265"), required=True)
    parser.add_argument("--output-dir", required=True, type=Path)
    parser.add_argument("--timeout", type=positive, default=150)
    parser.add_argument("--capture-timeout", type=positive, default=60)
    parser.add_argument("--skip-capture", action="store_true", help="Diagnostic run without display capture")
    args = parser.parse_args()
    if args.timeout < 150:
        parser.error("Use at least 150 seconds for the timed harness evaluation")
    try:
        args.output_dir.mkdir(parents=True, exist_ok=False)
    except OSError as exc:
        parser.exit(2, f"Need a new output directory: {exc}\n")
    summary = {"codec": args.codec, "start": stamp(), "status": "failed", "warnings": [],
               "captureMode": "skipped" if args.skip_capture else "external-ack",
               "captureAcknowledgments": []}
    try:
        with (args.output_dir / "protocol.jsonl").open("x", encoding="utf-8") as log:
            run(args, args.output_dir, summary, log)
        summary["status"] = "complete"
    except (Exception, KeyboardInterrupt) as exc:
        summary["error"] = {"type": type(exc).__name__, "message": str(exc)}
    finally:
        summary["end"] = stamp()
        save(args.output_dir / "summary.json", summary)
    print(f"Collection {summary['status']}; see {args.output_dir / 'summary.json'}", flush=True)
    return int(summary["status"] != "complete")


if __name__ == "__main__":
    sys.exit(main())

