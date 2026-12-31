"""Puts the 2019 arena into Echo VR, or takes it out again.

  install.py [game folder] [--bodies]    install (or update); --bodies adds the optional 2019 character bodies
  install.py [game folder] --remove      put the game's files back

One package file is added next to the game's own, and the game's list of files (the manifest) points at it. The list
from before is kept beside it. Nothing the game shipped with is changed.
"""
import hashlib, json, os, shutil, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from filelist import NAME, STOCK_PACKAGES, Manifest, delete, drop_packages, stop, without_tablet_copies, write

DATA = Path('_data/5932408047/rad15/win10')
ARENA = 0x576ed3f8428ebc4b
SIZES = 77694005, 199786686      # our packages up to 1.2.0, which did not note them
REPAIR = '!Tablet mod: open its installer and click Repair to get its extras back.'

PLUGINS = ('EchoLobbies.dll', 'EchoLobbies.txt', 'EchoTrails.dll')
# those files as 1.0.0 and 1.1.0 shipped them, for people to copy by hand: ours to replace and to delete
EARLIER = {'3d62465777194497ca260137c9a1aa8fbc37d1adb9a6393eca2ab92818b5fb90', 'c9114dd5c338fa42d5b5e6680db9abc0221a13f39cc86b3eb4ef958af3fe9b87', 'ff76320d5d0427fd6704de2e4dc8679ac1da18e846013283b1f8aa464ebe9d1c',
           '3117f25a4453ab39e68aafcb63f930bb2d081f5d1ebe6a79f7f03adc99eb9154', 'd539536b26e5c2db0cc0378d49af518ad18abdc8f6b3310d20b889ecc2794c24'}


def step(percent, text): print(f'@{percent} {text}', flush=True)      # the installer window shows these


def add_layer(m, layer):
    base = len(m.frames)
    m.frames += [(m.packages, *f) for f in layer['frames']]
    for t, n, frame, offset, size in layer['rows']: m.put((int(t, 16), int(n, 16)), base + frame, offset, size)
    m.packages += 1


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
    if Path(f'{live}.2019-summer-lobby').exists() and (not old or old['md5'] != md5(live)):
        stop('The summer lobby is installed. Take it out first, ' + ('then the arena.' if '--remove' in args else 'install the arena, then install the lobby again.'))
    changed = bool(old) and old['md5'] != md5(live)     # another mod came after us: only our own rows go, its changes stay
    mine = {n for n in old['packages'] if package(n).exists() and package(n).stat().st_size in old.get('sizes', SIZES)} if old else set()
    start = base.read_bytes() if old and not changed else live.read_bytes()
    if '--remove' in args and old and not changed: extras, numbers = [], set()
    else: start, extras, numbers = without_tablet_copies(live, start, package)
    m = Manifest(start)
    if changed: m.take_out(mine, Manifest(base.read_bytes()))
    if '--remove' in args:
        if not old: stop('The 2019 arena is not installed.')
        step(30, 'Putting the game back')
        if changed: m.save(live)
        else: write(live, start)
        note.unlink()
        delete(extras)
        drop_packages(mine | numbers, m.packages, package)
        for f in PLUGINS:
            if (kept / f).exists(): shutil.copy2(kept / f, plugins / f)
            elif (plugins / f).exists() and ('folder' in old or sha(plugins / f) in EARLIER): (plugins / f).unlink()
        if old.get('folder') and plugins.exists() and not any(plugins.iterdir()): plugins.rmdir()
        shutil.rmtree(kept, ignore_errors=True)
        base.unlink()
        if extras: print(REPAIR)
        return print('\nThe 2019 arena is out.')
    layers = ['arena']
    if (HERE / 'data/bodies.json').exists() and '--bodies' in args: layers.append('bodies')
    step(5, 'Reading the game\'s file list')
    if any(k[1] == ARENA and m.package_of(k) >= STOCK_PACKAGES for k in m.at): stop('Another mod already changes the arena. Take it out first.')
    count = m.packages
    m.skip_files(package, mine | numbers)
    first = m.packages
    step(20, 'Checking the files')
    todo = []
    for name in layers:
        layer = json.loads((HERE / f'data/{name}.json').read_text())
        file = HERE / f'data/{name}.pkg'
        if hashlib.sha256(file.read_bytes()).hexdigest() != layer['sha256']: stop(f'{file.name} is damaged: download the mod again.')
        todo.append((file, package(m.packages)))
        add_layer(m, layer)
    if shutil.disk_usage(game).free < 2 * sum(f.stat().st_size for f, _ in todo): stop('Not enough free disk space.')
    if changed:                                        # the list without us, other mods' changes included
        bare = Manifest(start)
        bare.take_out(mine, Manifest(base.read_bytes()))
        bare.save(live)
        write(base, live.read_bytes())
    else: write(base, start); write(live, start)
    delete(extras)
    drop_packages(mine | numbers, count, package)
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
    note.write_text(json.dumps({'packages': [first + i for i in range(len(layers))], 'md5': md5(live), 'bodies': 'bodies' in layers, 'folder': folder, 'sizes': [f.stat().st_size for f, _ in todo]}))
    if extras: print(REPAIR)
    print(f'\nInstalled: {" and ".join(layers)}.')


if __name__ == '__main__':
    main()
