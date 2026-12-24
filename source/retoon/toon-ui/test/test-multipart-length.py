# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path
from test_support import function, run
s=(Path(__file__).parent/'../src/apps.c').read_text()
run(r"""
#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#define STREAM_MAX (3 << 20)
"""+function(s,'part_length')+r"""
static long parse(const char*s){return part_length(s,strlen(s));}
int main(void){
 assert(parse("Content-Length: 42\r\n")==42);
 assert(parse("content-length: 3145728\r\n")==STREAM_MAX);
 assert(parse("Content-Length: 3145729")==STREAM_MAX+1L);
 assert(parse("Content-Length: 9999999999999999999999999999999999999999999999")==STREAM_MAX+1L);
 assert(parse("Content-Length: -1")==-1);assert(parse("Content-Type: image/jpeg")==-1);
 assert(parse("Content-Length:")==-1);assert(parse("Content-Length: 0")==0);
 puts("ok: multipart length boundaries, long digits, missing/truncated header");
}
""")
