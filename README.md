# Echo 2019 Arena

The summer 2019 Echo Arena in the current PC version of Echo VR: the arena itself, its materials and lighting, the disc,
the helmet display, the goal effects and the player trails.

Only you see it. It changes how the arena looks, not how it plays.

## Install

1. Download `Echo2019Arena.zip` from the [latest release](../../releases/latest) and unzip it.
2. Close Echo VR and run `Install.bat`. It finds the game through the Echo VR launcher, or asks for the folder.

`Uninstall.bat` puts the game back as it was. The installer adds one package file and keeps the game's previous file
list beside the new one; none of the game's own data is overwritten. You need about 200 MB of free space.

After a game update or "Repair game files", run `Install.bat` again.

## Player trails

The trails need two small plugins from the `plugins` folder. Everything else works without them.

- `EchoTrails.dll` keeps the trails attached after the first match.
- `EchoLobbies.dll` (with `EchoLobbies.txt`) keeps EchoCombat's files from switching the trails off.

Copy the three files into `bin\win10\plugins`. The Echo VR launcher only loads plugins it has checked itself, so you
also have to tick **Local plugins** on its Mods page. That lets *any* DLL in that folder load, so only do it if you
trust everything in there. The source of both is in this repository.

## Known limits

- Other mods that change the arena cannot be installed at the same time.
- Mod tools that rewrite the game's file list after this one can switch EchoCombat and event lobbies off. Running
  `Install.bat` last avoids that.
- The boards around the arena are blank. In 2019 they showed sponsor logos, which are left out on purpose.

## Build

`trails/b.cmd` and `lobbies/b.cmd` build the plugins (Visual Studio C++ tools). `build.py` packs a release from finished
file sets, which are not in this repository because they hold game data.

## Credits

Echo VR is by Ready At Dawn. This is a fan project, not made by or affiliated with Ready At Dawn or Meta. Hooks use
[MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu.
