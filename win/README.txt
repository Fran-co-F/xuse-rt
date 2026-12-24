xuse-rt for 64-bit Windows (Windows 10 or newer)

It brings nothing of the game: you need to have it. Three ways to open it:

  - copy everything in this folder to the game's (the one with the
    folders HD and CD) and double-click xuse-rt.exe;
  - drag the game folder onto xuse-rt.exe;
  - in a console or a shortcut:
        xuse-rt.exe "D:\Games\game folder"

Saves and settings (xuse-rt.ini) are kept in
%APPDATA%\xuse-rt. With --datos FOLDER another one is used (it must exist).

The font is MS Gothic, that of the original game. If the text does not
appear, install the "Japanese Supplemental Fonts" in Windows
(Settings, Apps, Optional features), or give the file with
--fuente "C:\path\msgothic.ttc"; it is remembered.

F11 or Alt+Enter: full screen.  F5 and F9: quick save and load.
F8: changes the image filter (linear, nearest, bicubic, Anime4K).
Bicubic and Anime4K need a graphics card with Vulkan.

If something fails when opening it with a double click, the messages are in
%TEMP%\xuse-rt.log

Licenses of what is included: folder licenses.
