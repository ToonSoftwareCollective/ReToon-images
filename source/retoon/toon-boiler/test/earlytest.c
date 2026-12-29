// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * earlytest: starting early in ../src/thermostat.c together with choices by
 * hand, a power cut, and the learned offset at a low target. For run.sh.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static time_t sim_now, clock_off;
static time_t sim_time(time_t *t)
{
	if (t)
		*t = sim_now - clock_off;
	return sim_now - clock_off;
}
#define time sim_time
#include "../src/thermostat.c"
#undef time

static int bad;
static double room, rad;

static void ok(const char *what, int good, double v)
{
	printf("%s  %s (%.2f)\n", good ? "ok  " : "FAIL", what, v);
	bad += !good;
}

static time_t at(int day, int h, int m)
{
	struct tm tm = { .tm_year = 126, .tm_mon = 11, .tm_mday = 7 + day,
			 .tm_hour = h, .tm_min = m, .tm_isdst = -1 };

	return mktime(&tm);
}

/* a house that needs a few hours for 4 degrees, until the given time */
static void until(time_t end)
{
	for (; sim_now < end; sim_now += 10) {
		int on = th.want;

		th.flow_meas = th.ret_meas = th.modulation = -1;
		th.flame = on;
		th.can_heat = 1;
		th_tick(1, round(room * 20) / 20, on, 1, 60, 0, 1, 2);
		rad += ((on ? th_flow(room, 60) : room) - rad) / 90;
		room += (0.0010 * (rad - room) - 0.0009 * (room - 2)) / 6;
	}
}

static void start(const char *extra, const char *json)
{
	FILE *f = fopen(CONF_FILE, "w");

	fprintf(f, "{\"presets\":{\"comfort\":20,\"home\":20,\"sleep\":16,\"away\":12},"
		"\"program_enabled\":true,\"max_flow_mode\":\"fixed\",\"max_flow\":60%s,\"program\":[", json);
	for (int d = 0; d < 7; d++)
		fprintf(f, "%s[[\"07:00\",\"comfort\"],[\"23:00\",\"sleep\"]]", d ? "," : "");
	fprintf(f, "]}");
	fclose(f);
	f = fopen(SAVE_FILE, "w");
	fprintf(f, "hvac=heat\ntarget=16\npreset=sleep\nfactor=0.0010\nown_offset=1\n"
		"measured=0.0010 0.0010 0.0010\nkloss=0.0009\nkloss_n=5\n%s", extra);
	fclose(f);
	room = rad = 16;
	clock_off = 0;
	th_init();
}

int main(void)
{
	double untouched, early;

	sim_now = at(0, 22, 0);
	start("", ",\"max_preheat\":180");
	until(at(0, 22, 1));
	ok("the old standard of 180 minutes becomes 360", max_preheat == 360, max_preheat);
	until(at(1, 7, 0));
	untouched = room;
	ok("warm at the step", room > 19.5, room);

	until(at(1, 23, 30));
	th_command("target 15.5");
	until(at(2, 7, 0));
	ok("also after a choice by hand the evening before", room > untouched - 0.5, room);
	until(at(2, 7, 1));
	ok("and the program goes on", !hold && th.target == 20, th.target);

	/* by hand during the early start: that ends it */
	until(at(2, 23, 30));
	until(at(3, 5, 30));
	early = th.preheating;
	th_command("target 15");
	until(at(3, 5, 32));
	ok("a choice by hand during the early start ends it",
	   early && !th.preheating && th.eff_target == 15, th.eff_target);
	until(at(3, 6, 50));
	ok("and it stays off until the step", !th.preheating, th.eff_target);
	until(at(3, 23, 30));
	until(at(4, 6, 50));
	ok("the next morning it starts early again", th.preheating, room);

	/* locked: never */
	until(at(4, 23, 30));
	th_command("target 15");
	th_command("hold lock");
	until(at(5, 6, 55));
	ok("locked: no early start", !th.preheating && th.eff_target == 15, th.eff_target);
	th_command("program resume");

	/* a power cut during a choice until 23:00, the clock back at 1970 */
	until(at(5, 20, 0));
	th_command("target 22");
	until(at(5, 22, 50));
	clock_off = sim_now;
	until(at(5, 23, 5));
	clock_off = 0;
	until(at(5, 23, 7));
	ok("a choice ends in time after a power cut", !hold && th.target == 16, th.target);

	/* chosen by the user */
	sim_now = at(7, 22, 0);
	start("", ",\"max_preheat\":180,\"preheat_v\":2");
	until(at(7, 22, 1));
	ok("180 minutes chosen stays 180", max_preheat == 180, max_preheat);

	/* the offset at a low target */
	start("offset=-1.0\n", ",\"program_enabled\":false");
	th.offset = -1;
	th_command("target 16");
	until(sim_now + 120);
	early = th.out;
	th.offset = 0;
	until(sim_now + 120);
	ok("the learned offset counts below 18 degrees", early > th.out + 20, early - th.out);
	return bad ? 1 : 0;
}
