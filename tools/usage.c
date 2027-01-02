// What launchers use up. Usage: usage RUNS XSERVER_PID name=command[,args] ...
// "open" is start, wait for the picture, Escape. "search" also presses "s" first. CPU is the kernel's own nanosecond
// count for the launcher (with all its helpers, whether it waited for them or not) and, separately, for the display server.
// An argument "@NAME:VALUE" sets a variable. HOLD=1 presses a shortcut key grabbed by another program, as i3 does, and lets go of it 80 ms
// after the launch. OPEN_ONLY=1 skips the search and the idle minute.
#define _GNU_SOURCE
#include <xcb/xcb.h>
#include <xcb/xtest.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <sys/prctl.h>
#include <errno.h>
#include <sys/time.h>
static xcb_connection_t*c;static xcb_window_t root;static int xp;
static void key(int k){xcb_test_fake_input(c,XCB_KEY_PRESS,k,0,root,0,0,0);xcb_test_fake_input(c,XCB_KEY_RELEASE,k,0,root,0,0,0);xcb_flush(c);}
static double sched(int p){char f[64];snprintf(f,64,"/proc/%d/schedstat",p);FILE*h=fopen(f,"r");double t=0;if(h){if(fscanf(h,"%lf",&t)!=1)t=0;fclose(h);}return t/1e3;}
static long field1(int p,const char*file,const char*k){char f[64],l[512];snprintf(f,64,"/proc/%d/%s",p,file);FILE*h=fopen(f,"r");long v=-1;while(h&&fgets(l,512,h))if(!strncmp(l,k,strlen(k))){v=atol(l+strlen(k));break;}if(h)fclose(h);return v;}
extern char**environ;static char*envs[16][200];
/* The same summed over the program and its children. */
static long field(int p,const char*file,const char*k){long v=field1(p,file,k);char f[64],l[256];snprintf(f,64,"/proc/%d/task/%d/children",p,p);FILE*h=fopen(f,"r");if(h&&fgets(l,256,h))for(char*t=strtok(l," ");t;t=strtok(0," ")){long c=field1(atoi(t),file,k);if(c>0)v+=c;}if(h)fclose(h);return v;}
static int cmp(const void*a,const void*b){double x=*(double*)a-*(double*)b;return x<0?-1:x>0;}
int main(int ac,char**av){int runs=atoi(av[1]),nc=ac-3;xp=atoi(av[2]);c=xcb_connect(0,0);root=xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;fcntl(xcb_get_file_descriptor(c),F_SETFD,FD_CLOEXEC);
 char*name[16],*args[16][8];static double v[4][16][5000];double mem[16][6]={0},idle[16][3]={0};
 for(int i=0;i<nc;i++){char*e=strchr(av[i+3],'=');*e=0;name[i]=av[i+3];int k=0;int m=0;for(char**q=environ;*q;q++)envs[i][m++]=*q;for(char*t=strtok(e+1,",");t;t=strtok(0,",")){if(*t=='@'){char*z=strchr(t,':');*z='=';for(int j=0;j<m;j++)if(!strncmp(envs[i][j],t+1,z-t)){envs[i][j]=envs[i][--m];}envs[i][m++]=t+1;}else args[i][k++]=t;}args[i][k]=0;envs[i][m]=0;}
 static struct rusage was;prctl(PR_SET_CHILD_SUBREAPER,1);int nul=open("/dev/null",O_WRONLY|O_CLOEXEC);dup2(nul,2);long bad=0;
 int hold=getenv("HOLD")!=0;if(hold)xcb_grab_key(c,1,root,XCB_MOD_MASK_ANY,96,XCB_GRAB_MODE_ASYNC,XCB_GRAB_MODE_ASYNC),xcb_flush(c);
 for(int r=-1;r<runs;r++)for(int o=0;o<nc;o++)for(int s=0;s<(getenv("OPEN_ONLY")?1:2);s++){int w=(o+(r<0?0:r))%nc;if(hold){xcb_test_fake_input(c,2,96,0,root,0,0,0);xcb_flush(c);usleep(3000);}double x0=sched(xp);pid_t p=vfork();if(!p){execvpe(args[w][0],args[w],envs[w]);_exit(127);}
  if(hold){usleep(80000);xcb_test_fake_input(c,3,96,0,root,0,0,0);xcb_flush(c);}
  usleep(r<0?600000:args[w][1]?90000:14000);if(s){key(39);usleep(args[w][1]?20000:6000);}
  if(r<0){long*m;(void)m;double*q=mem[w];if(s==0||1){int b=s*3;q[b]=field(p,"smaps_rollup","Pss_Anon:");q[b+1]=field(p,"smaps_rollup","Pss:");q[b+2]=field(p,"status","VmPTE:");}
   if(!s&&!getenv("OPEN_ONLY")){long a=field(p,"status","voluntary_ctxt_switches:");double t=sched(p),x=sched(xp);sleep(IDLE);idle[w][0]=(field(p,"status","voluntary_ctxt_switches:")-a)*60./IDLE;idle[w][1]=(sched(p)-t)*60/IDLE;idle[w][2]=(sched(xp)-x)*60/IDLE;}}
  key(9);int st,other;struct rusage u,z;wait4(p,&st,0,0);while(waitpid(-1,&other,0)>0||errno==EINTR);getrusage(RUSAGE_CHILDREN,&z);u=z;timersub(&z.ru_utime,&was.ru_utime,&u.ru_utime);timersub(&z.ru_stime,&was.ru_stime,&u.ru_stime);was=z;if(st)bad++;usleep(4000);
  if(r>=0){v[s*2][w][r]=(u.ru_utime.tv_sec+u.ru_stime.tv_sec)*1e6+u.ru_utime.tv_usec+u.ru_stime.tv_usec;v[s*2+1][w][r]=sched(xp)-x0;}}
 printf("%-12s| open: own us  server us | +search: own us  server us | memory KB: own  with shared  tables | after a search: own | idle, per minute: wakeups  own us  server us\n","");
 for(int w=0;w<nc;w++){for(int m=0;m<4;m++)qsort(v[m][w],runs,8,cmp);printf("%-12s|      %7.0f    %7.0f |         %7.0f    %7.0f |          %8.0f  %8.0f  %6.0f |                %8.0f |                   %7.0f  %6.0f     %6.0f\n",name[w],v[0][w][runs/2],v[1][w][runs/2],v[2][w][runs/2],v[3][w][runs/2],mem[w][0],mem[w][1],mem[w][2],mem[w][3],idle[w][0],idle[w][1],idle[w][2]);}
 printf("bad exits: %ld\n",bad);}
