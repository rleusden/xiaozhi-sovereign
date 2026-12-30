#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Fail if a flashable image contains one of the given texts.

Usage: check_image.py <QIO image> <text>...
Flash stores 32 data bytes followed by 2 CRC bytes; these are removed first.
"""
import sys
from pathlib import Path

raw = Path(sys.argv[1]).read_bytes()
data = b"".join(raw[i:i + 32] for i in range(0, len(raw), 34))
if b"auth <uuid> <authkey>" not in data:
    sys.exit("Image check failed: known text not found, so this check cannot be trusted.")
found = [text for text in sys.argv[2:] if text.encode() in data]
if found:
    sys.exit(f"Build rejected: a disabled test interface is still in the image ({', '.join(found)}).")
