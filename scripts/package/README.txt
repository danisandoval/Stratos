Stratos {version} (build {commit})
==============================
https://github.com/danisandoval/Stratos

Stratos is a native Windows port of the Sega Saturn game Sega Rally Championship (USA). It contains no game data:
it reads everything from your own disc image while it runs, and never copies or unpacks it.

What you need
- Windows 10 or 11, 64-bit, with a Direct3D 12 graphics driver.
- Your own Sega Rally Championship (USA) disc image as a .chd file.

First start
1. Unzip this folder anywhere you can write to.
2. Tell Stratos where the disc image is, one of:
   - put the .chd file in this folder (beside stratos.exe), or
   - open stratos.ini and set its full path under [game], for example
       disc = D:\Saturn\Sega Rally Championship (USA).chd
     (quotes around the path are fine; a relative path is read from this folder).
3. Double-click stratos.exe. If no image is found, a message lists every place it looked. (Stratos.bat starts it
   too, with a console that shows what it is doing.)

Keys
- Arrows: steer and move in menus. Enter: Start.
- Z X C: A B C.   A S D: X Y Z.   Q W: L R.
- A gamepad works too.
- F1 (or Back on a gamepad): the settings menu, at any time. HD or CRT version, resolution, widescreen, textures,
  game logic at 60 (default) or 30, full screen (default) or a window. The game pauses while it is open.
- Esc quits.

Where things live (all in this folder)
- stratos.ini   your settings (the F1 menu writes them; comments are kept): disc image, version, resolution,
                aspect, window. It is made again with its defaults if you delete it.
- stratos.sav   your saves (records, options, the cartridge), written each time the game saves. The first start begins
                with empty backup memory. Delete the file to start over.
- local\logs\   a crash report, if the program ever crashes.

Updates
At a start, Stratos asks GitHub whether there is a newer release. If there is, it asks you once whether to update.
Yes downloads it from this project's GitHub releases, checks it, puts it in place of stratos.exe (with this README,
LICENSE and the notices) and starts again; stratos.ini, stratos.sav and Stratos.bat are kept. Not now asks no more
about that release. To turn the check off, set check_updates = false under [game] in stratos.ini.

Options for one run go after Stratos.bat, for example:  Stratos.bat --scale 4
  --disc <file.chd>   another disc image      --scale N    window size
  --save <file>       another save file       --fields N   stop after N fields (60 a second)

Licence
Stratos is free software under the GNU General Public License version 3 (LICENSE in this folder).
THIRD_PARTY_NOTICES.txt names the libraries built into stratos.exe (SDL, libchdr and the decoders it brings) and
gives their licences.
