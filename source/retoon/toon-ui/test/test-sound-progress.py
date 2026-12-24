# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path
from test_support import function,run
s=(Path(__file__).parent/'../../toon-sound/src/toon-sound.c').read_text()
run(r"""
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <setjmp.h>
#define OFF_SND_RD 0xb8
#define OFF_SND_WR 0xb4
#define SND_SIZE 4096u
static volatile uint32_t mem[64],*mb=mem;static volatile uint8_t bytes[4096],*ring=bytes;
static uint32_t wr;static uint64_t clock_ms;static jmp_buf failed;
static uint64_t monotonic_ms(void){return clock_ms;}
static void die(const char*s,const char*a){longjmp(failed,1);}
static int pause_us(unsigned n){clock_ms+=n/1000;return 0;}
#define usleep pause_us
"""+function(s,'wait_progress')+function(s,'m4_put')+r"""
int main(void){
 uint32_t old=0;uint64_t since=0;clock_ms=1999;wait_progress(&old,&since);
 clock_ms=2000;if(!setjmp(failed)){wait_progress(&old,&since);assert(!"must time out");}
 mb[OFF_SND_RD/4]=1;wait_progress(&old,&since);assert(old==1&&since==2000);
 wr=0;mb[OFF_SND_RD/4]=0;m4_put(123);assert(wr==1&&bytes[0]==123);
 wr=SND_SIZE-1;clock_ms=0;if(!setjmp(failed)){m4_put(123);assert(!"full stopped ring must time out");}
 assert(clock_ms>=2000&&clock_ms<2100);
 puts("ok: audio stall timeout, progress resets deadline, normal ring write");
}
""")
