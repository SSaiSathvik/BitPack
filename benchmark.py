"""Measure end-to-end CLI throughput using deterministic synthetic files."""
import filecmp
import platform
import random
import statistics
import subprocess
import tempfile
import time
from pathlib import Path
import sys

MIB = 1024 ** 2
SIZE = 16
RUNS = 5


def main():
    exe = Path(sys.argv[1] if len(sys.argv) > 1 else "bitpack").resolve()
    print(f"{platform.system()} {platform.machine()}, Python {platform.python_version()}")
    print("Input | Archive bytes | Savings | Compress MiB/s | Restore MiB/s")
    print("---|---:|---:|---:|---:")
    with tempfile.TemporaryDirectory() as tmp:
        source, archive, restored = [Path(tmp) / n for n in ("input", "archive", "output")]
        for name in ["Uniform random", "64 symbols", "Long runs", "Single symbol"]:
            rng = random.Random(42)
            with source.open("wb") as f:
                for _ in range(SIZE):
                    if name == "Single symbol":
                        chunk = b"A" * MIB
                    elif name == "Long runs":
                        chunk = (b"A" * 128 + b"B" * 128) * (MIB // 256)
                    else:
                        chunk = rng.randbytes(MIB)
                        if name == "64 symbols":
                            chunk = chunk.translate(bytes(i % 64 for i in range(256)))
                    f.write(chunk)
            timings = [[], []]
            for i in range(RUNS + 1):
                for j, args in enumerate([("compress", source, archive),
                                          ("decompress", archive, restored)]):
                    start = time.perf_counter()
                    subprocess.run([exe, *args], check=True, stdout=subprocess.DEVNULL)
                    elapsed = time.perf_counter() - start
                    if i:
                        timings[j].append(SIZE / elapsed)
                filecmp.clear_cache()
                if not filecmp.cmp(source, restored, shallow=False):
                    raise RuntimeError("Round trip failed")
                size = archive.stat().st_size
                archive.unlink()
                restored.unlink()
            write, read = map(statistics.median, timings)
            print(f"{name} | {size:,} | {100*(1-size/(MIB*SIZE)):.3f}% | {write:.2f} | {read:.2f}")


if __name__ == "__main__":
    main()
