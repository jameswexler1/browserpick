/* SPDX-License-Identifier: GPL-3.0-only */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <X11/extensions/Xinerama.h>
#include <X11/extensions/Xrender.h>
#include <X11/extensions/shape.h>
#include <cairo-xlib.h>
#include <pango/pangocairo.h>
#include <glib/gstdio.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    char key;
    const char *id, *label, *icon;
    char *argv[12];
} Browser;
#include "config.h"

enum {
    N = G_N_ELEMENTS(browsers),
    WIDTH = 2 * PAD + N * (CARD + GAP) - GAP,
    TOP = 70,
    TILE = 145
};
static int selected, pref, preview, alpha;
static unsigned bg, fg, gold;
static char *state;
static char message[128];
static double scale;
static cairo_surface_t *icons[N];

static void read_default(void)
{
    char *saved = NULL;
    state = g_build_filename(g_get_user_state_dir(), "browserpick", "default", NULL);
    if (g_file_get_contents(state, &saved, NULL, NULL)) {
        g_strchomp(saved);
        for (int i = 0; i < N; i++)
            if (!strcmp(saved, browsers[i].id))
                pref = i;
        g_free(saved);
    }
    selected = pref;
}

static int choose(int i, int save)
{
    const Browser *b = &browsers[i];
    if (save) {
        char *dir = g_path_get_dirname(state);
        int rc = g_mkdir_with_parents(dir, 0700);
        g_free(dir);
        if (rc < 0) {
            perror("browserpick: state directory");
            return 1;
        }
        GError *err = NULL;
        if (!g_file_set_contents_full(state, b->id, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600,
                                      &err)) {
            fprintf(stderr, "browserpick: %s\n", err->message);
            g_error_free(err);
            return 1;
        }
        printf("browserpick default: %s\n", b->label);
        return 0;
    }
    execvp(b->argv[0], b->argv);
    perror(b->argv[0]);
    return 1;
}

static unsigned mix(unsigned a, unsigned b, double t)
{
    unsigned v = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        double x = (a >> shift) & 255, y = (b >> shift) & 255;
        v |= (unsigned)(x * (1 - t) + y * t + 0.5) << shift;
    }
    return v;
}

static void palette(void)
{
    bg = background;
    fg = foreground;
    gold = accent;
    if (!use_pywal)
        return;
    char *path = g_build_filename(g_get_user_cache_dir(), "wal", "colors", NULL);
    FILE *f = fopen(path, "r");
    g_free(path);
    if (!f)
        return;
    unsigned colors[8];
    int i = 0;
    while (i < 8 && fscanf(f, " #%6x", &colors[i]) == 1)
        i++;
    fclose(f);
    if (i == 8) {
        bg = mix(colors[0], background, 0.76);
        fg = mix(colors[7], foreground, 0.86);
        gold = mix(colors[3], 0xffe6bd, 0.36);
    }
}

static cairo_surface_t *load_icon(const char *name)
{
    const int sizes[] = {128, 256, 96, 64, 48};
    for (size_t j = 0; j < G_N_ELEMENTS(sizes); j++) {
        char *path = name[0] == '/'
                         ? g_strdup(name)
                         : g_strdup_printf("/usr/share/icons/hicolor/%dx%d/apps/%s.png",
                                           sizes[j], sizes[j], name);
        cairo_surface_t *s = cairo_image_surface_create_from_png(path);
        g_free(path);
        if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS)
            return s;
        cairo_surface_destroy(s);
        if (name[0] == '/')
            break;
    }
    return NULL;
}

static void color(cairo_t *cr, unsigned c, double a)
{
    cairo_set_source_rgba(cr, (c >> 16) / 255., ((c >> 8) & 255) / 255., (c & 255) / 255., a);
}

static void rounded(cairo_t *cr, double x, double y, double w, double h, double r)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI_2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI_2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI_2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI_2);
    cairo_close_path(cr);
}

/* Alignment is 0 for left, 0.5 for center and 1 for right. */
static void label(cairo_t *cr, const char *str, double x, double y, double align,
                  const char *family, int size, int weight, unsigned ink)
{
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *desc = pango_font_description_new();
    pango_font_description_set_family(desc, family);
    pango_font_description_set_weight(desc, weight);
    pango_font_description_set_absolute_size(desc, size * PANGO_SCALE);
    pango_layout_set_font_description(l, desc);
    pango_layout_set_text(l, str, -1);
    int w, h;
    pango_layout_get_pixel_size(l, &w, &h);
    cairo_move_to(cr, x - align * w, y - h / 2.);
    color(cr, ink, 1);
    pango_cairo_show_layout(cr, l);
    pango_font_description_free(desc);
    g_object_unref(l);
}

static void keycap(cairo_t *cr, const char *key, double x, int y, int w, int on)
{
    rounded(cr, x + .5, y + .5, w - 1, 22, 6);
    color(cr, on ? gold : fg, on ? 1 : .045);
    cairo_fill_preserve(cr);
    color(cr, on ? gold : fg, on ? 1 : .16);
    cairo_stroke(cr);
    label(cr, key, x + w / 2., y + 11, .5, mono, 12, on ? 700 : 400, on ? bg : fg);
}

static void draw(cairo_surface_t *surface)
{
    cairo_t *cr = cairo_create(surface);
    cairo_scale(cr, scale, scale);
    cairo_push_group(cr);
    cairo_set_line_width(cr, 1);
    rounded(cr, .5, .5, WIDTH - 1, HEIGHT - 1, RADIUS);
    color(cr, bg, alpha ? opacity : 1);
    cairo_fill_preserve(cr);
    color(cr, fg, .24);
    cairo_stroke(cr);
    unsigned muted = mix(bg, fg, .78);
    label(cr, preview ? "Browser preview" : "Open browser", 29, 37, 0, font, 19, 600, fg);
    char info[160];
    g_snprintf(info, sizeof info, "Default · %s", browsers[pref].label);
    label(cr, *message ? message : info, WIDTH - 29, 37, 1, mono, 13, 400, mix(gold, fg, .52));

    for (int i = 0; i < N; i++) {
        int x = PAD + i * (CARD + GAP), on = i == selected;
        double mid = x + CARD * .5;
        char key[] = {g_ascii_toupper(browsers[i].key), 0};
        rounded(cr, x + .5, TOP + .5, CARD - 1, TILE - 1, 14);
        color(cr, on ? gold : fg, on ? .115 : .032);
        cairo_fill_preserve(cr);
        color(cr, on ? gold : fg, on ? 1 : .08);
        cairo_stroke(cr);
        if (i == pref) {
            cairo_arc(cr, x + CARD - 14, TOP + 14, 3, 0, 2 * G_PI);
            color(cr, gold, 1);
            cairo_fill(cr);
        }
        if (icons[i]) {
            cairo_save(cr);
            cairo_translate(cr, mid - ICON * .5, TOP + 14);
            cairo_scale(cr, (double)ICON / cairo_image_surface_get_width(icons[i]),
                        (double)ICON / cairo_image_surface_get_height(icons[i]));
            cairo_set_source_surface(cr, icons[i], 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
            cairo_paint(cr);
            cairo_restore(cr);
        } else
            label(cr, key, mid, TOP + 40, .5, font, 32, 700, gold);
        label(cr, browsers[i].label, mid, TOP + 87, .5, font, 14, 500, fg);
        keycap(cr, key, mid - 12, TOP + 106, 24, on);
    }
    keycap(cr, "h", 29, 234, 24, 0);
    keycap(cr, "l", 58, 234, 24, 0);
    label(cr, "Move", 90, 245, 0, font, 13, 400, muted);
    keycap(cr, "Enter", 150, 234, 52, 0);
    label(cr, "Open", 210, 245, 0, font, 13, 400, muted);
    keycap(cr, "Shift", 272, 234, 52, 0);
    label(cr, "+ number to set default", 332, 245, 0, font, 13, 400, muted);
    keycap(cr, "Esc", WIDTH - 113, 234, 37, 0);
    label(cr, "Close", WIDTH - 29, 245, 1, font, 13, 400, muted);
    cairo_pop_group_to_source(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_flush(surface);
}

static int hit(int x, int y)
{
    double dx = x / scale - PAD, dy = y / scale - TOP;
    if (dx < 0 || dy < 0 || dy >= TILE)
        return -1;
    int i = dx / (CARD + GAP);
    return i < N && dx - i * (CARD + GAP) < CARD ? i : -1;
}

static int events(Display *d, cairo_surface_t *surface, int *save)
{
    XEvent e;
    draw(surface);
    for (;;) {
        XNextEvent(d, &e);
        int target = -1;
        unsigned mods = 0;
        if (e.type == Expose) {
            if (e.xexpose.count)
                continue;
        } else if (e.type == MotionNotify) {
            int i = hit(e.xmotion.x, e.xmotion.y);
            if (i < 0 || i == selected)
                continue;
            selected = i;
            message[0] = 0;
        } else if (e.type == ButtonPress) {
            target = hit(e.xbutton.x, e.xbutton.y);
            if (e.xbutton.button == Button3 || target < 0)
                return -1;
            if (e.xbutton.button != Button1)
                continue;
            mods = e.xbutton.state;
        } else if (e.type == KeyPress) {
            /* Use the base layout even when another XKB group is active. */
            KeySym k = XkbKeycodeToKeysym(d, e.xkey.keycode, 0, 0);
            mods = e.xkey.state;
            if (k == XK_Escape)
                return -1;
            if (k == XK_Return || k == XK_KP_Enter)
                target = selected;
            else if (k == XK_h || k == XK_Left || (k == XK_Tab && (mods & ShiftMask)))
                selected = (selected + N - 1) % N;
            else if (k == XK_l || k == XK_Right || k == XK_Tab)
                selected = (selected + 1) % N;
            else {
                for (int i = 0; i < N; i++)
                    if (k == (KeySym)browsers[i].key)
                        target = i;
                if (target < 0)
                    continue;
            }
            message[0] = 0;
        } else
            continue;

        if (target >= 0) {
            *save = !!(mods & ShiftMask);
            if (!preview)
                return target;
            selected = target;
            if (*save)
                pref = target;
            g_snprintf(message, sizeof message, "%s · %s",
                       *save ? "Would set default" : "Would open", browsers[target].label);
        }
        draw(surface);
    }
}

static void position(Display *d, Window root, int screen, int *x, int *y)
{
    int w = DisplayWidth(d, screen), h = DisplayHeight(d, screen);
    *x = *y = 0;
    Window rr, child;
    int mx, my, wx, wy, count;
    unsigned mask;
    if (XineramaIsActive(d) && XQueryPointer(d, root, &rr, &child, &mx, &my, &wx, &wy, &mask)) {
        XineramaScreenInfo *mon = XineramaQueryScreens(d, &count);
        for (int i = 0; mon && i < count; i++) {
            XineramaScreenInfo m = mon[i];
            if (mx >= m.x_org && mx < m.x_org + m.width && my >= m.y_org &&
                my < m.y_org + m.height) {
                *x = MAX(0, m.x_org);
                *y = MAX(0, m.y_org);
                w = MIN(w, m.x_org + m.width) - *x;
                h = MIN(h, m.y_org + m.height) - *y;
                break;
            }
        }
        XFree(mon);
    }
    scale = MIN(ui_scale, MIN(.96 * w / WIDTH, .94 * h / HEIGHT));
    *x += (w - (int)(WIDTH * scale)) / 2;
    *y += (h - (int)(HEIGHT * scale)) / 2;
}

static Visual *visual_for(Display *d, int s, int *depth)
{
    char name[64];
    g_snprintf(name, sizeof name, "_NET_WM_CM_S%d", s);
    if (XGetSelectionOwner(d, XInternAtom(d, name, False)) != None) {
        XVisualInfo info = {.screen = s, .depth = 32, .class = TrueColor};
        int count;
        XVisualInfo *list = XGetVisualInfo(
            d, VisualScreenMask | VisualDepthMask | VisualClassMask, &info, &count);
        Visual *v = NULL;
        for (int i = 0; i < count; i++) {
            XRenderPictFormat *f = XRenderFindVisualFormat(d, list[i].visual);
            if (f && f->type == PictTypeDirect && f->direct.alphaMask) {
                v = list[i].visual;
                break;
            }
        }
        XFree(list);
        if (v) {
            alpha = 1;
            *depth = 32;
            return v;
        }
    }
    *depth = DefaultDepth(d, s);
    return DefaultVisual(d, s);
}

static int popup(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        fputs("browserpick: cannot open X display\n", stderr);
        return 1;
    }
    int s = DefaultScreen(d), depth, x, y;
    Window root = RootWindow(d, s);
    position(d, root, s, &x, &y);
    int w = WIDTH * scale + .5, h = HEIGHT * scale + .5;
    Visual *v = visual_for(d, s, &depth);
    XSetWindowAttributes a = {.colormap = XCreateColormap(d, root, v, AllocNone),
                              .override_redirect = True,
                              .background_pixel = 0,
                              .border_pixel = 0,
                              .event_mask = ExposureMask | KeyPressMask | ButtonPressMask |
                                            PointerMotionMask};
    Window win = XCreateWindow(
        d, root, x, y, w, h, 0, depth, InputOutput, v,
        CWColormap | CWOverrideRedirect | CWBackPixel | CWBorderPixel | CWEventMask, &a);
    XClassHint hint = {"browserpick", "Browserpick"};
    XSetClassHint(d, win, &hint);
    XStoreName(d, win, "browserpick");
    int ev, err;
    if (!alpha && XShapeQueryExtension(d, &ev, &err)) {
        Pixmap mask = XCreatePixmap(d, win, w, h, 1);
        cairo_surface_t *bitmap =
            cairo_xlib_surface_create_for_bitmap(d, mask, ScreenOfDisplay(d, s), w, h);
        cairo_t *cr = cairo_create(bitmap);
        cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
        cairo_paint(cr);
        cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
        rounded(cr, 0, 0, w, h, RADIUS * scale);
        cairo_fill(cr);
        cairo_destroy(cr);
        cairo_surface_destroy(bitmap);
        XShapeCombineMask(d, win, ShapeBounding, 0, 0, mask, ShapeSet);
        XFreePixmap(d, mask);
    }
    palette();
    for (int i = 0; i < N; i++)
        icons[i] = load_icon(browsers[i].icon);
    cairo_surface_t *surface = cairo_xlib_surface_create(d, win, v, w, h);
    XMapRaised(d, win);
    int grabbed = 0;
    for (int attempt = 0; attempt < 30; attempt++) {
        if (XGrabKeyboard(d, win, False, GrabModeAsync, GrabModeAsync, CurrentTime) ==
            GrabSuccess) {
            grabbed = 1;
            break;
        }
        g_usleep(10000);
    }
    if (!grabbed ||
        XGrabPointer(d, win, False, ButtonPressMask | PointerMotionMask, GrabModeAsync,
                     GrabModeAsync, None, None, CurrentTime) != GrabSuccess) {
        fputs("browserpick: another program has grabbed input\n", stderr);
        XCloseDisplay(d);
        return 1;
    }
    int save = 0, choice = events(d, surface, &save);
    cairo_surface_destroy(surface);
    for (int i = 0; i < N; i++)
        if (icons[i])
            cairo_surface_destroy(icons[i]);
    XCloseDisplay(d);
    return choice < 0 ? 0 : choose(choice, save);
}

int main(int argc, char **argv)
{
    const char *opt = argc > 1 ? argv[1] : "";
    if (argc > 2 || (argc == 2 && !strcmp(opt, "--help"))) {
        puts("browserpick [--preview | --default | --print-default | --reset | --help]\n"
             "h/l to move, Enter or number to open, Shift+number to save, Esc to cancel.\n"
             "Preview simulates choices until Esc. Defaults apply to browserpick only.");
        return argc > 2 ? 2 : 0;
    }
    read_default();
    if (!strcmp(opt, "--print-default")) {
        puts(browsers[pref].id);
        return 0;
    }
    if (!strcmp(opt, "--default"))
        return choose(pref, 0);
    if (!strcmp(opt, "--reset")) {
        if (g_unlink(state) && errno != ENOENT) {
            perror(state);
            return 1;
        }
        return 0;
    }
    preview = !strcmp(opt, "--preview");
    if (argc == 2 && !preview) {
        fputs("Try browserpick --help\n", stderr);
        return 2;
    }
    return popup();
}
