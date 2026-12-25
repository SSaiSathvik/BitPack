"""Integration tests and reproducible size measurements. Python 3.9+."""
import os
import random
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

base = Path(__file__).resolve().parent
exe = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else base / ('bitpack.exe' if os.name=='nt' else 'bitpack')
rng = random.Random(2027)
cases = {
    'empty': b'', 'one': b'x', 'single symbol': b'A'*32768,
    'runs': (b'A'*50+b'B'*50)*1000, 'all bytes': bytes(range(256))*128,
    'main.c': (base/'src/main.c').read_bytes(),
    'UTF-8': ('హలో, ప్రపంచం! Hello, world!\n'*400).encode(),
    'random 1 MiB': rng.randbytes(1048576),
    'mixed': b'A'*32768+rng.randbytes(32768)+b'AB'*16384,
    'short block': b'abc'*10922+b'x', 'over boundary': b'abc'*10923,
}
for i in range(40):
    k = rng.randint(1,256)
    cases[f'generated {i}'] = bytes(rng.choices(range(k), k=rng.randrange(1,90000)))

def call(*args, fail=False):
    p = subprocess.run([exe,*args], capture_output=True,timeout=20)
    if p.returncode != int(fail) or b'runtime error:' in p.stderr or b'Sanitizer' in p.stderr:
        raise RuntimeError((args,p.returncode,p.stderr))
    return p.stdout

with tempfile.TemporaryDirectory() as folder:
    src, arc, dst = [Path(folder)/s for s in ('input file','test.bpk','restored')]
    print('Sample | Input bytes | Archive bytes | Savings')
    print('---|---:|---:|---:')
    modes = set()
    for name, data in cases.items():
        src.write_bytes(data)
        call('compress',src,arc)
        raw = arc.read_bytes()
        assert int.from_bytes(raw[-4:], 'little') == zlib.crc32(data)
        if data:
            modes.add(raw[6])
        call('test',arc)
        call('decompress',arc,dst)
        assert dst.read_bytes()==data, name
        if not name.startswith('generated'):
            saving = f'{100*(1-len(raw)/len(data)):.3f}%' if data else 'n/a'
            print(f'{name} | {len(data)} | {len(raw)} | {saving}')
        dst.unlink()
        arc.unlink()
    assert modes == {0,1,2}
    src.write_bytes(b'ABBA'*60+b'A')
    call('compress',src,arc)
    raw = arc.read_bytes()
    assert raw[6]==1
    call('compress',src,arc,fail=True)
    call('decompress',arc,src,fail=True)
    assert arc.read_bytes()==raw and src.read_bytes()==b'ABBA'*60+b'A'
    bad = [raw[:i] for i in range(len(raw))]+[raw+b'junk']
    bad += [raw[:i]+bytes([raw[i]^1])+raw[i+1:] for i in range(len(raw))]
    bad += [b'BPK1\x05\x00\x02'+bytes([x,65])+raw[-6:] for x in (0,6)]
    for data in bad:
        arc.write_bytes(data)
        call('decompress',arc,dst,fail=True)
        assert not dst.exists()
    print(f'\nPassed {len(cases)} byte-for-byte round trips, {len(bad)} malformed inputs and 2 overwrite checks.')
