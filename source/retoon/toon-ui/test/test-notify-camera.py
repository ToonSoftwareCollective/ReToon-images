# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise notification camera ownership and lifecycle without a live camera."""
from pathlib import Path
from test_support import function, run

root = Path(__file__).parent / '../src'
a = (root / 'apps.c').read_text(encoding='utf-8')
n = (root / 'notify.c').read_text(encoding='utf-8')
head = r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <cjson/cJSON.h>
#define LV_CLAMP(lo,x,hi) ((x)<(lo)?(lo):(x)>(hi)?(hi):(x))
#define LV_IMAGE_ALIGN_CENTER 0
#define LV_OBJ_FLAG_HIDDEN 1
#define LV_EVENT_DELETE 0
#define LV_OPA_COVER 255
#define C_MUTED 0
#define C_CARD_HI 0
#define PIC_KEEP_MS 60000
#define PIC_RETRY_MS 5000
#define ALL_MAX_PICTURES 64u
#define MAX_BUTTONS 3
typedef void (*notify_cb)(void *, const char *, const char *);
struct app {cJSON *manifest;};struct request {int unused;};
struct gif_frames {int n,w,h;uint8_t **px;uint32_t *delay;};
typedef struct {int unused;} lv_draw_buf_t;
typedef struct object {bool hidden;const char *text;void *user;struct object *next;} lv_obj_t;
typedef struct {void *user;} lv_event_t;
static lv_obj_t *objects;
static uint32_t clock_ms=10000;
static unsigned fetched,closed,freed;
static bool shown=true;
static void *f_body;
static uint32_t now_ms(void){return clock_ms;}
static const char *tr(const char *s){return s;}
static int lv_color_hex(int c){return c;}
static lv_obj_t *lv_image_create(lv_obj_t *parent){(void)parent;lv_obj_t *o=calloc(1,sizeof(*o));assert(o);o->next=objects;objects=o;return o;}
static lv_obj_t *lv_label_create(lv_obj_t *parent){return lv_image_create(parent);}
static void lv_obj_set_size(lv_obj_t *o,int w,int h){}
static void lv_image_set_inner_align(lv_obj_t *o,int a){}
static void lv_label_set_text(lv_obj_t *o,const char *s){o->text=s;}
static void lv_obj_set_style_text_color(lv_obj_t *o,int c,int s){}
static void lv_obj_set_style_text_font(lv_obj_t *o,void *f,int s){}
static void lv_obj_set_style_bg_color(lv_obj_t *o,int c,int s){}
static void lv_obj_set_style_bg_opa(lv_obj_t *o,int c,int s){}
static void lv_obj_center(lv_obj_t *o){}
static void lv_obj_add_flag(lv_obj_t *o,int f){o->hidden=true;}
static void lv_obj_remove_flag(lv_obj_t *o,int f){o->hidden=false;}
static bool lv_obj_has_flag(lv_obj_t *o,int f){return o->hidden;}
static void lv_obj_add_event_cb(lv_obj_t *o,void (*cb)(lv_event_t *),int event,void *u){o->user=u;}
static void *lv_event_get_user_data(lv_event_t *e){return e->user;}
"""
structs = a[a.index('struct pic_use {'):a.index('#define ALL_MAX_PICTURES')]
head += structs + n[n.index('struct note {'):n.index('static struct note *banner;')]
head += r"""
static unsigned decode_jobs;
static unsigned decode_max(void){return 2;}
static void decode_release(size_t n){}
static void gif_free(struct gif_frames *g){memset(g,0,sizeof(*g));}
static void pic_decode_start(struct pic *p,uint8_t *d,size_t n){free(d);p->decoding=false;}
static bool picture_cache_room(const struct pic *p,uint64_t n){return true;}
static void pic_set(struct pic *p,const uint8_t *d,int w,int h){if(!p->buf)p->buf=calloc(1,sizeof(*p->buf));}
static void pic_step(struct pic *p,uint32_t now){}
static bool pic_shown(const struct pic *p){return shown && p->uses;}
static void request_free(struct request *r){closed++;free(r);}
static void pic_fetch(struct pic *p){fetched++;p->loading=true;if(p->stream)p->req=calloc(1,sizeof(*p->req));}
static void pic_free(struct pic *p){struct pic **q=&pics;while(*q!=p)q=&(*q)->next;*q=p->next;free(p->buf);free(p->camera);free(p->url);free(p);freed++;}
"""
code = head + function(n, 'camera_options')
code += function(a, 'camera_allowed') + function(a, 'app_note_ok')
code += function(a, 'on_pic_delete')
code += r"""
static int allocation, fail_at;
static void *checked_calloc(size_t n,size_t size){return ++allocation==fail_at?NULL:calloc(n,size);}
static char *checked_strdup(const char *s){return ++allocation==fail_at?NULL:strdup(s);}
#define calloc checked_calloc
#define strdup checked_strdup
"""
code += function(a, 'apps_camera_picture')
code += '\n#undef calloc\n#undef strdup\n' + function(a, 'pic_poll')
code += r"""
static struct note options(const char *json){struct note n={0};cJSON *o=cJSON_Parse(json);assert(o);camera_options(&n,o);cJSON_Delete(o);return n;}
static void dispose(lv_obj_t *o){lv_event_t e={o->user};on_pic_delete(&e);pic_poll();}
static void complete(struct pic *p){p->loading=false;p->decoding=false;p->got=clock_ms;p->px=calloc(1,4);p->pw=p->ph=1;pic_poll();}
int main(void){
 struct app app={.manifest=cJSON_Parse("{\"cameras\":[\"camera.test\"]}")};
 const char *allowed="{\"camera\":\"camera.test\",\"stream\":true}";
 const char *denied="{\"camera\":\"camera.other\",\"stream\":true}";
 assert(app_note_ok(&app,allowed,strlen(allowed)));assert(!app_note_ok(&app,denied,strlen(denied)));cJSON_Delete(app.manifest);
 struct note n=options("{}");assert(!n.stream&&!n.every&&n.fps==2);
 n=options("{\"stream\":true,\"every\":5,\"fps\":99}");assert(n.stream&&!n.every&&n.fps==10);
 n=options("{\"every\":1,\"fps\":-2}");assert(n.every==2&&n.fps==1);
 n=options("{\"every\":1e100}");assert(n.every==3600);
 n=options("{\"every\":-1,\"fps\":\"bad\",\"stream\":\"true\"}");assert(!n.every&&n.fps==2&&!n.stream);
 assert(!apps_camera_picture(NULL,"camera.bad/path",320,180,false,2,0));
 assert(!apps_camera_picture(NULL,"sensor.wrong",320,180,false,2,0));
 for(int i=1;i<=4;i++){allocation=0;fail_at=i;assert(!apps_camera_picture(NULL,"camera.test",320,180,true,2,0));assert(!pics);}fail_at=0;
 lv_obj_t *snap=apps_camera_picture(NULL,"camera.test",320,180,false,2,0);struct pic *sp=pics;
 assert(sp->brief&&!sp->stream&&!sp->every&&fetched==1);complete(sp);clock_ms+=10000;pic_poll();assert(fetched==1);
 lv_obj_t *live=apps_camera_picture(NULL,"camera.test",320,180,true,3,2);struct pic *lp=pics;
 assert(lp!=sp&&lp->stream&&!lp->every&&lp->fps==3&&!sp->stream);assert(fetched==1);
 pic_poll();assert(fetched==2&&lp->req); // stream starts only when visible
 lp->px=calloc(1,4);lp->pw=lp->ph=1;pic_poll();assert(lp->buf&&!lp->failed&&lp->uses->note->hidden);
 lp->failed=true;pic_poll();assert(!lp->uses->note->hidden&&!strcmp(lp->uses->note->text,"Picture may be out of date"));
 lp->px=calloc(1,4);pic_poll();assert(!lp->failed&&lp->uses->note->hidden);
 shown=false;pic_poll();assert(closed==1&&!lp->req&&!lp->loading);shown=true;pic_poll();assert(fetched==3);
 dispose(live);assert(closed==2&&freed==1&&pics==sp);dispose(snap);assert(!pics&&freed==2);
 lv_obj_t *periodic=apps_camera_picture(NULL,"camera.test",320,180,false,2,2);struct pic *pp=pics;complete(pp);
 unsigned before=fetched;clock_ms+=1999;pic_poll();assert(fetched==before);clock_ms++;pic_poll();assert(fetched==before+1);
 complete(pp);pp->failed=true;pp->got=clock_ms;before=fetched;clock_ms+=4999;pic_poll();assert(fetched==before);clock_ms++;pic_poll();assert(fetched==before+1);complete(pp);
 dispose(periodic);assert(!pics);
 for(int i=0;i<100;i++){lv_obj_t *o=apps_camera_picture(NULL,"camera.test",320,180,true,2,0);assert(o);pic_poll();dispose(o);assert(!pics);}
 struct pic limit={0};pics=&limit;struct pic nodes[63]={0};struct pic *tail=&limit;for(int i=0;i<63;i++){tail->next=&nodes[i];tail=&nodes[i];}
 assert(!apps_camera_picture(NULL,"camera.test",320,180,true,2,0));pics=NULL;
 while(objects){lv_obj_t *o=objects;objects=o->next;free(o);}
 puts("ok: defaults/bounds, isolated popup cameras, snapshot/MJPEG/refresh, stale/recovery, hidden/closed stream cleanup, retry and picture limit");
}
"""
run(code, ['-lcjson', '-lpthread'])
