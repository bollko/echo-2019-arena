# Echo 2019 Arena

The summer 2019 Echo Arena in the current PC version of Echo VR.

**This download contains original 2019 Echo VR game files** (models, textures, materials and shaders, partly converted).
They belong to their owners. This is a free fan project. It is not made by, affiliated with or approved by Ready At Dawn
or Meta.

Only you see the changes. They change how the game looks, not how it plays.

It installs straight into the normal, current Echo VR. You do not need a 2019 version of the game. If you do not like it,
click **Uninstall** and the game is back as it was.

![The installer window](setup/window.png)

## What is in it

- The arena: walls, tubes, lighting, floating cubes, goals, launch barriers, score displays and rule panels
- The disc and the sphere around it
- The helmet display
- Goal effects, boost effect, shield effect and player trails
- If you want them: the 2019 character bodies, for every player who wears the default Series-11 chassis, also in the
  lobby. Tick the box in the installer.

## Install

1. Download [Echo2019Arena.exe](../../releases/latest/download/Echo2019Arena.exe) (about 280 MB).
2. Close Echo VR, open the file and click **Install**. It finds your game by itself. If not, click **Change**.
3. Open the Echo VR launcher, go to **Mods** and tick **Local plugins**.

Windows may say it does not know this program, because the file is not signed. Click **More info**, then **Run anyway**.
The source is in `setup`, `install.py`, `trails` and `lobbies`.

You need about 1 GB of free space during the installation. To add or drop the 2019 bodies later, open the file again,
change the box and click **Install again**. Do the same after a game update or "Repair game files".

## Plugins: trails, boost and stun

The arena itself shows without step 3. Two small plugins add the rest, and the installer puts them in place:

- `EchoTrails.dll` keeps player trails attached after the first match, and runs the 2019 boost and stun effects.
- `EchoLobbies.dll` with `EchoLobbies.txt` keeps EchoCombat's files from undoing parts of the look.

**Local plugins** lets *any* DLL in `bin\win10\plugins` load, so only tick it if you trust everything in there. The source
of both is in this repository.

## Together with the 2019 summer lobby

It works together with [Echo 2019 Summer Lobby](https://github.com/bollko/echo-2019-summer-lobby). Install the arena
first, then the lobby. To change or remove the arena later, take the lobby out first.

## Together with the tablet mod (EchoLazyTablet)

It works together with [EchoLazyTablet](https://github.com/Tomski889/EchoLazyTablet). The one thing that cannot go together is the
tablet's MAPS page: those maps replace the same arena.

- Tablet mod first: install this on top, then open the tablet mod's installer and click **Repair**. That builds its
  extras (hologram arms, low graphics, maps) again. This installer has to take them out, the PLAY tab stays.
- This first, then the tablet mod: nothing special to do.
- After you update or uninstall this mod, click **Repair** in the tablet mod's installer too, if ours tells you to.

## Uninstall

Close Echo VR, open the same file and click **Uninstall**. It puts back the game's own file list and removes the added packages. None of the
game's own packages is ever changed. The plugins go too.

If another mod changed the game's file list afterwards, its changes stay and only this mod goes.

## Known gaps

- It is close to 2019, not a perfect copy. Some scripted models and the 2019 goal sounds are missing.
- Players with another chassis than the default one keep today's body and stun effect.
- The hands and feet have no trails, only the back.
- The boards around the arena are blank. In 2019 they showed sponsor logos, which are left out on purpose.
- The bodies cost some frame rate: a nearby player is drawn in more parts.
- Other mods that change the arena cannot be installed at the same time.
- Mod tools that rewrite the game's file list after this one can switch EchoCombat and event lobbies off. Installing
  the arena last avoids that.

## Build

`trails/b.cmd` and `lobbies/b.cmd` build the plugins (Visual Studio C++ tools), `setup/b.cmd` the window (C# compiler of Windows). `build.py` packs a release from finished
file sets, which are not in this repository.

## Credits

Echo VR is by Ready At Dawn. Hooks use [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu.
