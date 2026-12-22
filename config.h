/* SPDX-License-Identifier: GPL-3.0-only */
/* First entry is the initial default. Use unique digit keys and IDs.
 * Icon names refer to hicolor PNG files. Absolute PNG paths also work. */
static const Browser browsers[] = {
    /* key  ID          label           icon             command and arguments */
    { '1', "librewolf", "LibreWolf",   "librewolf",    {"librewolf", NULL} },
    { '2', "firefox",   "Firefox",     "firefox",      {"firefox", NULL} },
    { '3', "brave",     "Brave",       "brave-desktop",{"brave", NULL} },
    { '4', "chromium",  "Chromium",    "chromium",     {"chromium", NULL} },
    { '5', "origin",    "Brave Origin","brave-origin", {"brave-origin", NULL} },
};

static const char font[] = "Noto Sans";
static const char mono[] = "JetBrainsMono Nerd Font";
enum { CARD = 125, GAP = 10, PAD = 25, HEIGHT = 276, ICON = 54, RADIUS = 22 };
static const double opacity = 0.96, ui_scale = 1.0;
static const unsigned background = 0x191513, foreground = 0xfcf4e9, accent = 0xefb16e;
static const int use_pywal = 1;
