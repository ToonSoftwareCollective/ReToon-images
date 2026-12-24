// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
/* Optional screen diagnostics. The writer never waits for disk, DNS or syslog. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netdb.h>
#ifndef LOG_CONF
#define LOG_CONF "/mnt/data/toon-os/config/logging.conf"
#endif
#ifndef LOG_PATH
#define LOG_PATH "/tmp/retoon-diagnostics.log"
#endif
#define LOG_LIMIT (256u * 1024u)

static void log_config(char mode[16], char host[254], char port[8])
{
	FILE *f = fopen(LOG_CONF, "r"); char line[320];
	strcpy(mode, "off"); host[0] = 0; strcpy(port, "514");
	while (f && fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (!strncmp(line,"mode=",5)) snprintf(mode,16,"%.15s",line+5);
		else if (!strncmp(line,"host=",5)) snprintf(host,254,"%.253s",line+5);
		else if (!strncmp(line,"port=",5)) snprintf(port,8,"%.7s",line+5);
	}
	if (f) fclose(f);
}
#ifndef TOON_LOG_MAIN
void diagnostics_start(void)
{
	char mode[16],host[254],port[8]; int p[2]; pid_t pid;
	log_config(mode,host,port);
	if (strcmp(mode,"local") && strcmp(mode,"remote")) return;
	if (pipe2(p,O_CLOEXEC)) return;
	pid=fork();
	if (!pid) {
		pid_t child=fork();
		if (child<0) _exit(1);
		if (child) _exit(0);
		setsid(); dup2(p[0],0); close(p[0]); close(p[1]);
		int null=open("/dev/null",O_RDWR); if(null>=0){dup2(null,1);dup2(null,2);close(null);}
		execl("/usr/bin/toon-log","toon-log",(char*)NULL); _exit(127);
	}
	close(p[0]);
	if(pid<0){close(p[1]);return;}
	while(waitpid(pid,NULL,0)<0 && errno==EINTR) {}
	fcntl(p[1],F_SETFL,O_NONBLOCK); dup2(p[1],1); dup2(p[1],2); close(p[1]);
	setvbuf(stdout,NULL,_IOLBF,0);setvbuf(stderr,NULL,_IONBF,0);
	setenv("RETOON_DIAGNOSTICS","1",1);
}
#else
static int remote_socket(const char *host,const char *port)
{
	struct addrinfo hints={.ai_socktype=SOCK_DGRAM},*list=NULL,*a;int fd=-1;
	if(getaddrinfo(host,port,&hints,&list))return -1;
	for(a=list;a;a=a->ai_next){
		fd=socket(a->ai_family,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
		if(fd<0)continue;
		if(!connect(fd,a->ai_addr,a->ai_addrlen))break;
		close(fd);fd=-1;
	}
	freeaddrinfo(list);return fd;
}
/* Never persist signed URLs, credentials or authorization headers. */
static void redact(char *line)
{
	if(strcasestr(line,"authsig")||strcasestr(line,"access_token")||
				strcasestr(line,"refresh_token")||strcasestr(line,"password=")||strcasestr(line,"authorization:")){
		strcpy(line,"[credential-bearing diagnostic omitted]");return;
	}
	for(char *p=line;*p;){
		if(!strncmp(p,"http://",7)||!strncmp(p,"https://",8)){
			char *end=p;while(*end&&!isspace((unsigned char)*end))end++;
			memmove(p+5,end,strlen(end)+1);memcpy(p,"[URL]",5);p+=5;
		}else{if((unsigned char)*p<32)*p=' ';p++;}
	}
}
static FILE *open_log(void)
{
	int fd=open(LOG_PATH,O_WRONLY|O_CREAT|O_APPEND|O_CLOEXEC|O_NOFOLLOW,0600);
	if(fd<0)return NULL;
	fchmod(fd,0600);return fdopen(fd,"a");
}
int main(void)
{
	char mode[16],host[254],port[8],line[1024],msg[1200],stamp[40],name[64]="toon";
	FILE *file=NULL;int fd=-1;time_t retry=0;unsigned lines=0;time_t second=0;
	char last[1024]="";
	log_config(mode,host,port);
	if(strcmp(mode,"local")&&strcmp(mode,"remote"))return 0;
	if(!strcmp(mode,"local"))file=open_log();
	gethostname(name,sizeof(name)-1);
	while(fgets(line,sizeof(line),stdin)){
		size_t n=strlen(line);if(n&&line[n-1]!='\n'){int c;while((c=getchar())!='\n'&&c!=EOF){}}
		line[strcspn(line,"\r\n")]=0;
		redact(line);
		/* LVGL prefixes otherwise identical errors with a new tick every time. */
		const char *key=line;
		if(line[0]=='['){const char *end=strchr(line,')');if(end){key=end+1;while(isspace((unsigned char)*key))key++;}}
		if(!strcmp(last,key))continue;
		snprintf(last,sizeof(last),"%s",key);
		time_t now=time(NULL);if(now!=second){second=now;lines=0;}if(++lines>100)continue;
		struct tm t;localtime_r(&now,&t);strftime(stamp,sizeof(stamp),"%b %e %T",&t);
		snprintf(msg,sizeof(msg),"<14>%s %s retoon-ui: %s\n",stamp,name,line);
		if(!strcmp(mode,"local")){
			if(!file)file=open_log();
			if(file){struct stat st;if(!fstat(fileno(file),&st)&&(size_t)st.st_size+strlen(msg)>LOG_LIMIT){
					fclose(file);file=NULL;if(rename(LOG_PATH,LOG_PATH ".1"))continue;file=open_log();
				}
				if(file){fputs(msg,file);fflush(file);}
			}
		}else{
			if(fd<0&&now>=retry){fd=remote_socket(host,port);retry=now+30;}
			if(fd>=0&&send(fd,msg,strlen(msg),MSG_DONTWAIT|MSG_NOSIGNAL)<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK){close(fd);fd=-1;}
		}
	}
	if(file)fclose(file);
	if(fd>=0)close(fd);
	return 0;
}
#endif
