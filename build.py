"""Builds dist/Echo2019Arena.exe from finished file sets (<type>/<name>):   build.py <version> <arena set> [<bodies add-on>]
  build.py <version> --data <zip>     the same with the game data of an earlier release, unchanged

trails/b.cmd, lobbies/b.cmd and setup/b.cmd come first.

The sets themselves are not in this repository: they hold game data. No sponsor logos go into the release."""
import glob, hashlib, importlib.util, json, shutil, struct, sys, zipfile
from pathlib import Path
import zstandard
HERE = Path(__file__).resolve().parent
LOGOS = 0x3b9c6ca2d4023898                       # VR League, ESL and Oculus, all in one texture's transparency
INFO, BIG = '4a4c32c49300b8a0', 'ae49fad43254367a'
EMBED = sorted(glob.glob(r'E:\echo-arcade\build\python-3.12.*-embed-amd64.zip'))[-1]
FRAME = 512 << 10
# EchoCombat's own files put these back to stock; a second copy for EchoLobbies.dll to serve (plugins/)
KEEP = [(0x21a09c2016d8f3e6, 0x3f9915d3001dc28e), (0x73d312a620da3824, 0xe53a35d2892e5d89)]


def read(folder): return {(int(p.parent.name, 16), int(p.name, 16)): p.read_bytes() for p in sorted(Path(folder).glob('*/*')) if p.is_file() and len(p.parent.name) == 16 == len(p.name)}


def no_logos(files):
    key = int(INFO, 16), LOGOS
    d = bytearray(files[key]); dds = d.find(b'DDS ')
    chunks = [c for c in struct.unpack_from('<8Q', d, 64) if c != 2**64 - 1]
    assert struct.unpack_from('<I', d, dds + 128)[0] == 78 and chunks      # BC3: all-zero blocks are fully transparent
    d[dds + 148:] = bytes(len(d) - dds - 148); files[key] = bytes(d)
    for c in chunks: files[int(BIG, 16), c] = bytes(len(files[int(BIG, 16), c]))
    assert [k for k, v in files.items() if any(struct.pack('<Q', c) in v for c in chunks)] == [key]   # nothing else shows them


def layer(name, files, out):
    groups, size = [[]], 0
    for k in files:
        if groups[-1] and size + len(files[k]) > FRAME: groups.append([]); size = 0
        groups[-1].append(k); size += len(files[k])
    pkg, frames, rows = bytearray(), [], []
    for g in groups:
        raw = b''.join(files[k] for k in g); packed = zstandard.ZstdCompressor(level=12).compress(raw); at = 0
        for k in g: rows.append((f'{k[0]:016x}', f'{k[1]:016x}', len(frames), at, len(files[k]))); at += len(files[k])
        frames.append((len(pkg), len(packed), len(raw))); pkg += packed
    out.writestr(f'data/{name}.pkg', bytes(pkg), zipfile.ZIP_STORED)
    out.writestr(f'data/{name}.json', json.dumps({'sha256': hashlib.sha256(pkg).hexdigest(), 'frames': frames, 'rows': rows}))
    print(name, len(files), 'files', len(pkg) >> 20, 'MB')


def program(payload):      # the window, the zip, its length and a mark (setup/setup.cs reads it from the end)
    out = HERE / 'dist/Echo2019Arena.exe'
    with open(out, 'wb') as f, open(payload, 'rb') as z:
        f.write((HERE / 'setup/setup.exe').read_bytes()); shutil.copyfileobj(z, f, 1 << 24)
        f.write(struct.pack('<Q', payload.stat().st_size) + b'ECHOARN1')
    payload.unlink(); print(out, out.stat().st_size >> 20, 'MB', hashlib.sha256(out.read_bytes()).hexdigest())


if __name__ == '__main__' and sys.argv[2] == '--data':
    new = {'install.py': HERE / 'install.py', 'filelist.py': HERE / 'filelist.py', 'README.md': HERE / 'README.md', 'plugins/EchoLobbies.dll': HERE / 'lobbies/EchoLobbies.dll'}
    with zipfile.ZipFile(sys.argv[3]) as old, zipfile.ZipFile(HERE / 'dist/payload.zip', 'w', zipfile.ZIP_DEFLATED) as z:
        for i in old.infolist():
            if i.filename.endswith('.bat'): continue
            z.writestr(i.filename, new[i.filename].read_bytes() if i.filename in new else sys.argv[1] if i.filename == 'VERSION' else old.read(i), i.compress_type)
        if 'filelist.py' not in old.namelist(): z.write(new['filelist.py'], 'filelist.py')
    program(HERE / 'dist/payload.zip')
elif __name__ == '__main__':
    version, arena = sys.argv[1], read(sys.argv[2]); no_logos(arena)
    table = '# type name ours when\n'
    for t, n in KEEP:
        a = int.from_bytes(hashlib.blake2b(struct.pack('<QQ', t, n) + b'echolobbies', digest_size=8).digest(), 'little')
        arena[t, a] = arena[t, n]; table += f'{t:016x} {n:016x} {a:016x} always\n'
    (HERE / 'dist').mkdir(exist_ok=True)
    with zipfile.ZipFile(HERE / 'dist/payload.zip', 'w', zipfile.ZIP_DEFLATED) as z:
        layer('arena', arena, z)
        if len(sys.argv) > 3: layer('bodies', read(sys.argv[3]), z)
        for f in ('install.py', 'filelist.py', 'README.md'): z.write(HERE / f, f)
        z.write(HERE / 'minhook/LICENSE.txt', 'plugins/MinHook-LICENSE.txt'); z.writestr('VERSION', version)
        z.write(HERE / 'trails/EchoTrails.dll', 'plugins/EchoTrails.dll'); z.write(HERE / 'lobbies/EchoLobbies.dll', 'plugins/EchoLobbies.dll')
        z.writestr('plugins/EchoLobbies.txt', table)
        with zipfile.ZipFile(EMBED) as e:
            for i in e.infolist():
                d = e.read(i); z.writestr('python/' + i.filename, d.replace(b'#import site', b'import site') + b'\nLib/site-packages\n' if i.filename.endswith('._pth') else d)
        lib = Path(importlib.util.find_spec('zstandard').origin).parent
        for f in lib.rglob('*'):
            if f.is_file() and '__pycache__' not in f.parts: z.write(f, f'python/Lib/site-packages/zstandard/{f.relative_to(lib).as_posix()}')
    program(HERE / 'dist/payload.zip')
