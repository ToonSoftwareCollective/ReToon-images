# SPDX-License-Identifier: GPL-2.0-or-later
"""Check both production readers, including large filesystems and failed reads."""
from pathlib import Path
from test_support import function, run

root = Path(__file__).resolve().parents[3] / 'retoon'
mqtt = (root / 'toon-hub/src/toon-mqttd.c').read_text(encoding='utf-8')
api = (root / 'toon-ui/src/toon-api.c').read_text(encoding='utf-8')
head = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>
#define NONE "None"
static struct statvfs sample;
static int failed;
static char status_json[256];
static int sample_read(const char *path, struct statvfs *out)
{
    assert(!strcmp(path, "/mnt/data"));
    *out = sample;
    return failed;
}
#define statvfs(path, out) sample_read(path, out)
'''
source = head + function(mqtt, 'storage_value')
source += '#define printf(...) snprintf(status_json, sizeof(status_json), __VA_ARGS__)\n'
source += function(api, 'storage_status') + '#undef printf\n'
source += r'''
static void check(const char *free_mib, const char *used_pct)
{
    char value[112], expected[256];
    storage_value("data_free", value, sizeof(value));
    assert(!strcmp(value, free_mib));
    storage_value("data_used", value, sizeof(value));
    assert(!strcmp(value, used_pct));
    storage_status();
    if (!strcmp(free_mib, NONE))
        snprintf(expected, sizeof(expected), ",\"data_free_mib\":null,\"data_used_pct\":null");
    else
        snprintf(expected, sizeof(expected), ",\"data_free_mib\":%s,\"data_used_pct\":%s", free_mib, used_pct);
    assert(!strcmp(status_json, expected));
}
int main(void)
{
    sample.f_blocks = 25600;
    sample.f_frsize = 4096;
    sample.f_bavail = sample.f_bfree = 12800;
    check("50.00", "50.0");
    sample.f_bfree = 15360; /* Reserved space is unavailable, but not allocated. */
    check("50.00", "40.0");
    sample.f_bavail = sample.f_bfree = 0;
    check("0.00", "100.0");
    sample.f_bavail = sample.f_bfree = sample.f_blocks;
    check("100.00", "0.0");
    /* Multiplication must not overflow 32-bit intermediates on either Toon. */
    sample.f_blocks = 1073741824;
    sample.f_bavail = sample.f_bfree = 805306368;
    check("3145728.00", "25.0");
    failed = -1;
    check(NONE, NONE);
    failed = 0;
    sample.f_bavail = sample.f_blocks + 1;
    check(NONE, NONE);
    sample.f_blocks = 0;
    check(NONE, NONE);
    sample.f_blocks = sample.f_bfree = sample.f_bavail;
    sample.f_frsize = 0;
    check(NONE, NONE);
    puts("ok: API/MQTT agree for normal, empty, full, large, failed and invalid filesystem readings");
}
'''
run(source)
