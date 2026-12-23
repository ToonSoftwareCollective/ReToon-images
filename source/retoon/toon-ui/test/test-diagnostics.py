# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path
from test_support import run
source=(Path(__file__).parent/'../src/diagnostics.c').resolve()
code=r"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#define TOON_LOG_MAIN
#define LOG_CONF "fixture.conf"
#define LOG_PATH "fixture.log"
#define main diagnostics_main
"""+'#include "'+str(source)+'"\n#undef main\n'+r"""
static void input(const char*text){FILE*f=fopen("input","w");assert(f);fputs(text,f);fclose(f);assert(freopen("input","r",stdin));}
static void config(const char*mode,int port){FILE*f=fopen(LOG_CONF,"w");fprintf(f,"mode=%s\nhost=127.0.0.1\nport=%d\n",mode,port);fclose(f);}
int main(void){
 char dir[]="/tmp/diagnostics-test.XXXXXX";assert(mkdtemp(dir));assert(!chdir(dir));
 config("off",514);input("must not log\n");assert(!diagnostics_main());assert(access(LOG_PATH,F_OK));
 config("local",514);input("picture camera.example: HTTP 404\nhttps://example.invalid/path?secret=hidden\naccess_token=hidden\n");assert(!diagnostics_main());
 char text[8192]={0};FILE*f=fopen(LOG_PATH,"r");assert(f);fread(text,1,sizeof(text)-1,f);fclose(f);assert(strstr(text,"HTTP 404")&&strstr(text,"[URL]")&&!strstr(text,"hidden"));
 struct stat st;assert(!stat(LOG_PATH,&st)&&((st.st_mode&0777)==0600));
 f=fopen(LOG_PATH,"w");for(unsigned i=0;i<LOG_LIMIT-512;i++)fputc('x',f);fclose(f);
 char longline[1800];memset(longline,'z',sizeof(longline));longline[sizeof(longline)-2]='\n';longline[sizeof(longline)-1]=0;input(longline);assert(!diagnostics_main());assert(!stat(LOG_PATH ".1",&st)&&st.st_size<=LOG_LIMIT);assert(!stat(LOG_PATH,&st)&&st.st_size<=LOG_LIMIT);
 int fd=socket(AF_INET,SOCK_DGRAM,0);assert(fd>=0);struct sockaddr_in a={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};assert(!bind(fd,(void*)&a,sizeof(a)));socklen_t n=sizeof(a);assert(!getsockname(fd,(void*)&a,&n));
 config("remote",ntohs(a.sin_port));input("fixture remote message\n");assert(!diagnostics_main());struct timeval timeout={.tv_sec=2};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));memset(text,0,sizeof(text));assert(recv(fd,text,sizeof(text)-1,0)>0);assert(strstr(text,"fixture remote message")&&!strncmp(text,"<14>",4));close(fd);
 unlink(LOG_CONF);unlink(LOG_PATH);unlink(LOG_PATH ".1");unlink("input");chdir("/");rmdir(dir);
 puts("ok: logging off, bounded local rotation/private mode, redaction and UDP syslog");
}
"""
run(code)
