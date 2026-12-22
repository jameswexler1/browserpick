# browserpick

A keyboard-first X11 browser chooser. Build with make and a C11 compiler.
Arch dependencies include pkgconf, libx11, libxrender, libxinerama, libxext,
cairo, glib2 and pango. Picom is optional. Your compositor controls blur.
No daemon, internet connection or Python runtime is needed.

## Try it

    git clone https://github.com/jameswexler1/browserpick.git
    cd browserpick

    make
    ./browserpick --preview

Preview stays open until Escape, right-click or an outside click. It simulates
launches and preference changes in memory. Use the same keys in live mode.

    make install
    browserpick

The install prefix defaults to ~/.local. You can also run the built program
directly. The default configuration uses five browser executables on PATH.

| Key | Browser | Command |
| --- | --- | --- |
| 1 | LibreWolf | librewolf |
| 2 | Firefox | firefox |
| 3 | Brave | brave |
| 4 | Chromium | chromium |
| 5 | Brave Origin | brave-origin |

Use h and l to move left and right, wrapping at either end. Arrow keys and
Tab also work. Press a number or click a card to open it immediately.
Enter opens the selection. Hold Shift while choosing to save a preference
and close without launching. The dot marks the saved browser. Shortcuts
use the first XKB layout, so a second Greek layout keeps the same keys.

    browserpick --default
    browserpick --print-default
    browserpick --reset

These launch the preferred browser, print its ID, and forget the preference,
respectively. The first configured browser is the fallback. Only a saved ID
is stored in $XDG_STATE_HOME/browserpick/default, normally
~/.local/state/browserpick/default. This does not change XDG associations,
$BROWSER, or dwm's existing shortcuts.

## Customize

Edit config.h and rerun make install. Each argv list must end in NULL.
Commands are executed directly. Use hicolor PNG names or absolute PNG paths.
Missing icons fall back to shortcut numbers. The palette uses the current Pywal
colors file when available. Edit opacity and ui_scale to taste.

## Optional dwm integration

The included patch adds Super+Alt+W to open the chooser. It preserves
Super+W for LibreWolf and Super+Shift+W for nmtui. Check that ~/.local/bin
is in dwm's PATH. From ~/.local/src/dwm, check the patch before applying it.

    git apply --check ../browserpick/dwm.patch
    git apply ../browserpick/dwm.patch

Rebuild and restart dwm as usual. To undo, run the following in the same
directory and rebuild and restart dwm again.

    git apply -R ../browserpick/dwm.patch

If you later want Super+W to follow the saved choice, the spawn arguments
for that binding would be { "browserpick", "--default", NULL }.

## Remove

From the browserpick source directory, run the following as your regular user.

    ./browserpick --reset
    make uninstall
    make clean

Uninstall removes only the executable in the chosen prefix. Reset is optional.
You can remove the source directory separately when you no longer need it.

## License

[GNU General Public License version 3](LICENSE) (GPL-3.0-only).
