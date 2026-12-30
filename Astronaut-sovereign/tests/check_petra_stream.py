#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a PETRA event stream from stdin with a real JSON parser.

Also useful on a serial capture: other log lines are ignored.
"""
import json
import sys

PREFIX = "@PETRA "


def check(lines):
    seq = None
    open_id, chunks, size, answers = None, 0, 0, {}
    boot_id, uptime = None, 0
    for raw in lines:
        if not raw.startswith(PREFIX):
            continue
        event = json.loads(raw[len(PREFIX):])
        kind = event["event"]
        if kind == "boot":
            seq, open_id, uptime = None, None, 0
            assert event["boot_id"] != boot_id, "boot_id did not change after a restart"
        assert seq is None or event["seq"] == seq + 1, f"event lost before {event}"
        seq = event["seq"]
        assert event["uptime_ms"] >= uptime, f"time runs backwards: {event}"
        uptime = event["uptime_ms"]
        if "boot_id" in event:
            assert boot_id is None or kind == "boot" or event["boot_id"] == boot_id, f"unnoticed restart: {event}"
            boot_id = event["boot_id"]
        if kind == "ack":
            assert open_id is None, f"two open requests: {event}"
            open_id, chunks, size = event["id"], 0, 0
            answers[open_id] = ""
        elif kind == "chunk":
            assert event["id"] == open_id and event["index"] == chunks, f"unexpected chunk: {event}"
            chunks += 1
            size += len(event["text"].encode("utf-8"))
            answers[open_id] += event["text"]
        elif kind == "done":
            assert (event["id"], event["chunks"], event["bytes"]) == (open_id, chunks, size), f"incomplete: {event}"
            open_id = None
        elif kind == "session_reset":
            assert event["id"] == open_id and event["session"] != event["previous"], f"bad reset: {event}"
            open_id = None
        elif kind == "error" and event["accepted"]:
            assert event["id"] == open_id, f"error for another request: {event}"
            open_id = None
        elif kind == "ready":
            assert open_id is None, "ready during a request"
    return answers


if __name__ == "__main__":
    sys.stdin.reconfigure(encoding="utf-8", newline="\n")
    found = check(line.rstrip("\r\n") for line in sys.stdin)
    print(f"PETRA stream valid, {len(found)} accepted request(s)")
