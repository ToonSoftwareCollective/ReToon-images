// SPDX-License-Identifier: GPL-2.0-or-later
/* cc -Wall -Wextra -Werror tests/button-hold.c -o /tmp/button-hold && /tmp/button-hold
 * The reboot path is intercepted: safe to run on the build host or a Toon.
 */
#include <assert.h>
#include <errno.h>
#include <sys/types.h>
#include <syslog.h>
#include <unistd.h>
static int update_busy, reboot_attempts;
/* Simulated reboot failures must not appear as real errors in syslog. */
static void test_syslog(int priority, const char *format, ...)
{
	(void)priority; (void)format;
}
static int test_access(const char *path, int mode)
{
	(void)path; (void)mode;
	return update_busy ? 0 : -1;
}
static pid_t test_fork(void)
{
	reboot_attempts++;
	errno = EAGAIN;
	return -1; /* Never execute a real reboot in these tests. */
}
#define access test_access
#define fork test_fork
#define syslog test_syslog
#define main buttond_main
#include "../src/toon-buttond.c"
#undef main
#undef fork
#undef syslog
#undef access

int main(void)
{
	struct hold h;
	reset_hold(&h, false);
	assert(!due(&h, 100000));
	key(&h, 1, 1000);
	assert(!due(&h, 3999));
	key(&h, 0, 3999); /* A release just before the threshold cancels. */
	assert(!due(&h, 4000));
	key(&h, 1, 7000);
	key(&h, 2, 8000); /* Auto-repeat neither restarts nor triggers a hold. */
	key(&h, 1, 9000); /* Duplicate presses do not restart the timer. */
	assert(!due(&h, 9999));
	assert(due(&h, 10000));
	assert(!due(&h, 50000)); /* Exactly once per hold. */
	key(&h, 0, 50001);
	key(&h, 1, 60000);
	assert(due(&h, 63000)); /* Release rearms. */
	reset_hold(&h, true); /* Held at service startup or after SYN_DROPPED. */
	key(&h, 1, 100000);
	key(&h, 2, 101000);
	assert(!due(&h, 200000));
	key(&h, 0, 200001);
	key(&h, 1, 210000);
	assert(due(&h, 213000));
	reset_hold(&h, false);
	key(&h, 1, 300000);
	reset_hold(&h, true); /* Lost input cancels an already running hold. */
	assert(!due(&h, 400000));
	update_busy = 1;
	request_reboot(false);
	assert(reboot_attempts == 0);
	update_busy = 0;
	request_reboot(true);
	assert(reboot_attempts == 0);
	request_reboot(false);
	assert(reboot_attempts == 1);
	puts("button hold timing, cancellation, rearming, startup/lost input, update guard and dry run: PASS");
	return 0;
}
