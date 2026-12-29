# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise the real thermostat's persistence in an isolated directory."""
import os
from pathlib import Path
from test_support import run
src = Path(__file__).resolve().parents[2] / 'toon-boiler/src'
s = (src / 'thermostat.c').read_text(encoding='utf-8')
s = s.replace('#define data_rw()\t0', '#define data_rw() probe_rw()')
s = s.replace('#define data_ro()\t0', '#define data_ro() probe_ro()')
head = r"""
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>
#define TH_TEST 1
#define CONF_FILE "conf.json"
#define SAVE_FILE "state"
#define VENDOR_FILE "vendor.xml"
#define LOG_FILE "changes.log"
#define MEASURE_FILE "measure.csv"
#define REQUEST_FILE "request.run"
#define REQUEST_KEPT "request.kept"
static time_t clock_s=1800000000;
static int fail_once;
static int phase,opened,closed,writes;
static FILE *tracked;
static unsigned warnings;
static void probe_log(int level,const char *format,...){if(level==LOG_WARNING)warnings++;}
static time_t fake_time(time_t *p){if(p)*p=clock_s;return clock_s;}
static int probe_rw(void){opened++;return phase==1;}
static int probe_ro(void){closed++;return phase==8;}
static FILE *probe_open(const char *p,const char *m){if(!strcmp(p,SAVE_FILE ".new")&&!strcmp(m,"w")){writes++;if(phase==2){if(fail_once)phase=0;return NULL;}tracked=fopen(p,m);return tracked;}return fopen(p,m);}
static FILE *probe_mem(char **p,size_t *n){return phase==9?NULL:open_memstream(p,n);}
static size_t probe_write(const void *p,size_t z,size_t n,FILE *f){return fwrite(p,z,phase==3&&f==tracked?n/2:n,f);}
static int probe_flush(FILE *f){return phase==4&&f==tracked?EOF:fflush(f);}
static int probe_sync(int fd){return phase==5?-1:fsync(fd);}
static int probe_close(FILE *f){int bad=f==tracked&&phase==6;if(f==tracked)tracked=NULL;int ret=fclose(f);return bad?EOF:ret;}
static int probe_rename(const char *a,const char *b){return phase==7?-1:rename(a,b);}
#define syslog probe_log
#define time fake_time
#define fopen probe_open
#define open_memstream probe_mem
#define fwrite probe_write
#define fflush probe_flush
#define fsync probe_sync
#define fclose probe_close
#define rename probe_rename
"""
end = r"""
#undef syslog
#undef time
#undef fopen
#undef open_memstream
#undef fwrite
#undef fflush
#undef fsync
#undef fclose
#undef rename
static size_t contents(char *b){FILE*f=fopen(SAVE_FILE,"r");assert(f);size_t n=fread(b,1,8192,f);assert(!ferror(f));fclose(f);return n;}
int main(void){
 char dir[]="/tmp/toon-persist-XXXXXX",before[8192],after[8192];assert(mkdtemp(dir));assert(!chdir(dir));
 th.hvac=1;save();assert(!save_at&&opened==1&&closed==1&&writes==1);
 size_t n=contents(before);assert(th_command("hvac heat"));clock_s+=5;save();assert(!save_at&&opened==1&&writes==1);
 FILE*f=fopen(SAVE_FILE,"a");assert(f);fputs("extra",f);fclose(f);save();assert(writes==2);
 unlink(SAVE_FILE);save();assert(writes==3);
 assert(th_command("target 18"));clock_s+=5;save();assert(hold==1&&!save_at);size_t m=contents(after);assert(n!=m||memcmp(before,after,n));
 for(phase=1;phase<=9;phase++){
  if(phase==8)continue; // saved, but not closed: below
  n=contents(before);th.target+=0.1;save();assert(save_at==clock_s+30);
  m=contents(after);assert(n==m&&!memcmp(before,after,n));
  int fail=phase;phase=0;clock_s+=30;save();assert(!save_at&&!save_close_pending);
  phase=fail;
 }
 phase=0;
 // Another program keeps the partition open for an hour: saved is saved. No
 // warning, no second write, and only now and then a try to close it.
 {
  unsigned w=warnings;int wr=writes,cl=closed;
  th.target=17.5;phase=8;save();n=contents(after);after[n]=0;
  assert(!save_at&&save_close_pending&&strstr(after,"target=17.5\n"));
  for(int i=0;i<360;i++){clock_s+=10;th_tick(0,20,0,1,80,0,0,0);}
  assert(warnings==w&&writes==wr+1&&closed-cl<=8);
  phase=0;for(int i=0;i<61;i++){clock_s+=10;th_tick(0,20,0,1,80,0,0,0);}
  assert(!save_close_pending);cl=closed;
  for(int i=0;i<200;i++){clock_s+=10;th_tick(0,20,0,1,80,0,0,0);}
  assert(closed==cl);
 }
 // The normal tick does not retry early, then retries once when due.
 th.target+=0.1;phase=2;save();phase=0;int previous=writes;
 clock_s+=29;th_tick(0,20,0,1,80,0,0,0);assert(writes==previous&&save_at);
 clock_s++;th_tick(0,20,0,1,80,0,0,0);assert(writes==previous+1&&!save_at);
 // A queued retry still serializes the newest state.
 th.target=20;phase=2;save();th.target=21;phase=0;clock_s+=30;save();assert(!save_at);n=contents(after);after[n]=0;assert(strstr(after,"target=21.0\n"));
 // Shutdown: nothing changed, nothing opened; a kept request closes it again.
 save_at=clock_s;int prior=opened;th_keep();assert(!save_at&&!save_close_pending&&opened==prior);
 req.on=1;prior=closed;th_keep();assert(!save_close_pending&&closed>prior&&!access(REQUEST_KEPT,F_OK));req.on=0;
 // Shutdown with a failure that is gone a second later: saved after all.
 th.target=22.5;save_at=clock_s;phase=2;fail_once=1;th_keep();assert(!save_at&&!phase);n=contents(after);after[n]=0;assert(strstr(after,"target=22.5\n"));
 f=fopen(CONF_FILE,"w");assert(f);fputs("{\"sensor_use\":\"toon\"}",f);fclose(f);prior=opened;
 save_setting("sensor_use",cJSON_CreateString("toon"));assert(opened==prior);
 save_setting("sensor_use",cJSON_CreateString("average"));assert(opened==prior+1);
 assert(warnings>=8);
 unlink(SAVE_FILE);unlink(CONF_FILE);unlink(REQUEST_FILE);unlink(REQUEST_KEPT);assert(!chdir("/tmp"));assert(!rmdir(dir));
 puts("ok: unchanged state/config, hold semantics, missing/external files, eight injected failures, a partition that stays open, retry/latest state and shutdown close");
}
"""
os.environ['CFLAGS'] = os.environ.get('CFLAGS','') + ' -I' + str(src)
run(head + s + end, ['-lcjson','-lm'])
