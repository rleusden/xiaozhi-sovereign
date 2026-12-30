#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Ask questions through the PETRA interface (needs python3-serial).

Usage: petra_ask.py <serial port> "question" ["next question" ...]
Use --reset between questions to start a new agent session.
"""
import json
import sys
import time

import serial

PREFIX = b"@PETRA "


class Petra:
    def __init__(self, port):
        self.port = serial.Serial(port, 115200, timeout=1)

    def send(self, **request):
        line = PREFIX + json.dumps(request, ensure_ascii=False).encode("utf-8") + b"\n"
        self.port.write(line)

    def events(self, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            line = self.port.readline()
            if line.startswith(PREFIX):
                yield json.loads(line[len(PREFIX):].decode("utf-8"))
        raise TimeoutError("no answer from the device")

    def wait_ready(self):
        self.send(op="status", id="start")
        for event in self.events(120):
            if event["event"] == "ready" or (event["event"] == "status" and event["ready"]):
                return

    def reset(self, request_id):
        self.send(op="reset_session", id=request_id)
        for event in self.events(20):
            if event.get("id") == request_id and event["event"] == "session_reset":
                return event["session"]
            if event.get("id") == request_id and event["event"] == "error":
                raise RuntimeError(event["code"])

    def ask(self, request_id, text):
        answer = ""
        self.send(op="ask", id=request_id, text=text)
        for event in self.events(200):
            if event.get("id") != request_id:
                continue
            if event["event"] == "chunk":
                answer += event["text"]
            elif event["event"] == "done":
                if len(answer.encode("utf-8")) != event["bytes"]:
                    raise RuntimeError("part of the answer was lost")
                return answer, event["session"]
            elif event["event"] == "error":
                raise RuntimeError(event["code"])


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    petra = Petra(sys.argv[1])
    session = None
    for number, question in enumerate(sys.argv[2:], 1):
        petra.wait_ready()
        if question == "--reset":
            session = petra.reset(f"r{number}")
            print(f"[new session {session}]\n")
            continue
        answer, now = petra.ask(f"q{number}", question)
        if session not in (None, now):
            print("[new agent session: earlier context is gone]")
        session = now
        print(f"> {question}\n{answer}\n")


if __name__ == "__main__":
    main()
