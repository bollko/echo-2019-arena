"""Puts the 2019 arena into Echo VR, or takes it out again.

  install.py [game folder] [--bodies]    install (or update); --bodies adds the optional 2019 character bodies
  install.py [game folder] --remove      put the game's files back

One package file is added next to the game's own, and the game's list of files (the manifest) points at it. The list
from before is kept beside it. Nothing the game shipped with is changed.
"""
import hashlib, json, os, shutil, struct, subprocess, sys
from pathlib import Path
import zstandard

HERE = Path(__file__).resolve().parent
NAME = '48037dc70b0ecab2'
DATA = Path('_data/5932408047/rad15/win10')
STOCK_PACKAGES = 3
ARENA = 0x576ed3f8428ebc4b


PLUGINS = ('EchoLobbies.dll', 'EchoLobbies.txt', 'EchoTrails.dll')
# those files as 1.0.0 and 1.1.0 shipped them, for people to copy by hand: ours to replace and to delete
EARLIER = {'3d62465777194497ca260137c9a1aa8fbc37d1adb9a6393eca2ab92818b5fb90', 'c9114dd5c338fa42d5b5e6680db9abc0221a13f39cc86b3eb4ef958af3fe9b87', 'ff76320d5d0427fd6704de2e4dc8679ac1da18e846013283b1f8aa464ebe9d1c',
           '3117f25a4453ab39e68aafcb63f930bb2d081f5d1ebe6a79f7f03adc99eb9154', 'd539536b26e5c2db0cc0378d49af518ad18abdc8f6b3310d20b889ecc2794c24'}


def stop(text): sys.exit(f'\n{text}\nNothing was changed.')


def step(percent, text): print(f'@{percent} {text}', flush=True)      # the installer window shows these


class Manifest:
    """Header, rows (32 bytes: type, name, frame, offset, size, -), infos (40 bytes), frames (16 bytes: package, offset, packed, size)."""
    def __init__(self, path):
        d = Path(path).read_bytes()
        if d[:4] != b'ZSTD': stop('The game\'s file list has an unknown format.')
        raw = zstandard.ZstdDecompressor().decompress(d[24:], struct.unpack_from('<Q', d, 8)[0])
        n, i, f = (struct.unpack_from('<Q', raw, o + 0x20)[0] for o in (0x10, 0x50, 0x90))
        if n != i or 0xC0 + 72 * n + 16 * f != len(raw): stop('The game\'s file list has an unknown layout.')
        self.head = bytearray(raw[:0xC0])
        self.rows = [bytearray(raw[o:o + 32]) for o in range(0xC0, 0xC0 + 32 * n, 32)]
        self.infos = [raw[o:o + 40] for o in range(0xC0 + 32 * n, 0xC0 + 72 * n, 40)]
        self.frames = [struct.unpack_from('<4I', raw, o) for o in range(0xC0 + 72 * n, len(raw), 16)]
        self.packages = struct.unpack_from('<I', raw)[0]
        self.at = {struct.unpack_from('<QQ', r): k for k, r in enumerate(self.rows)}
        self.first = {}
        for k, r in enumerate(self.rows): self.first.setdefault(bytes(r[:8]), k)

    def add_layer(self, layer):
        base = len(self.frames)
        self.frames += [(self.packages, *f) for f in layer['frames']]
        for t, n, frame, offset, size in layer['rows']:
            key = int(t, 16), int(n, 16)
            if key not in self.at:
                like = self.first[struct.pack('<Q', key[0])]
                self.at[key] = len(self.rows)
                self.rows.append(bytearray(struct.pack('<QQ', *key) + bytes(12) + self.rows[like][28:]))
                self.infos.append(struct.pack('<QQ', *key) + self.infos[like][16:])
            struct.pack_into('<III', self.rows[self.at[key]], 16, base + frame, offset, size)
        self.packages += 1

    def save(self, path):
        # An end record per package, then a zero record: evr-runtime leaves EchoCombat and event lobbies off without them.
        ends = [0] * self.packages
        for p, offset, packed, size in self.frames:
            if size: ends[p] = max(ends[p], offset + packed)
        frames = self.frames + [(p, e, 0, 0) for p, e in enumerate(ends)] + [(0, 0, 0, 0)]
        struct.pack_into('<I', self.head, 0, self.packages)
        for o, count, size in ((0x10, len(self.rows), 32), (0x50, len(self.infos), 40), (0x90, len(frames), 16)):
            struct.pack_into('<Q', self.head, o, count * size)
            struct.pack_into('<QQ', self.head, o + 0x20, count, count)
        raw = b''.join([bytes(self.head), *map(bytes, self.rows), *self.infos, *(struct.pack('<4I', *f) for f in frames)])
        packed = zstandard.ZstdCompressor(level=9).compress(raw)
        tmp = Path(str(path) + '.tmp')
        tmp.write_bytes(struct.pack('<4sIQQ', b'ZSTD', 16, len(raw), len(packed)) + packed)
        os.replace(tmp, path)


def find_game(given):
    tries = [given] if given else []
    if not given:
        try:   # the Echo VR launcher's own list of installs
            d = json.loads((Path(os.environ['LOCALAPPDATA']) / 'EchoVR_Launcher' / 'launcher.json').read_text('utf-8'))
            tries = [v['root'] for v in sorted(d['versions'], key=lambda v: v['id'] != d.get('selected'))]
        except (OSError, KeyError, ValueError, TypeError): pass
    for t in tries:
        for g in (Path(t), Path(t) / 'ready-at-dawn-echo-arena', Path(t) / 'Software' / 'ready-at-dawn-echo-arena'):
            if (g / 'bin/win10/echovr.exe').is_file(): return g
    if given: stop(f'No Echo VR in {given}')
    return find_game(input('Drag your ready-at-dawn-echo-arena folder here and press Enter: ').strip().strip('"') or stop('No folder given.'))


def main():
    args = sys.argv[1:]
    game = find_game(next((a for a in args if not a.startswith('--')), None))
    live = game / DATA / 'manifests' / NAME
    base, note = Path(f'{live}.before-2019-arena'), Path(f'{live}.2019-arena')
    plugins, kept = game / 'bin/win10/plugins', game / 'bin/win10/2019-arena-backup'
    sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
    md5 = lambda p: hashlib.md5(p.read_bytes()).hexdigest()
    package = lambda n: game / DATA / 'packages' / f'{NAME}_{n}'
    print(f'Echo VR: {game}')
    if b'echovr.exe' in subprocess.run(['tasklist'], capture_output=True).stdout.lower(): stop('Close Echo VR first.')
    old = json.loads(note.read_text()) if note.exists() else None
    if old and old['md5'] != md5(live):
        stop('Another mod or an update changed the game\'s files after the 2019 arena went in.\nTake that mod out first (or use the launcher\'s "Repair game files" and delete ' + note.name + ').')
    if '--remove' in args:
        if not old: stop('The 2019 arena is not installed.')
        step(30, 'Putting the game back')
        shutil.copy2(base, live)
        note.unlink()
        for n in old['packages']: package(n).unlink(missing_ok=True)
        for f in PLUGINS:
            if (kept / f).exists(): shutil.copy2(kept / f, plugins / f)
            elif (plugins / f).exists() and ('folder' in old or sha(plugins / f) in EARLIER): (plugins / f).unlink()
        if old.get('folder') and not any(plugins.iterdir()): plugins.rmdir()
        shutil.rmtree(kept, ignore_errors=True)
        base.unlink()
        return print('\nThe 2019 arena is out; the game is as it was before.')
    layers = ['arena']
    if (HERE / 'data/bodies.json').exists() and '--bodies' in args: layers.append('bodies')
    if not old and Path(f'{live}.2019-summer-lobby').exists(): stop('The summer lobby is installed. Take it out first, install the arena, then install the lobby again.')
    step(5, 'Reading the game\'s file list')
    m = Manifest(base if old else live)
    if any(k[1] == ARENA and m.frames[struct.unpack_from('<I', m.rows[i], 16)[0]][0] >= STOCK_PACKAGES for k, i in m.at.items()):
        stop('Another mod already changes the arena. Take it out first.')
    first = m.packages
    if not old:
        for i in range(len(layers)):
            if package(first + i).exists(): stop(f'{package(first + i).name} already exists but the game does not use it. Move it away first.')
    step(20, 'Checking the files')
    todo = []
    for name in layers:
        layer = json.loads((HERE / f'data/{name}.json').read_text())
        file = HERE / f'data/{name}.pkg'
        if hashlib.sha256(file.read_bytes()).hexdigest() != layer['sha256']: stop(f'{file.name} is damaged: download the mod again.')
        todo.append((file, package(m.packages)))
        m.add_layer(layer)
    if shutil.disk_usage(game).free < 2 * sum(f.stat().st_size for f, _ in todo): stop('Not enough free disk space.')
    if not old: shutil.copy2(live, base)
    folder = old['folder'] if old and 'folder' in old else not plugins.exists()
    if not (old and 'folder' in old):                  # the first time this installer places the plugins itself
        shutil.rmtree(kept, ignore_errors=True)
        for f in PLUGINS:
            if (plugins / f).exists() and sha(plugins / f) not in EARLIER:
                kept.mkdir(exist_ok=True)
                shutil.copy2(plugins / f, kept / f)
    step(45, 'Copying files')
    for src, dst in todo: shutil.copyfile(src, dst)
    plugins.mkdir(exist_ok=True)
    table = plugins / 'EchoLobbies.txt'
    lines = [x for x in table.read_text().splitlines() if x.split()[-1:] != ['always'] and not x.startswith('#')] if table.exists() else []
    for f in PLUGINS: shutil.copyfile(HERE / 'plugins' / f, plugins / f)
    if lines: table.write_text(table.read_text().rstrip('\n') + '\n' + '\n'.join(lines) + '\n')
    step(75, 'Saving')
    m.save(live)
    note.write_text(json.dumps({'packages': [first + i for i in range(len(layers))], 'md5': md5(live), 'bodies': 'bodies' in layers, 'folder': folder}))
    for n in set(old['packages']) - set(range(first, first + len(layers))) if old else (): package(n).unlink(missing_ok=True)
    print(f'\nInstalled: {" and ".join(layers)}.')


if __name__ == '__main__':
    main()
