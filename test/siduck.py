"""Run with python3 test/siduck.py build/furnace."""
import hashlib
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def tune(ntsc=False):
    code = bytearray()

    def write(addr, value):
        code.extend(struct.pack("<BBBH", 0xA9, value, 0x8D, addr))

    write(0xD418, 15)
    for channel, pitch in enumerate((440, 220, 110)):
        base = 0xD400 + 7 * channel
        freq = round(pitch * 2**24 / (1022727 if ntsc else 985248))
        for offset, value in enumerate((freq & 255, freq >> 8, 0, 8, 0, 0x12, 0xF3)):
            write(base + offset, value)
        write(base + 4, 0x41)
    code.append(0x60)
    play = 0x1000 + len(code)
    code.extend(bytes.fromhex("EE 00 20 AD 00 20 C9 10 D0 0A"))
    write(0xD403, 4)
    write(0xD40B, 0x40)
    code.append(0x60)
    header = struct.pack(">4s7HI32s32s32sH4x", b"PSID", 2, 124, 0x1000,
                         0x1000, play, 1, 1, 0, b"SIDuck test", b"Test", b"", 8 if ntsc else 4)
    return header + code


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    src = root / "input.sid"
    out = root / "rows.txt"
    data = tune()
    src.write_bytes(data)
    docs = root / "DOCUMENTS"
    docs.mkdir()
    (docs / "Songlengths.md5").write_text(
        "[Database]\n" + hashlib.md5(data).hexdigest() + "=0:02\n")
    cmd = [sys.argv[1], "-noreport", "-txtout", str(out), str(src)]
    subprocess.run(cmd, check=True, timeout=30, stdout=subprocess.DEVNULL)
    text = out.read_text()
    rows = text.split("----- ORDER 00\n")[1].splitlines()
    assert "SIDuck" in text and "137 rows" in text
    rate = float(re.search(r"- tick rate: ([\d.]+)", text)[1])
    assert abs(rate * 60 / 32 - 128) < 0.01, rate
    assert "- speeds: 1\n" in text and "- pattern length: 128\n" in text
    assert re.search(r"\|A-4 .*\|A-3 .*\|A-2 ", rows[0]), rows[0]
    assert "3800" in rows[0]
    assert any("3400" in row and "|OFF" in row for row in rows[18:25])
    second = text.split("----- ORDER 01\n")[1].splitlines()
    assert "FF00" in second[8] and text.count("FF00") == 1
    assert src.read_bytes() == data
    out.unlink()
    # One exact 4/4 bar, with the stop on its last row.
    data = tune(ntsc=True)
    src.write_bytes(data)
    (docs / "Songlengths.md5").write_text(
        "[Database]\n" + hashlib.md5(data).hexdigest() + "=0:01.875\n")
    subprocess.run(cmd, check=True, timeout=30, stdout=subprocess.DEVNULL)
    text = out.read_text()
    assert "128 rows" in text and "60 Hz source" in text
    rows = text.split("----- ORDER 00\n")[1].splitlines()
    assert "FF00" in rows[127] and "----- ORDER 01" not in text
    assert any("3400" in row and "|OFF" in row for row in rows[14:21])
    out.unlink()
    src.write_bytes(data[:40])
    bad = subprocess.run(cmd, timeout=10, capture_output=True)
    assert bad.returncode > 0 and not out.exists()
    print("SIDuck: pitch, pulse, release, duration, input integrity and invalid header OK")
