# Echo 2019 Arena

The summer 2019 Echo Arena in the current PC version of Echo VR.

**This download contains original 2019 Echo VR game files** (models, textures, materials and shaders, partly converted).
They belong to their owners. This is a free fan project. It is not made by, affiliated with or approved by Ready At Dawn
or Meta.

Only you see the changes. They change how the game looks, not how it plays.

It installs straight into the normal, current Echo VR. You do not need a 2019 version of the game. If you do not like it,
run `Uninstall.bat` and the game is back as it was.

## What is in it

- The arena: walls, tubes, lighting, floating cubes, goals, launch barriers, score displays and rule panels
- The disc and the sphere around it
- The helmet display
- Goal effects, boost effect, shield effect and player trails
- If you want them: the 2019 character bodies, for every player who wears the default Series-11 chassis, also in the
  lobby. The installer asks.

## Install

1. Download `Echo2019Arena.zip` (about 280 MB) from the [latest release](../../releases/latest) and unzip it.
2. Close Echo VR and run `Install.bat`. It finds the game through the Echo VR launcher, or asks for the folder.
3. Answer whether you want the 2019 bodies. To change your mind later, run `Install.bat` again.

You need about 1 GB of free space. The installed files take about 260 MB, or 75 MB without the bodies. You can delete the
unzipped folder afterwards, but keep it if you want to uninstall later.

After a game update or "Repair game files", run `Install.bat` again.

## Plugins: trails, boost and stun

The arena works without plugins. The files in the `plugins` folder add the rest:

- `EchoTrails.dll` keeps player trails attached after the first match, and runs the 2019 boost and stun effects.
- `EchoLobbies.dll` with `EchoLobbies.txt` keeps EchoCombat's files from undoing parts of the look.

Copy the three files into `bin\win10\plugins`, then tick **Local plugins** on the Mods page of the Echo VR launcher. That
lets *any* DLL in that folder load, so only do it if you trust everything in there. The source of both is in this
repository.

## Uninstall

Close Echo VR and run `Uninstall.bat`. It puts back the game's own file list and removes the added packages. None of the
game's own packages is ever changed. If you copied the plugins, delete those three files from `bin\win10\plugins`.

If another mod changed the game's file list afterwards, the uninstaller stops and tells you to take that mod out first.

## Known gaps

- It is close to 2019, not a perfect copy. Some scripted models and the 2019 goal sounds are missing.
- Players with another chassis than the default one keep today's body and stun effect.
- The hands and feet have no trails, only the back.
- The boards around the arena are blank. In 2019 they showed sponsor logos, which are left out on purpose.
- The lobby itself is today's lobby.
- The bodies cost some frame rate: a nearby player is drawn in more parts.
- Other mods that change the arena cannot be installed at the same time.
- Mod tools that rewrite the game's file list after this one can switch EchoCombat and event lobbies off. Running
  `Install.bat` last avoids that.

## Build

`trails/b.cmd` and `lobbies/b.cmd` build the plugins (Visual Studio C++ tools). `build.py` packs a release from finished
file sets, which are not in this repository.

## Credits

Echo VR is by Ready At Dawn. Hooks use [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu.
