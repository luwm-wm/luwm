/* luwm: tiny hmc wm */
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#if defined(__linux__)
#include <linux/input-event-codes.h>
#elif defined(__FreeBSD__)
#include <dev/evdev/input-event-codes.h>
#else /* hmc maps wscons buttons to evdev codes */
#define BTN_LEFT 0x110
#define BTN_RIGHT 0x111
#define BTN_MIDDLE 0x112
#endif
#include <wayland-server.h>
#include <xkbcommon/xkbcommon.h>
#include <hmc.h>
#include "window.h"     /* hmc internals */
#include "compositor.h" /* for restacking */

typedef union { const char *s; int i; } A;
typedef struct { unsigned m, k; void (*f)(A); A a; } K;
typedef struct { struct hmc_screen *s; int ws; } S;
typedef struct { struct hmc_window *w; S *s; int ws, fs, t, fl; struct hmc_rectangle g, f; } C;
static void run(A), end(A), quit(A), show(A), mv(A), cyc(A), fs(A), tile(A);
/* config */
#define MOD HMC_MOD_LOGO
#define SH HMC_MOD_SHIFT
static unsigned BW = 3, BF = 0x3d6fa3, BU = 0x253e5b;
#define W(k, n) {MOD, k, show, {.i = n}}, {MOD | SH, k, mv, {.i = n}}
static const K keys[] = {
	{MOD, XKB_KEY_Return, run, {.s = "eval exec ${TERMINAL:-foot}"}},
	{MOD, XKB_KEY_d,      run, {.s = "eval exec ${MENU:-dmenu_run}"}},
	{MOD, XKB_KEY_q,      end, {0}},
	{MOD | SH, XKB_KEY_q, quit, {0}},
	{MOD, XKB_KEY_Tab,    cyc, {.i = 1}},  /* bottom up */
	{MOD, XKB_KEY_grave,  cyc, {.i = -1}}, /* top down */
	{MOD, XKB_KEY_f,      fs,  {0}},
	{MOD, XKB_KEY_space,  tile, {0}}, /* tile or float */
	W(XKB_KEY_1, 0), W(XKB_KEY_2, 1), W(XKB_KEY_3, 2), W(XKB_KEY_4, 3),
};
#define N(a) (int)(sizeof a / sizeof *a)
#define KS "abcdefghijklmnopqrstuvwxyz0123456789"
#define IN(c) ((struct window *)(c)->w)
#define L(c) (IN(c)->view->link)
static struct wl_display *dpy;
static S *scr;
static C **cl, *fc, *hv, *dc; /* bottom first, grows */
static int n, cap;

static int vis(C *c) { return c->ws == c->s->ws; }
static int at(C *c) { for (int i = 0; i < n; i++) if (cl[i] == c) return i; return -1; }
static void focus(C *c) {
	if (fc) hmc_window_set_border(fc->w, BU, fc->fs ? 0 : BW);
	if (c) hmc_window_set_border(c->w, BF, c->fs ? 0 : BW);
	hmc_window_focus(c ? c->w : 0);
	fc = c;
}
static C *top(void) {
	for (int i = n; i--;) if (cl[i]->s == scr && vis(cl[i])) return cl[i];
	return 0;
}
/* restack */
static void put(C *c, int up) {
	int i = at(c);
	memmove(cl + i, cl + i + 1, (--n - i) * sizeof *cl);
	C *o = n ? cl[up ? n - 1 : 0] : 0;
	if (up) cl[n++] = c;
	else memmove(cl + 1, cl, n++ * sizeof *cl), cl[0] = c;
	if (!o) return;
	wl_list_remove(&L(c));
	wl_list_insert(up ? L(o).prev : &L(o), &L(c));
	if (vis(c)) hmc_window_hide(c->w), hmc_window_show(c->w);
}
/* window under pointer */
static C *under(void) {
	int x, y;
	hmc_pointer_position(&x, &y);
	for (int i = n; i--;) {
		struct hmc_rectangle *g = &IN(cl[i])->view->base.geometry;
		if (cl[i]->s == scr && vis(cl[i]) && x >= g->x && y >= g->y &&
		    x < g->x + (int)g->width && y < g->y + (int)g->height) return cl[i];
	}
	return 0;
}
/* tiling: top of the stack is the master, the rest split the right side */
static int tl(C *c, S *s) { return c->s == s && vis(c) && !c->fs && !c->fl; }
static void arrange(S *s) {
	struct hmc_rectangle *u = &s->s->usable_geometry, g;
	int k = 0, b = BW;
	for (int i = 0; i < n; i++) k += tl(cl[i], s);
	int mw = k > 1 ? (int)u->width * 11 / 20 : (int)u->width;
	C *p = 0;
	for (int f = 0; f < 2; f++) /* tiled first, then floating above them */
	for (int i = 0; i < n; i++) { /* bottom up, mode changes raise */
		C *c = cl[i];
		if (c->s != s || !vis(c) || c->fs || (!c->fl) == f) continue;
		if (c->fl) {
			if (c->t) c->t = 0, hmc_window_set_stacked(c->w), hmc_window_set_geometry(c->w, &c->f);
			else if (p) {
				g = IN(c)->view->base.geometry;
				wl_list_remove(&L(c)), wl_list_insert(L(p).prev, &L(c)), hmc_window_set_geometry(c->w, &g);
			}
			p = c;
			continue;
		}
		int j = 0;
		for (int x = i + 1; x < n; x++) j += tl(cl[x], s);
		if (!c->t && (c->t = 1) && IN(c)->view->base.geometry.width) c->f = IN(c)->view->base.geometry;
		if (!j) g = (struct hmc_rectangle){u->x + b, u->y + b, mw - 2 * b, u->height - 2 * b};
		else {
			int h = (int)u->height / (k - 1), y = u->y + (j - 1) * h;
			if (j == k - 1) h = u->y + (int)u->height - y;
			g = (struct hmc_rectangle){u->x + mw + b, y + b, u->width - mw - 2 * b, h - 2 * b};
		}
		hmc_window_set_tiled(c->w), hmc_window_set_geometry(c->w, &g), p = c;
	}
}
static void back(C *c) { if (c) put(c, 0), arrange(c->s), focus(hv = top()); }

static unsigned ev(const char *v, unsigned d, int b) { const char *s = getenv(v); return s && *s ? strtoul(s + (*s == '#'), 0, b) : d; }
static void run(A a) { if (!fork()) setsid(), execl("/bin/sh", "sh", "-c", a.s, (char *)0), _exit(1); }
static void end(A a) { if (fc) hmc_window_close(fc->w); }
static void quit(A a) { wl_display_terminate(dpy); }
static void show(A a) {
	scr->ws = a.i;
	for (int i = 0; i < n; i++)
		if (cl[i]->s == scr) (vis(cl[i]) ? hmc_window_show : hmc_window_hide)(cl[i]->w);
	arrange(scr), focus(top());
}
static void mv(A a) { if (fc && fc->ws != a.i) fc->ws = a.i, hmc_window_hide(fc->w), arrange(scr), focus(top()); }
static void cyc(A a) {
	if (a.i < 0) { back(fc); return; }
	for (int i = 0; i < n; i++)
		if (cl[i]->s == scr && vis(cl[i])) { C *c = cl[i]; put(c, 1), arrange(scr), focus(c); return; }
}
static void fs(A a) {
	C *c = fc;
	if (!c) return;
	if ((c->fs ^= 1)) {
		c->g = IN(c)->view->base.geometry;
		hmc_window_set_fullscreen(c->w, c->s->s);
		hmc_window_set_geometry(c->w, &c->s->s->geometry);
	} else {
		hmc_window_set_stacked(c->w);
		hmc_window_set_geometry(c->w, &c->g);
	}
	put(c, 1), arrange(c->s), focus(c);
}
static void tile(A a) { if (fc && !fc->fs) fc->fl ^= 1, put(fc, 1), arrange(scr), focus(fc); }
static void key(void *d, uint32_t t, uint32_t v, uint32_t st) {
	const K *k = d;
	if (st == WL_KEYBOARD_KEY_STATE_PRESSED) k->f(k->a);
}
static void drag(void *d, uint32_t t, uint32_t b, uint32_t st) {
	if (!st) {
		if (dc) hmc_window_end_move(dc->w), hmc_window_end_resize(dc->w);
		dc = 0;
	} else if ((dc = under()) && !dc->fs && !dc->t) {
		put(dc, 1), focus(dc);
		if (b == BTN_LEFT) hmc_window_begin_move(dc->w);
		else hmc_window_begin_resize(dc->w, HMC_WINDOW_EDGE_AUTO);
	} else dc = 0;
}
static void ub(void *d, uint32_t t, uint32_t v, uint32_t st) { /* user keys script */
	char s[192], i = (intptr_t)d;
	snprintf(s, sizeof s, "k=${LUWM_KEYS:-$HOME/.config/luwm/keys}; [ -f \"$k\" ] || k=/usr/share/luwm/keys; exec sh \"$k\" %s%c", i & 1 ? "S-" : "", KS[i / 2]);
	if (st) run((A){.s = s});
}
static void flip(void *d, uint32_t t, uint32_t b, uint32_t st) { C *c; if (st && (c = under())) back(c); }
static void gone(void *d) {
	C *c = d;
	S *s = c->s;
	int i = at(c);
	memmove(cl + i, cl + i + 1, (--n - i) * sizeof *cl);
	if (hv == c) hv = 0;
	if (dc == c) dc = 0;
	if (fc == c) fc = 0, focus(top());
	free(c);
	arrange(s);
}
static void enter(void *d) { if ((hv = d) != dc && vis(hv)) focus(hv); }
static const struct hmc_window_handler wh = {.destroy = gone, .entered = enter};
static void scrin(void *d) { scr = d; }
static const struct hmc_screen_handler sh = {.entered = scrin};
static void newscr(struct hmc_screen *s) {
	S *k;
	if (!(k = calloc(1, sizeof *k))) return;
	k->s = s, scr = k;
	hmc_screen_set_handler(s, &sh, k);
}
static void newwin(struct hmc_window *w) {
	C *c;
	if (!scr || !(c = calloc(1, sizeof *c))) return;
	if (n == cap) { C **t = realloc(cl, (cap + 16) * sizeof *t); if (!t) { free(c); return; } cl = t, cap += 16; }
	struct hmc_rectangle *u = &scr->s->usable_geometry;
	struct hmc_rectangle g = {u->x + u->width / 5, u->y + u->height / 5, u->width * 3 / 5, u->height * 3 / 5};
	c->w = w, c->s = scr, c->ws = scr->ws, c->f = g, c->fl = 1;
	for (int i = 0; i < n; i++) if (tl(cl[i], scr)) c->fl = 0; /* join the tiling */
	hmc_window_set_handler(w, &wh, c);
	hmc_window_set_stacked(w);
	hmc_window_set_geometry(w, &g);
	cl[n++] = c;
	arrange(scr);
	hmc_window_show(w);
	focus(c);
}
static const struct hmc_manager mgr = {.new_screen = newscr, .new_window = newwin};

int main(void) {
	const char *s;
	signal(SIGCHLD, SIG_IGN);
	if (!(dpy = wl_display_create()) || !(s = wl_display_add_socket_auto(dpy))) return 1;
	setenv("WAYLAND_DISPLAY", s, 1);
	if (!hmc_initialize(dpy, 0, &mgr)) return 1;
	BW = ev("LUWM_BORDER", BW, 10), BF = ev("LUWM_FOCUS", BF, 16) | 0xff000000, BU = ev("LUWM_UNFOCUS", BU, 16) | 0xff000000;
	for (int i = 0; i < N(keys); i++)
		hmc_add_binding(HMC_BINDING_KEY, keys[i].m, keys[i].k, key, (void *)(keys + i));
	for (int i = 0; i < 72; i++) /* after builtins */
		hmc_add_binding(HMC_BINDING_KEY, i & 1 ? MOD | SH : MOD, KS[i / 2], ub, (void *)(intptr_t)i);
	for (int b = BTN_LEFT; b <= BTN_MIDDLE; b++) hmc_add_binding(HMC_BINDING_BUTTON, MOD, b, b == BTN_MIDDLE ? flip : drag, 0);
	wl_display_run(dpy);
	hmc_finalize(), wl_display_destroy(dpy);
}
