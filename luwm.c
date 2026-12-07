/* luwm: tiny hmc wm, configured in lua */
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <sys/stat.h>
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
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include "window.h"     /* hmc internals */
#include "compositor.h" /* for restacking */

typedef union { const char *s; int i; } A;
typedef struct { struct hmc_screen *s; int ws; } S;
typedef struct { struct hmc_window *w; S *s; int ws, fs, t, fl; struct hmc_rectangle g, f; } C;
static void run(A), end(A), quit(A), show(A), mv(A), cyc(A), fs(A), tile(A);
#define MOD HMC_MOD_LOGO
#ifndef SHARE
#define SHARE "/usr/share/luwm"
#endif
static unsigned BW = 3, BF = 0xff9aa0bf, BU = 0xff2d303d;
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

/*
 * Lua config
 *
 * luwm runs ~/.config/luwm/config.lua at startup, whenever the file is
 * saved, and on luwm.reload(). On first start it copies the default
 * from SHARE/config.lua.
 * A broken config on reload keeps the old one running; a broken config
 * at startup falls back to the keys in fallback_config below.
 */

struct keybind {
	uint32_t mods;
	xkb_keysym_t sym;
	int func; /* registry ref to the Lua function */
};

/* hmc has no way to remove a binding, so each key combo is bound once and
 * key_pressed looks up the function the current config gives it */
struct bound {
	uint32_t mods;
	xkb_keysym_t sym;
	struct bound *next;
};

static lua_State *lua;
static struct keybind *keybinds;
static int nkeybinds;
static struct bound *bound;
static int started; /* autostart only runs on the first load */
static char config_path[512];
static struct timespec config_mtime;
static struct wl_event_source *config_timer;

/* used when config.lua is missing or broken at startup */
static const char fallback_config[] =
	"luwm.key('super+Return', luwm.spawn('havoc || foot'))\n"
	"luwm.key('super+d', luwm.spawn('dmenu_run'))\n"
	"luwm.key('super+q', luwm.close)\n"
	"luwm.key('super+shift+r', luwm.reload)\n"
	"luwm.key('super+shift+q', luwm.quit)\n";

static void load_config(void);

/* actions */

static int lua_close_window(lua_State *l) { end((A){0}); return 0; }
static int lua_quit(lua_State *l) { quit((A){0}); return 0; }
static int lua_fullscreen(lua_State *l) { fs((A){0}); return 0; }
static int lua_tile(lua_State *l) { tile((A){0}); return 0; }
static int lua_raise(lua_State *l) { cyc((A){.i = 1}); return 0; }
static int lua_lower(lua_State *l) { cyc((A){.i = -1}); return 0; }

static int lua_workspace(lua_State *l)
{
	show((A){.i = (int)luaL_checkinteger(l, 1) - 1});
	return 0;
}

static int lua_send(lua_State *l)
{
	mv((A){.i = (int)luaL_checkinteger(l, 1) - 1});
	return 0;
}

static int lua_run(lua_State *l)
{
	run((A){.s = luaL_checkstring(l, 1)});
	return 0;
}

/* luwm.spawn("cmd") returns a function that runs cmd, for use in luwm.key */
static int lua_spawned(lua_State *l)
{
	run((A){.s = lua_tostring(l, lua_upvalueindex(1))});
	return 0;
}

static int lua_spawn(lua_State *l)
{
	luaL_checkstring(l, 1);
	lua_pushvalue(l, 1);
	lua_pushcclosure(l, lua_spawned, 1);
	return 1;
}

static int lua_autostart(lua_State *l)
{
	const char *cmd = luaL_checkstring(l, 1);
	if (!started)
		run((A){.s = cmd});
	return 0;
}

/* reloading closes the lua state, so wait until the key handler has returned */
static void reload_idle(void *data) { load_config(); }

static int lua_reload(lua_State *l)
{
	wl_event_loop_add_idle(wl_display_get_event_loop(dpy), reload_idle, NULL);
	return 0;
}

/* luwm.key("super+shift+Return", function) */
static int lua_key(lua_State *l)
{
	const char *combo = luaL_checkstring(l, 1);
	luaL_checktype(l, 2, LUA_TFUNCTION);

	char buf[64], *name = buf, *plus;
	uint32_t mods = 0;
	snprintf(buf, sizeof buf, "%s", combo);
	while ((plus = strchr(name, '+'))) {
		*plus = '\0';
		if (!strcmp(name, "super")) mods |= HMC_MOD_LOGO;
		else if (!strcmp(name, "shift")) mods |= HMC_MOD_SHIFT;
		else if (!strcmp(name, "ctrl")) mods |= HMC_MOD_CTRL;
		else if (!strcmp(name, "alt")) mods |= HMC_MOD_ALT;
		else return luaL_error(l, "%s: unknown modifier '%s'", combo, name);
		name = plus + 1;
	}

	xkb_keysym_t sym = xkb_keysym_from_name(name, XKB_KEYSYM_CASE_INSENSITIVE);
	if (sym == XKB_KEY_NoSymbol)
		return luaL_error(l, "%s: unknown key '%s'", combo, name);

	struct keybind *k = realloc(keybinds, (nkeybinds + 1) * sizeof *k);
	if (!k)
		return luaL_error(l, "out of memory");
	keybinds = k;
	lua_pushvalue(l, 2);
	keybinds[nkeybinds++] = (struct keybind){mods, sym, luaL_ref(l, LUA_REGISTRYINDEX)};
	return 0;
}

static const luaL_Reg luwm_api[] = {
	{"key", lua_key},
	{"spawn", lua_spawn},
	{"run", lua_run},
	{"autostart", lua_autostart},
	{"reload", lua_reload},
	{"close", lua_close_window},
	{"quit", lua_quit},
	{"fullscreen", lua_fullscreen},
	{"tile", lua_tile},
	{"raise", lua_raise},
	{"lower", lua_lower},
	{"workspace", lua_workspace},
	{"send", lua_send},
	{NULL, NULL},
};

static void key_pressed(void *data, uint32_t time, uint32_t value, uint32_t state)
{
	struct bound *b = data;
	struct keybind *k = NULL;
	if (state != WL_KEYBOARD_KEY_STATE_PRESSED)
		return;
	for (int i = 0; i < nkeybinds; i++) /* the last one wins, like a table */
		if (keybinds[i].mods == b->mods && keybinds[i].sym == b->sym)
			k = &keybinds[i];
	if (!k)
		return; /* removed from the config */
	lua_rawgeti(lua, LUA_REGISTRYINDEX, k->func);
	if (lua_pcall(lua, 0, 0, 0)) {
		fprintf(stderr, "luwm: %s\n", lua_tostring(lua, -1));
		lua_pop(lua, 1);
	}
}

/* "#9aa0bf" or "9aa0bf" from luwm.<field>, or fallback */
static unsigned get_color(lua_State *l, const char *field, unsigned fallback)
{
	lua_getfield(l, -1, field);
	const char *s = lua_tostring(l, -1);
	if (s)
		fallback = 0xff000000 | (unsigned)strtoul(s[0] == '#' ? s + 1 : s, NULL, 16);
	lua_pop(l, 1);
	return fallback;
}

/*
 * run a config in a fresh state, collecting its keys in keybinds.
 * on error return NULL and put the previous keybinds back.
 */
static lua_State *new_state(const char *chunk, int is_file)
{
	struct keybind *old = keybinds;
	int nold = nkeybinds;
	keybinds = NULL, nkeybinds = 0;

	lua_State *l = luaL_newstate();
	luaL_openlibs(l);
	luaL_newlib(l, luwm_api);
	lua_setglobal(l, "luwm");

	int err = is_file ? luaL_dofile(l, chunk) : luaL_dostring(l, chunk);
	if (err) {
		fprintf(stderr, "luwm: %s\n", lua_tostring(l, -1));
		lua_close(l);
		free(keybinds);
		keybinds = old, nkeybinds = nold;
		return NULL;
	}
	return l;
}

static void load_config(void)
{
	struct keybind *old = keybinds;

	lua_State *l = new_state(config_path, 1);
	if (!l && lua)
		return; /* keep the running config */
	if (!l && !(l = new_state(fallback_config, 0)))
		return;

	free(old);
	if (lua)
		lua_close(lua);
	lua = l;

	lua_getglobal(lua, "luwm");
	lua_getfield(lua, -1, "border");
	if (lua_isinteger(lua, -1))
		BW = (unsigned)lua_tointeger(lua, -1);
	lua_pop(lua, 1);
	BF = get_color(lua, "focus", BF);
	BU = get_color(lua, "unfocus", BU);
	lua_pop(lua, 1);

	for (int i = 0; i < nkeybinds; i++) {
		struct bound *b;
		for (b = bound; b; b = b->next)
			if (b->mods == keybinds[i].mods && b->sym == keybinds[i].sym)
				break;
		if (b || !(b = malloc(sizeof *b)))
			continue;
		*b = (struct bound){keybinds[i].mods, keybinds[i].sym, bound};
		bound = b;
		hmc_add_binding(HMC_BINDING_KEY, b->mods, b->sym, key_pressed, b);
	}
	if (!started)
		for (int b = BTN_LEFT; b <= BTN_MIDDLE; b++)
			hmc_add_binding(HMC_BINDING_BUTTON, MOD, b, b == BTN_MIDDLE ? flip : drag, NULL);

	for (int i = 0; i < n; i++)
		hmc_window_set_border(cl[i]->w, cl[i] == fc ? BF : BU, cl[i]->fs ? 0 : BW);
	if (scr)
		arrange(scr);
	started = 1;
}

/* reload when config.lua changes; polling works the same on linux and the bsds */
static int config_changed(struct timespec *t)
{
	struct stat st;
	if (stat(config_path, &st))
		return 0;
	if (st.st_mtim.tv_sec == t->tv_sec && st.st_mtim.tv_nsec == t->tv_nsec)
		return 0;
	*t = st.st_mtim;
	return 1;
}

static int watch_config(void *data)
{
	if (config_changed(&config_mtime))
		load_config();
	wl_event_source_timer_update(config_timer, 1000);
	return 0;
}

/* find config.lua, copying the default there if it does not exist */
static void find_config(void)
{
	const char *xdg = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
	char dir[480];

	if (xdg && *xdg)
		snprintf(dir, sizeof dir, "%s/luwm", xdg);
	else
		snprintf(dir, sizeof dir, "%s/.config/luwm", home ? home : ".");
	snprintf(config_path, sizeof config_path, "%s/config.lua", dir);
	if (access(config_path, F_OK) == 0)
		return;

	/* mkdir -p */
	for (char *p = dir + 1; *p; p++) {
		if (*p == '/') {
			*p = '\0';
			mkdir(dir, 0755);
			*p = '/';
		}
	}
	mkdir(dir, 0755);

	FILE *in = fopen(SHARE "/config.lua", "r");
	FILE *out = in ? fopen(config_path, "w") : NULL;
	char buf[4096];
	size_t len;
	if (out)
		while ((len = fread(buf, 1, sizeof buf, in)) > 0)
			fwrite(buf, 1, len, out);
	if (!out || fclose(out))
		fprintf(stderr, "luwm: could not create %s\n", config_path);
	if (in)
		fclose(in);
}

int main(void) {
	const char *s;
	signal(SIGCHLD, SIG_IGN);
	if (!(dpy = wl_display_create()) || !(s = wl_display_add_socket_auto(dpy))) return 1;
	setenv("WAYLAND_DISPLAY", s, 1);
	if (!hmc_initialize(dpy, 0, &mgr)) return 1;
	find_config();
	config_changed(&config_mtime);
	load_config();
	config_timer = wl_event_loop_add_timer(wl_display_get_event_loop(dpy), watch_config, NULL);
	if (config_timer)
		wl_event_source_timer_update(config_timer, 1000);
	wl_display_run(dpy);
	hmc_finalize(), wl_display_destroy(dpy);
}
