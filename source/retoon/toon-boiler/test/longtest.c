// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * longtest: the on/off contact with long runs ("onoff_min") and as a plain
 * switch ("only_switch") in ../src/thermostat.c. For run.sh.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static time_t sim_now;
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

static void ok(const char *what, int good, double v)
{
	printf("%s  %s (%.2f)\n", good ? "ok  " : "FAIL", what, v);
	bad += !good;
}

static struct got {
	double shortest, rest, low, high, offset;
	int runs, pre, pulse, by_flow, lag, learned, lower, off;
} got, *shared;

/* some days on the contact, day 5 and later counted; with "keep" what an
   earlier run learned stays */
static void days_of(const char *extra, int days, int opentherm, int keep)
{
	struct tm tm = { .tm_year = 126, .tm_mon = 11, .tm_mday = 7, .tm_isdst = -1 };
	double room = 18, rad = 18, wall = 17;
	int on = 0, band = 0;
	time_t since, start;
	FILE *f = fopen(CONF_FILE, "w");

	fprintf(f, "{\"presets\":{\"comfort\":20,\"home\":20,\"sleep\":18,\"away\":12},"
		"\"program_enabled\":true%s,\"program\":[", extra);
	for (int d = 0; d < 7; d++)
		fprintf(f, "%s[[\"07:00\",\"home\"],[\"23:00\",\"sleep\"]]", d ? "," : "");
	fprintf(f, "]}");
	fclose(f);
	if (!keep) {
		f = fopen(SAVE_FILE, "w");
		fprintf(f, "hvac=heat\ntarget=18\npreset=sleep\n");
		fclose(f);
	}
	sim_now = since = start = mktime(&tm);
	th_init();
	memset(&got, 0, sizeof(got));
	got.shortest = got.rest = got.low = 1e9;
	got.high = -1e9;
	for (; sim_now < start + days * 86400L; sim_now += 10) {
		int count = sim_now >= start + 5 * 86400L, want;
		struct tm lt;

		localtime_r(&sim_now, &lt);
		th.flow_meas = th.ret_meas = th.modulation = -1;
		th.flame = -1;
		th.can_heat = 1;
		th_tick(1, round(room * 20) / 20, on, opentherm, 45, 0, 1, 5);
		/* toon-boilerd's own band when neither the flow nor pulses decide */
		band = room <= th.eff_target - 0.2 ? 1 : room >= th.eff_target + 0.2 ? 0 : band;
		want = th.by_flow || th.pulse ? th.want : band;
		if (want != on && (on || sim_now - since >= 180)) {
			double m = (sim_now - since) / 60.0;

			if (count) {
				if (on)
					got.shortest = fmin(got.shortest, m);
				else
					got.rest = fmin(got.rest, m);
				got.runs += !on;
			}
			on = want;
			since = sim_now;
		}
		got.pre += th.preheating;
		got.lag += th.lag_stop || th.lag_nostart;
		if (count && lt.tm_hour >= 10 && lt.tm_hour < 23) {
			got.low = fmin(got.low, room);
			got.high = fmax(got.high, room);
		}
		rad += ((on ? 0.13 : 0) - 0.0055 * (rad - room)) / 0.1 / 6;
		room += (0.0055 * (rad - room) - 0.04 * (room - wall) - 0.0016 * (room - 5)) / 6;
		wall += (0.04 * (room - wall) - 0.0029 * (wall - 5)) / 8 / 6;
	}
}

/* each run a thermostat of its own: a new process */
static void run(const char *extra, int days, int opentherm, int keep)
{
	pid_t pid = fork();

	if (!pid) {
		days_of(extra, days, opentherm, keep);
		got.pulse = th.pulse;
		got.by_flow = th.by_flow;
		got.offset = th.offset;
		got.learned = n_after + n_meas;
		save();
		/* in a run: a lower target lets it finish, off ends it at once */
		th_command("target 25");
		for (int i = 0; i < 720 && !(th.want && i > 6); i++, sim_now += 10)
			th_tick(1, 19, th.want, opentherm, 45, 0, 1, 5);
		th_command("target 16");
		for (int i = 0; i < 6; i++, sim_now += 10)
			th_tick(1, 19, th.want, opentherm, 45, 0, 1, 5);
		got.lower = th.want;
		th_command("hvac off");
		th_tick(1, 19, th.want, opentherm, 45, 0, 1, 5);
		got.off = !th.want;
		*shared = got;
		_exit(0);
	}
	memset(shared, 0, sizeof(*shared));
	waitpid(pid, NULL, 0);
	got = *shared;
}

int main(void)
{
	int often;

	shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);

	run("", 9, 0, 0);
	often = got.runs;
	ok("standard: short pulses, as before", got.shortest < 15, got.shortest);
	run(",\"onoff_min\":15", 9, 0, 0);
	ok("at least 15 minutes: no shorter run", got.shortest >= 14.8, got.shortest);
	ok("at least 15 minutes: no shorter pause", got.rest >= 14.8, got.rest);
	ok("at least 15 minutes: a lower target lets the run finish", got.lower, got.lower);
	ok("at least 15 minutes: switching off ends it at once", got.lower && got.off, got.off);
	ok("at least 15 minutes: fewer starts", got.runs < often, got.runs);
	ok("at least 15 minutes: not too cold by day", got.low > 19.2, got.low);
	ok("at least 15 minutes: not too warm by day", got.high < 20.9, got.high);
	run(",\"onoff_min\":15", 6, 1, 0);
	ok("OpenTherm: the setting does nothing to the flow rule", got.by_flow && !got.pulse, got.by_flow);

	run(",\"only_switch\":true", 9, 0, 0);
	ok("something else decides: no pulses", !got.pulse && !got.by_flow, got.pulse);
	ok("something else decides: no early start", got.pre == 0, got.pre);
	ok("something else decides: nothing learned", !got.learned && got.offset == 0, got.learned);
	/* switched on later: what was learned does not hold the heat back */
	run("", 9, 0, 0);
	often = got.learned;
	run(",\"only_switch\":true", 9, 0, 1);
	ok("something else decides: no stop for the after-heat", often > 3 && got.runs && !got.lag, got.lag);
	return bad;
}
