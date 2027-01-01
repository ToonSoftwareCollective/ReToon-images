// SPDX-License-Identifier: GPL-2.0-or-later
/* Physical reset key: ignore taps; hold three seconds for an orderly reboot.
 * Independent of the UI and broker. Never write configuration or force reset.
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#define HOLD_MS 3000
struct hold {
	bool down, armed, fired;
	int64_t since;
};
static volatile sig_atomic_t stopping;
static void stop(int sig) { (void)sig; stopping = 1; }
static int64_t now_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
/* A held key on startup or after lost input must first be released. */
static void reset_hold(struct hold *h, bool down)
{
	*h = (struct hold){ .down = down, .armed = !down };
}
static void key(struct hold *h, int value, int64_t now)
{
	if (value == 0) {
		reset_hold(h, false);
	} else if (value == 1 && !h->down) {
		h->down = true;
		if (h->armed) h->since = now;
	}
}
static bool due(struct hold *h, int64_t now)
{
	if (!h->down || !h->armed || h->fired || now - h->since < HOLD_MS)
		return false;
	h->fired = true;
	return true;
}
static int held(int fd)
{
	unsigned char bits[KEY_MAX / 8 + 1] = {0};
	if (ioctl(fd, EVIOCGKEY(sizeof(bits)), bits) < 0) return -1;
	return !!(bits[KEY_POWER / 8] & (1u << (KEY_POWER % 8)));
}
static int find_key(void)
{
	DIR *dir = opendir("/dev/input");
	struct dirent *entry;
	int found = -1;
	if (!dir) return -1;
	while ((entry = readdir(dir))) {
		char path[300], phys[80] = {0}, name[80] = {0};
		int fd;
		if (strncmp(entry->d_name, "event", 5)) continue;
		snprintf(path, sizeof(path), "/dev/input/%s", entry->d_name);
		fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0) continue;
		if (ioctl(fd, EVIOCGPHYS(sizeof(phys) - 1), phys) >= 0 &&
		    ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0 &&
		    !strcmp(phys, "gpio-keys/input0") &&
		    !strcmp(name, "Toon 2 reset button") && held(fd) >= 0) {
			found = fd;
			break;
		}
		close(fd);
	}
	closedir(dir);
	return found;
}
static void request_reboot(bool dry_run)
{
	pid_t child;
	int status;
	if (access("/run/toon/update.lock", F_OK) == 0) {
		syslog(LOG_NOTICE, "Reboot skipped: firmware update is running; release the button and try again afterwards");
		return;
	}
	if (dry_run) {
		syslog(LOG_NOTICE, "Dry run: three-second hold detected; no reboot requested");
		return;
	}
	syslog(LOG_NOTICE, "Reset button held for three seconds; requesting orderly reboot");
	child = fork();
	if (child == 0) {
		execl("/sbin/reboot", "reboot", (char *)NULL);
		_exit(127);
	}
	if (child < 0) {
		syslog(LOG_ERR, "Cannot start reboot: %m");
		return;
	}
	while (waitpid(child, &status, 0) < 0) {
		if (errno == EINTR) continue;
		syslog(LOG_ERR, "Cannot wait for reboot: %m");
		return;
	}
	if (!WIFEXITED(status) || WEXITSTATUS(status))
		syslog(LOG_ERR, "Reboot command failed; release the button before trying again");
}
static void monitor(int fd, bool dry_run)
{
	struct hold h;
	bool lost = false;
	int down = held(fd);
	if (down < 0) return;
	reset_hold(&h, down);
	syslog(LOG_INFO, "Watching Toon 2 reset button%s", dry_run ? " (dry run)" : "");
	while (!stopping) {
		struct pollfd p = { .fd = fd, .events = POLLIN };
		struct input_event events[16];
		int timeout = -1, result;
		ssize_t n;
		if (h.down && h.armed && !h.fired) {
			int64_t left = HOLD_MS - (now_ms() - h.since);
			timeout = left > 0 ? (int)left : 0;
		}
		result = poll(&p, 1, timeout);
		if (result < 0) {
			if (errno == EINTR) continue;
			break;
		}
		if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
		/* Drain releases before deciding whether the hold has elapsed. */
		while ((n = read(fd, events, sizeof(events))) > 0) {
			if (n % sizeof(events[0])) return;
			for (size_t i = 0; i < (size_t)n / sizeof(events[0]); ++i) {
				struct input_event *e = &events[i];
				if (e->type == EV_SYN && e->code == SYN_DROPPED) {
					lost = true;
					reset_hold(&h, true);
				} else if (lost) {
					if (e->type == EV_SYN && e->code == SYN_REPORT) {
						down = held(fd);
						if (down < 0) return;
						reset_hold(&h, down);
						lost = false;
					}
				} else if (e->type == EV_KEY && e->code == KEY_POWER) {
					if (dry_run && (e->value == 0 || e->value == 1))
						syslog(LOG_NOTICE, "Dry run: reset button %s",
						       e->value ? "pressed" : "released");
					key(&h, e->value, now_ms());
				}
			}
		}
		if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) break;
		if (!stopping && !lost && due(&h, now_ms())) {
			down = held(fd);
			if (down < 0) break;
			if (down) request_reboot(dry_run);
			else reset_hold(&h, false);
		}
	}
}
int main(int argc, char **argv)
{
	bool dry_run = argc == 2 && !strcmp(argv[1], "--dry-run");
	struct sigaction sa = { .sa_handler = stop };
	if (argc > 1 && !dry_run) {
		fprintf(stderr, "Usage: %s [--dry-run]\n", argv[0]);
		return 2;
	}
	sigemptyset(&sa.sa_mask);
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	openlog("toon-buttond", LOG_PID | LOG_PERROR, LOG_DAEMON);
	while (!stopping) {
		int fd = find_key();
		if (fd >= 0) {
			monitor(fd, dry_run);
			close(fd);
		}
		if (!stopping) poll(NULL, 0, 5000);
	}
	closelog();
	return 0;
}
