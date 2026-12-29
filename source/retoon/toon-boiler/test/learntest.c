// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * learntest: what ../src/thermostat.c learns about the house from the water,
 * for run.sh. Mornings played back a minute at a time (room, water): the heat
 * comes on, the room follows after a few minutes, and cools again.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static time_t sim_now = 1766570400;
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

static void minute(double room, double water, int heating)
{
	for (int i = 0; i < 6; i++, sim_now += 10) {
		th.flow_meas = water;
		th.ret_meas = th.modulation = -1;
		th.flame = heating;
		th.can_heat = 1;
		th_tick(1, round(room * 100) / 100, heating, 1, 52, 0, 1, 6);
	}
}

/* rise: degrees a minute the water comes up; top: where it stays; report 0:
   the boiler gives no reading of it */
static void house(const char *what, double rise, double top, int report, double lo, double hi)
{
	FILE *f = fopen(SAVE_FILE, "w");

	fprintf(f, "hvac=heat\ntarget=15\npreset=manual\nfactor=0.0018\nown_offset=1\n"
		"measured=0.0018 0.0018 0.0018\nkloss=0.00065\nkloss_n=5\n");
	fclose(f);
	n_meas = n_after = n_k = h_n = 0;
	th_init();
	for (int day = 0; day < 10; day++) {
		double room = 15.2, water = 20;

		th_command("target 15");
		for (int m = 0; m < 180; m++, room -= 0.0003)
			minute(room, 20, 0);
		room = 15.2;
		th_command("target 21");	/* the most water, all the time */
		for (int m = 0; m < 34; m++) {
			water = fmin(top, water + rise);
			if (m > 6)
				room += 0.075;	/* 0.0022 per degree of 52 */
			minute(room, report ? water : -1, 1);
		}
		th_command("target 15");
		for (int m = 0; m < 200; m++, room = fmax(15.2, room - 0.0105))
			minute(room, 20, 0);
	}
	printf("%s  learned from %s: %.5f (wants %.4f - %.4f)\n",
	       th.factor >= lo && th.factor <= hi ? "ok  " : "FAIL", what, th.factor, lo, hi);
	bad += !(th.factor >= lo && th.factor <= hi);
}

int main(void)
{
	house("a boiler that does not report its water", 0.7, 52, 0, 0.0018, 0.0028);
	house("water that takes 45 minutes to come up", 0.7, 52, 1, 0.0018, 0.0028);
	house("water that is there in 5 minutes", 7, 52, 1, 0.0018, 0.0028);
	/* the same warmth from 36 degrees: this house needs less */
	house("a source that stays at 36", 7, 36, 1, 0.0032, 0.0050);
	return bad != 0;
}
