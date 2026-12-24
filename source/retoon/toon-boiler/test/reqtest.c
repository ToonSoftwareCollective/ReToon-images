// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * reqtest: the external heat request in ../src/thermostat.c, for run.sh.
 * Time is simulated, a tick every 10 seconds.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static time_t sim_now = 1766570400;	/* 2025-12-24 10:00 UTC */
static time_t sim_time(time_t *t)
{
	if (t)
		*t = sim_now;
	return sim_now;
}
#define time sim_time
#include "../src/thermostat.c"
#undef time

static int bad;
static void ok(const char *what, int good)
{
	printf("%s  external heat request: %s\n", good ? "ok  " : "FAIL", what);
	bad += !good;
}

static void cmd(const char *src, const char *line)
{
	th_source(src);
	th_command(line);
	th_source(NULL);
}

static double room = 20, max = 80;
static void run(int seconds, int mqtt, int ha, double warm_per_hour)
{
	for (; seconds > 0; seconds -= 10, sim_now += 10) {
		th_request_link(mqtt, ha);
		th.request_heats = th_request();
		th.can_heat = 1;
		room += warm_per_hour / 360;
		th_tick(1, room, 0, 1, max, 0, 1, 5);
	}
}

int main(void)
{
	double f, l, k;
	int n;

	th_init();
	cmd("screen", "hvac heat");
	cmd("screen", "target 20");
	run(60, 1, 1, 0);
	ok("off at first", !th_request());

	cmd("ha", "heat_request on");
	ok("on, 45 degrees", th_request() && th_request_flow(80) == 45);
	ok("the target stays", th.target == 20 && th.eff_target == 20);
	cmd("ha", "heat_request_flow 55");
	ok("another water temperature", th_request() && th_request_flow(80) == 55);
	ok("not above the boiler's maximum", th_request_flow(50) == 50);
	cmd("web", "max_flow 40");
	run(20, 1, 1, 0);
	ok("not above the user's maximum", th_request_flow(80) == 40);
	cmd("web", "max_flow 0");
	run(20, 1, 1, 0);
	cmd("ha", "heat_request_flow 95");
	ok("95 degrees refused", th_request_flow(80) == 55);

	run(6 * 3600, 1, 1, 0);
	ok("no time limit", th_request());

	run(280, 1, 0, 0);
	ok("Home Assistant gone for 4 min 40: goes on", th_request());
	run(20, 1, 1, 0);
	run(280, 1, 0, 0);
	ok("back in between: counts from the start again", th_request());
	run(40, 1, 0, 0);
	ok("gone for more than 5 minutes: ends", !th_request());
	run(600, 1, 1, 0);
	ok("does not come back by itself", !th_request());

	cmd("app", "heat_request 35");
	ok("over MQTT with a temperature", th_request() && th_request_flow(80) == 35);
	run(900, 1, 0, 0);
	ok("from MQTT: Home Assistant does not matter", th_request());
	run(320, 0, 0, 0);
	ok("from MQTT: ends when the broker is gone", !th_request());
	run(20, 1, 1, 0);

	cmd("ha", "heat_request on");
	cmd("ha", "hvac off");
	ok("thermostat off: no heat", !th_request());
	cmd("ha", "hvac heat");
	ok("thermostat on again: goes on", th_request());
	cmd("app", "heat_request off");
	ok("off", !th_request());

	/* A room that cools for hours teaches how well the house keeps its
	   warmth; not when a request heats meanwhile (radiators not closed, or
	   warmth from the rooms around it) */
	room = 21; cmd("screen", "target 15");
	run(3600, 1, 1, 0);
	cmd("ha", "heat_request on");
	run(60, 1, 1, 0);
	f = th.factor; l = th.loss; k = kloss; n = n_k;
	run(10 * 3600, 1, 1, -0.15);
	ok("nothing is learned during it", f == th.factor && l == th.loss && k == kloss && n == n_k);
	cmd("ha", "heat_request off");
	run(3600, 1, 1, 0);
	run(10 * 3600, 1, 1, -0.15);
	ok("and again after it", n_k > n);

	/* a restart of this program, and of the Toon */
	cmd("ha", "heat_request 50");
	req.on = 0; req.ha = 0; req.flow = 45;
	req_load();
	ok("after a restart of the program", req.on && req.ha && req.flow == 50);
	th_keep();
	remove(REQUEST_FILE);
	sim_now += 100;
	req.on = 0; req.ha = 0;
	req_load();
	ok("after a restart of the Toon", req.on && req.ha);
	th_keep();
	remove(REQUEST_FILE);
	sim_now += 1000;
	req.on = 0;
	req_load();
	ok("not after 15 minutes without power", !req.on);
	return bad != 0;
}
