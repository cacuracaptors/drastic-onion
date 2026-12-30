/* medep WAIT SECS SAIDA: como mede, mas conta as imagens NOVAS, na tela toda e so na principal (fora dos quatro cantos, onde fica a segunda tela), (o conteudo mudou), por blocos de 60 quadros do contador do jogo; vale para qualquer DraStic */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <dirent.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static int pid(void){DIR*d=opendir("/proc");struct dirent*e;int p=0;char f[64],b[64];while((e=readdir(d))){if(e->d_name[0]<'1'||e->d_name[0]>'9')continue;snprintf(f,64,"/proc/%s/comm",e->d_name);FILE*g=fopen(f,"r");if(!g)continue;b[0]=0;fgets(b,64,g);fclose(g);if(!strcmp(b,"drastic\n"))p=atoi(e->d_name);}closedir(d);return p;}
int main(int c,char**v){int p=0,i,fb=open("/dev/fb0",O_RDWR),m;char f[64];double t0,t,tb,wait=atof(v[1]),secs=atof(v[2]);unsigned long long n0,n,nb;struct fb_var_screeninfo s;struct fb_fix_screeninfo x;unsigned y=~0u,h,lh=0,fl=0,nw=0,bf=0,bn=0,hp,lhp=0,np=0,bp=0,nv=0,dif;static unsigned ult[384],at[384];FILE*o=fopen(v[3],"w");
for(i=0;i<600&&!(p=pid());i++)usleep(100000);if(!p)return 1;snprintf(f,64,"/proc/%d/mem",p);m=open(f,O_RDONLY);if(m<0)return 2;
for(i=0;i<600;i++){n=0;if(pread(m,&n,8,0x083f4000)==8&&n>30)break;usleep(100000);}
usleep((unsigned)(wait*1e6));ioctl(fb,FBIOGET_FSCREENINFO,&x);unsigned char*M=mmap(0,x.smem_len,PROT_READ,MAP_SHARED,fb,0);if(M==MAP_FAILED)return 3;
pread(m,&n0,8,0x083f4000);nb=n0;t0=tb=now();
while((t=now())<t0+secs){if(ioctl(fb,FBIOGET_VSCREENINFO,&s)==0&&s.yoffset!=y){y=s.yoffset;fl++;bf++;for(dif=h=hp=0,i=0;i<384;i++){unsigned px=13+(i%24)*26,py=10+(i/24)*28,w;int canto=(px<176||px>=464)&&(py<134||py>=346);unsigned q=(y+10+(i/24)*28)*x.line_length+(13+(i%24)*26)*4;if(q+4<=x.smem_len){w=*(volatile unsigned*)(M+q)&0xffffff;h=h*31+w;if(!canto){int c0,z;hp=hp*31+w;for(c0=0;c0<24;c0+=8){z=(int)(w>>c0&255)-(int)(ult[i]>>c0&255);if(z>16||z<-16)break;}if(c0<24)dif++;at[i]=w;}}}if(h!=lh){nw++;bn++;}lh=h;if(dif){nv++;memcpy(ult,at,sizeof ult);}if(hp!=lhp){np++;bp++;}lhp=hp;}
if(pread(m,&n,8,0x083f4000)!=8)break;
if(n>=nb+60){fprintf(o,"%llu %.3f %u %u %u\n",nb,(n-nb)/(t-tb)/59.8261*100,(unsigned)(bf/(t-tb)*10+.5),(unsigned)(bn/(t-tb)*10+.5),(unsigned)(bp/(t-tb)*10+.5));nb=n;tb=t;bf=bn=bp=0;}
usleep(1000);}
t=now()-t0;fclose(o);printf("%.1f s: velocidade %.1f%%, trocas %.1f/s, imagens novas %.1f/s, so a tela principal %.1f/s, com mudanca visivel %.1f/s\n",t,(n-n0)/t/59.8261*100,fl/t,nw/t,np/t,nv/t);return 0;}
