// Races launchers on $DISPLAY. Usage: bench RUNS name=command [args,comma,separated] ...
// Each run: check the screen area is blank; start it; wait until the first two result rows show exactly the settled pixels; press "s"; wait for
// the settled new rows; press Escape; wait for exit. The server wakes us when pixels change (DAMAGE), so there's
// no polling delay. Time stops only once the right pixels have been read back. A name starting with "!" skips the key test. The order rotates every round.
#define _GNU_SOURCE
#include <xcb/xcb.h>
#include <xcb/xtest.h>
#include <xcb/damage.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/resource.h>
#define MAXC 8
#define MAXR 5000
static xcb_connection_t*c;static xcb_window_t root;static xcb_damage_damage_t dmg;
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
#define X0 724
#define Y0 382
#define RW 210
#define RH 56
#define N (RW*RH*4)
static void grab(unsigned char*o){xcb_get_image_reply_t*r=xcb_get_image_reply(c,xcb_get_image(c,XCB_IMAGE_FORMAT_Z_PIXMAP,root,X0,Y0,RW,RH,0xffffff),0);if(!r){puts("no image");exit(1);}memcpy(o,xcb_get_image_data(r),N);free(r);}
static int same(unsigned char*a,unsigned char*b){for(int i=0;i<N;i+=4)if(a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2])return 0;return 1;}
static void drain(){xcb_generic_event_t*e;while((e=xcb_poll_for_event(c)))free(e);}
static double until(unsigned char*want,double t0){unsigned char b[N];struct pollfd p={xcb_get_file_descriptor(c),POLLIN,0};
 for(;;){double left=2000-(now()-t0);if(left<0)return -1;xcb_generic_event_t*e=xcb_poll_for_event(c);if(!e){poll(&p,1,left);continue;}
  do free(e);while((e=xcb_poll_for_queued_event(c)));grab(b);if(same(b,want))return now()-t0;}}
static void key(int k){xcb_test_fake_input(c,XCB_KEY_PRESS,k,0,root,0,0,0);xcb_test_fake_input(c,XCB_KEY_RELEASE,k,0,root,0,0,0);xcb_flush(c);}
static pid_t start(char**a){pid_t p=vfork();if(!p){execvp(a[0],a);_exit(127);}return p;}
static int cmp(const void*a,const void*b){double x=*(double*)a-*(double*)b;return x<0?-1:x>0;}
static double v[4][MAXC][MAXR];
static FILE*lg;
int main(int ac,char**av){if(getenv("BENCH_LOG")){lg=fopen(getenv("BENCH_LOG"),"we");}int runs=atoi(av[1]),nc=ac-2;c=xcb_connect(0,0);root=xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;
 xcb_prefetch_extension_data(c,&xcb_damage_id);free(xcb_damage_query_version_reply(c,xcb_damage_query_version(c,1,1),0));
 dmg=xcb_generate_id(c);xcb_damage_create(c,dmg,root,XCB_DAMAGE_REPORT_LEVEL_RAW_RECTANGLES);
 char*name[MAXC],*args[MAXC][8];int n[MAXC]={0},bad[MAXC]={0},fd[MAXC];static unsigned char want[2][MAXC][N];
 for(int i=0;i<nc;i++){char*e=strchr(av[i+2],'=');*e=0;name[i]=av[i+2];int k=0;for(char*t=strtok(e+1,",");t;t=strtok(0,","))args[i][k++]=t;args[i][k]=0;}
 fcntl(xcb_get_file_descriptor(c),F_SETFD,FD_CLOEXEC);(void)fd;int er=fcntl(2,F_DUPFD_CLOEXEC,9),nul=open("/dev/null",O_WRONLY|O_CLOEXEC);(void)er;dup2(nul,2);
 for(int r=-2;r<runs;r++)for(int o=0;o<nc;o++){int w=(o+r+2)%nc,k1=name[w][0]!='!';{unsigned char b[N];for(int q=0;;q++){grab(b);int blank=1;for(int i=4;i<N;i+=4)if(memcmp(b,b+i,3))blank=0;if(blank)break;if(q>200){puts("the screen never went blank");exit(1);}usleep(5000);}}
  drain();double t0=now();pid_t p=start(args[w]);double a=0,k=0;
  if(r<0){usleep(700000);grab(want[0][w]);if(k1){key(39);usleep(300000);grab(want[1][w]);}}
  else{a=until(want[0][w],t0);if(lg)fprintf(lg,"%s %.6f %.6f\n",name[w],t0,t0+a);usleep(20000);if(k1){drain();double t1=now();key(39);k=until(want[1][w],t1);usleep(5000);}}
  key(9);int st;struct rusage u;wait4(p,&st,0,&u);
  if(r>=0){if(a<0||k<0||(st&&st!=256))bad[w]++;else{int i=n[w]++;v[0][w][i]=a;v[1][w][i]=k;v[2][w][i]=(u.ru_utime.tv_sec+u.ru_stime.tv_sec)*1e3+(u.ru_utime.tv_usec+u.ru_stime.tv_usec)/1e3;v[3][w][i]=u.ru_maxrss/1024.0;}}
  usleep(15000);}
 const char*what[]={"start to app list on screen (ms)","key press to new results (ms)","CPU time per launch (ms)","peak memory (MB)"};
 for(int m=0;m<4;m++){printf("%s\n",what[m]);for(int w=0;w<nc;w++){int k=n[w];if(!k||(m==1&&name[w][0]=='!'))continue;double*d=v[m][w];qsort(d,k,8,cmp);printf("  %-16s median %7.3f  best 1%% %7.3f  p95 %7.3f  worst %7.3f\n",name[w],d[k/2],d[k/100],d[(int)(k*.95)],d[k-1]);}}
 if(lg)fclose(lg);
 for(int w=0;w<nc;w++)printf("%s: %d good, %d failed, picture %s\n",name[w],n[w],bad[w],same(want[0][w],want[0][0])?"identical to the first":"DIFFERENT");
}
