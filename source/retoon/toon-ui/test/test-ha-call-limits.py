# SPDX-License-Identifier: GPL-2.0-or-later
import os
from pathlib import Path
from test_support import function,run
s=(Path(__file__).parent/'../src/apps.c').read_text();q=Path(os.environ['QUICKJS_DIR'])
head=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cjson/cJSON.h>
#include "quickjs.h"
#define APP_MAX_CALLS 16u
#define ALL_MAX_CALLS 64u
#define CALL_DATA_MAX (64u<<10)
#define APP_CALL_BYTE_BUDGET (1u<<20)
#define ALL_CALL_BYTE_BUDGET (4u<<20)
static size_t pending_call_bytes;
#define CALL_HOLD_MS 60000u
struct app{JSContext*ctx;cJSON*manifest;unsigned pending_calls;size_t pending_call_bytes;};
static struct app*app_of(JSContext*c){return JS_GetContextOpaque(c);}
static bool ready,send_ok=true,fail_alloc;static uint32_t clock_ms;static unsigned pending_calls;
static uint32_t now_ms(void){return clock_ms;}
static bool ha_ready(void){return ready;}
static const char*ha_status(void){return "offline";}
static const char*ha_error(void){return "test error";}
static bool is_local(const char*s){return false;}static bool is_mqtt(const char*s){return false;}
static void ha_call(const char*a,const char*b,const char*c,cJSON*d){cJSON_Delete(d);}
static void*alloc_checked(size_t n,size_t z){return fail_alloc?NULL:calloc(n,z);}
static bool call(struct app*a,JSValue f,int n,const JSValue*v,const char*s){JSValue r=JS_Call(a->ctx,f,JS_UNDEFINED,n,(JSValue*)v);bool ok=!JS_IsException(r);JS_FreeValue(a->ctx,r);return ok;}
static void(*callbacks[64])(cJSON*,void*);static void*users[64];static unsigned sent;
static bool ha_request(cJSON*o,void(*cb)(cJSON*,void*),void*u){cJSON_Delete(o);if(!send_ok)return false;callbacks[sent]=cb;users[sent++]=u;return true;}
"""
struct=s[s.index('struct ha_wait {'):s.index('static struct ha_wait *held')]
code=head+struct+'static struct ha_wait *held,**held_tail=&held;\n'
for name in ['call_uncharge','call_release','service_allowed','settle','call_reject','on_call_result','call_send','held_poll']:
 code+=function(s,name)
code+='#define calloc alloc_checked\n'+function(s,'js_call')+'\n#undef calloc\n'
code+=r"""
static void invoke(JSContext*c,int n){char js[180];snprintf(js,sizeof(js),"for(let i=0;i<%d;i++)call('weather.get_forecasts',{}).catch(()=>{});",n);JSValue r=JS_Eval(c,js,strlen(js),"test",JS_EVAL_TYPE_GLOBAL);assert(!JS_IsException(r));JS_FreeValue(c,r);}
int main(void){
 JSRuntime*rt=JS_NewRuntime();struct app apps[5]={0};
 for(int i=0;i<5;i++){apps[i].ctx=JS_NewContext(rt);apps[i].manifest=cJSON_Parse("{\"services\":[\"weather.get_forecasts\"]}");JS_SetContextOpaque(apps[i].ctx,&apps[i]);JSValue g=JS_GetGlobalObject(apps[i].ctx);JS_SetPropertyStr(apps[i].ctx,g,"call",JS_NewCFunction(apps[i].ctx,js_call,"call",3));JS_FreeValue(apps[i].ctx,g);}
 for(int i=0;i<4;i++){invoke(apps[i].ctx,32);assert(apps[i].pending_calls==16);}assert(pending_calls==64);
 invoke(apps[4].ctx,1);assert(!apps[4].pending_calls&&pending_calls==64);
 clock_ms=CALL_HOLD_MS;held_poll();assert(!pending_calls&&!held&&!pending_call_bytes);
 ready=true;invoke(apps[0].ctx,8);assert(sent==8&&pending_calls==8);for(unsigned i=0;i<sent;i++)callbacks[i](NULL,users[i]);assert(!pending_calls);
 JSValue large=JS_Eval(apps[0].ctx,"call('weather.get_forecasts',{text:'x'.repeat(65537)})",strlen("call('weather.get_forecasts',{text:'x'.repeat(65537)})"),"test",JS_EVAL_TYPE_GLOBAL);assert(JS_IsException(large));JS_FreeValue(apps[0].ctx,JS_GetException(apps[0].ctx));
 send_ok=false;invoke(apps[0].ctx,1);assert(!pending_calls);
 fail_alloc=true;invoke(apps[0].ctx,1);assert(!pending_calls);fail_alloc=false;
 JSContext*ctx;while(JS_ExecutePendingJob(rt,&ctx)>0){}
 for(int i=0;i<5;i++){cJSON_Delete(apps[i].manifest);JS_FreeContext(apps[i].ctx);}JS_FreeRuntime(rt);
 puts("ok: per-app/global call limits, offline expiry, completion, send failure and OOM release");
}
"""
os.environ['CFLAGS']=os.environ.get('CFLAGS','')+' -I'+str(q)
run(code,[str(q/'libquickjs.a'),'-lcjson','-lm','-ldl','-lpthread'])
