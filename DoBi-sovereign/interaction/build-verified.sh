#!/bin/sh
set -eu
cd "$(dirname "$0")"
idf.py reconfigure
grep -qx 'CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y' sdkconfig
idf.py build
elf=build/bootloader/bootloader.elf
riscv32-esp-elf-objdump -d "$elf" > build/bootloader/dobi-disassembly.txt
for hook in bootloader_before_init bootloader_after_init; do
    riscv32-esp-elf-nm "$elf" | grep -E " T ${hook}$"
    grep -E "[[:space:]](jal|jalr|call|c[.]jal)[[:space:]].*<${hook}>" build/bootloader/dobi-disassembly.txt ||
        { echo "Cannot confirm call to $hook. Inspect disassembly before flashing."; exit 1; }
done
idf.py merge-bin
python3 - <<'PY'
from pathlib import Path
boot = Path('build/bootloader/bootloader.bin').read_bytes()
merged = Path('build/merged-binary.bin').read_bytes()
if not boot or not merged.startswith(boot):
    raise SystemExit('STOP: expected bootloader at offset 0')
print('OK: both hook calls found, bootloader at offset 0')
PY
sha256sum build/merged-binary.bin
