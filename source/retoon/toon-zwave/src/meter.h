/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef METER_H
#define METER_H

/* the readings of meter adapters, taken from the chip's bytes as they pass */
int meter_feed(const unsigned char *buf, int n);
void meter_reload(void);
void meter_write(void);
int meter_any_enabled(void);
int meter_poll_frame(unsigned char *out, int max_len);

#endif
