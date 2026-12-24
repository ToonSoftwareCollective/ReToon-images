// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * toon-ui: a newer ReToon. An icon in the bar at the bottom while there is
 * one (dash.c, update_waiting), and the screen behind it: what is new, and a
 * button to install it.
 *
 * toon-autoupdate looks once a day and says what it knows on retoon/update
 * (installed=v.., latest=v..). Installing goes through it too ("install" on
 * retoon/update/set), so that the countdown to the restart and the message
 * after it are the same as for an update by itself. How far it is comes from
 * /run/toon/update (JSON, toon-update).
 */
#include <cjson/cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <toonbus.h>
#include "ui.h"

#define BUS_FILE	STATE "update"
#define PROGRESS_FILE	"/run/toon/update"

static lv_obj_t *win, *head, *notes, *status, *install;
static uint32_t t_look, t_asked;

static void set_text(lv_obj_t *l, const char *s)
{
	if (strcmp(lv_label_get_text(l), s))
		lv_label_set_text(l, s);
}

/* "installed" or "latest"; on the bus with a "v" before it, or 1.130 would
   become the number 1.13 */
static const char *version(const char *key, char *buf, size_t len)
{
	if (file_value(BUS_FILE, key, buf, len) || buf[0] != 'v')
		buf[0] = 0;
	return buf[0] ? buf + 1 : buf;
}

/* the version that waits, or NULL */
const char *update_waiting(void)
{
	static char latest[24];
	char have[24];
	const char *v = version("latest", latest, sizeof(latest));

	return v[0] && strcmp(version("installed", have, sizeof(have)), v) ? v : NULL;
}

static void on_close(lv_event_t *ev)
{
	(void)ev;
	if (win)
		lv_obj_delete(win);
	win = NULL;
}

static void look(void)
{
	char text[8192], line[160];
	const char *state = "", *s, *v = update_waiting();
	cJSON *o = NULL, *it;
	FILE *f = fopen(PROGRESS_FILE, "r");
	size_t n = 0;
	bool busy, done;

	if (f) {
		n = fread(text, 1, sizeof(text) - 1, f);
		fclose(f);
	}
	text[n] = 0;
	if (n)
		o = cJSON_Parse(text);
	if ((s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, "state"))))
		state = s;
	busy = !strcmp(state, "working");
	done = !strcmp(state, "done");
	if (v)
		snprintf(line, sizeof(line), tr("ReToon %s is available"), v);
	else
		snprintf(line, sizeof(line), "%s", tr("ReToon is up to date"));
	set_text(head, line);
	it = cJSON_GetObjectItemCaseSensitive(o, "notes");
	if (cJSON_IsString(it) && it->valuestring[0])
		set_text(notes, it->valuestring);

	if (busy || done || !strcmp(state, "error"))
		t_asked = 0;
	if (t_asked && now_ms() - t_asked > 20000)
		t_asked = 0;	/* nobody took it up */
	if (done)
		set_text(status, tr("Installed. The Toon restarts by itself after the countdown, or at the next restart."));
	else if (busy || t_asked)
		set_text(status, tr("Installing. This takes a few minutes; the Toon keeps working."));
	else if (!strcmp(state, "error") && (s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, "text"))))
		set_text(status, tr(s));
	else
		set_text(status, v ? tr("The Toon restarts at the end, after a countdown that you can stop.") : "");
	if (!v || busy || done || t_asked)
		lv_obj_add_flag(install, LV_OBJ_FLAG_HIDDEN);
	else
		lv_obj_remove_flag(install, LV_OBJ_FLAG_HIDDEN);
	cJSON_Delete(o);
}

static void on_install(lv_event_t *ev)
{
	(void)ev;
	t_asked = now_ms();
	bus_send("retoon/update/set", "install");
	look();
}

static lv_obj_t *label(const lv_font_t *font, uint32_t color, int x, int y, int w)
{
	lv_obj_t *l = lv_label_create(win);

	lv_obj_set_style_text_font(l, font, 0);
	lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
	lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
	lv_obj_set_width(l, w);
	lv_obj_set_pos(l, x, y);
	lv_label_set_text(l, "");
	return l;
}

static lv_obj_t *button(const char *text, uint32_t color, int x, lv_event_cb_t cb)
{
	lv_obj_t *b = lv_button_create(win), *l;

	lv_obj_set_size(b, S(180), S(52));
	lv_obj_align(b, LV_ALIGN_BOTTOM_RIGHT, x, -S(20));
	lv_obj_set_style_bg_color(b, lv_color_hex(color), 0);
	lv_obj_set_style_shadow_width(b, 0, 0);
	lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
	l = lv_label_create(b);
	lv_obj_set_style_text_font(l, f_body, 0);
	lv_obj_set_style_text_color(l, lv_color_hex(ui_text_on(color)), 0);
	lv_label_set_text(l, text);
	lv_obj_center(l);
	return b;
}

void update_open(void)
{
	char have[24] = "", line[80];
	lv_obj_t *box, *l;

	if (win)
		return;
	win = lv_obj_create(lv_layer_top());
	lv_obj_remove_style_all(win);
	lv_obj_set_size(win, SCREEN_W, SCREEN_H);
	lv_obj_set_style_bg_color(win, lv_color_hex(C_BG), 0);
	lv_obj_set_style_bg_opa(win, LV_OPA_COVER, 0);
	lv_obj_add_flag(win, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_remove_flag(win, LV_OBJ_FLAG_SCROLLABLE);
	head = label(f_head, C_TEXT, S(40), S(28), SCREEN_W - S(80));
	l = label(f_body, C_MUTED, S(40), S(66), SCREEN_W - S(80));
	snprintf(line, sizeof(line), tr("Now version %s"), version("installed", have, sizeof(have)));
	lv_label_set_text(l, line);

	/* what is new: longer than the screen, so it scrolls */
	box = lv_obj_create(win);
	lv_obj_remove_style_all(box);
	lv_obj_set_pos(box, S(40), S(108));
	lv_obj_set_size(box, SCREEN_W - S(80), SCREEN_H - S(108) - S(150));
	lv_obj_set_style_bg_color(box, lv_color_hex(C_CARD), 0);
	lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
	lv_obj_set_style_radius(box, S(10), 0);
	lv_obj_set_style_pad_all(box, S(14), 0);
	lv_obj_set_scroll_dir(box, LV_DIR_VER);
	notes = lv_label_create(box);
	lv_obj_set_style_text_font(notes, f_small, 0);
	lv_obj_set_style_text_color(notes, lv_color_hex(C_TEXT), 0);
	lv_obj_set_style_text_line_space(notes, S(4), 0);
	lv_label_set_long_mode(notes, LV_LABEL_LONG_WRAP);
	lv_obj_set_width(notes, SCREEN_W - S(80) - S(28));
	lv_label_set_text(notes, "");

	status = label(f_body, C_MUTED, S(40), SCREEN_H - S(128), SCREEN_W - S(80));
	button(tr("Close"), C_CARD_HI, -S(24), on_close);
	install = button(tr("Install"), C_ACCENT, -S(24) - S(180) - S(16), on_install);
	t_asked = 0;
	look();
	t_look = now_ms();
}

void update_close(void) { on_close(NULL); }

void update_poll(void)
{
	if (win && now_ms() - t_look >= 1000) {
		t_look = now_ms();
		look();
	}
}
