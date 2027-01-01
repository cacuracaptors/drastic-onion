/* tira grava WAIT SECS OUT : cada imagem nova da tela (80 colunas x 480 linhas, rgb565), com o quadro do jogo
   tira acha IN [max]       : faixas que aparecem e somem (diferentes da imagem de antes e da de depois, que se parecem) numa parte so das linhas
   tira ppm IN n OUT        : a imagem n, esticada 4x na largura */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#define W 80
#define H 480
#define NR 48
typedef struct { unsigned long long q; double t; unsigned short p[H][W]; } img;
static img *R; static volatile unsigned in, out, fim, perdi; static FILE *O;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static int pid(void){DIR*d=opendir("/proc");struct dirent*e;int p=0;char f[300],b[64];while((e=readdir(d))){if(e->d_name[0]<'1'||e->d_name[0]>'9')continue;snprintf(f,300,"/proc/%s/comm",e->d_name);FILE*g=fopen(f,"r");if(!g)continue;b[0]=0;if(!fgets(b,64,g))b[0]=0;fclose(g);if(!strcmp(b,"drastic\n"))p=atoi(e->d_name);}closedir(d);return p;}
static void*esc(void*a){(void)a;while(!fim||out!=in){if(out==in){usleep(3000);continue;}fwrite(R+out%NR,sizeof(img),1,O);__sync_synchronize();out++;}return 0;}
static int grava(char**v){int p=0,i,m,fb=open("/dev/fb0",O_RDWR);char f[64];unsigned long long n;double t0,w=atof(v[2]),s=atof(v[3]);struct fb_var_screeninfo S;struct fb_fix_screeninfo X;unsigned y=~0u,h,lh=0,nf=0;pthread_t th;
 for(i=0;i<600&&!(p=pid());i++)usleep(100000);if(!p)return 1;snprintf(f,64,"/proc/%d/mem",p);m=open(f,O_RDONLY);if(m<0)return 2;
 for(i=0;i<600;i++){n=0;if(pread(m,&n,8,0x083f4000)==8&&n>30)break;usleep(100000);}usleep((unsigned)(w*1e6));
 ioctl(fb,FBIOGET_FSCREENINFO,&X);unsigned char*M=mmap(0,X.smem_len,PROT_READ,MAP_SHARED,fb,0);if(M==MAP_FAILED)return 3;
 O=fopen(v[4],"w");R=malloc(sizeof(img)*NR);if(!O||!R)return 4;setvbuf(O,0,_IOFBF,1<<18);pthread_create(&th,0,esc,0);t0=now();
 while(now()<t0+s){if(!ioctl(fb,FBIOGET_VSCREENINFO,&S)&&S.yoffset!=y){int a,b;img*I;y=S.yoffset;if(in-out>=NR){perdi++;continue;}I=R+in%NR;if(pread(m,&n,8,0x083f4000)!=8)break;I->q=n;I->t=now()-t0;
   for(h=0,a=0;a<H;a++){const unsigned*q=(const unsigned*)(M+(y+H-1-a)*X.line_length);for(b=0;b<W;b++){unsigned c=q[639-3-b*8];unsigned short z=(c>>8&0xf800)|(c>>5&0x7e0)|(c>>3&31);I->p[a][b]=z;h=h*31+z;}}
   if(h!=lh){lh=h;nf++;__sync_synchronize();in++;}}
  usleep(1500);}
 fim=1;pthread_join(th,0);fclose(O);printf("%u imagens, %u perdidas\n",nf,perdi);return 0;}
static int dif(unsigned a,unsigned b){int r=(int)(a>>11)-(int)(b>>11),g=(int)(a>>6&31)-(int)(b>>6&31),l=(int)(a&31)-(int)(b&31);return abs(r)+abs(g)+abs(l);}
static int acha(int c,char**v){FILE*f=fopen(v[2],"r");static img I[6];int n=0,i,a,b,k,max=c>3?atoi(v[3]):60,sai=0;if(!f)return 1;
 while(fread(I+n%6,sizeof(img),1,f)==1){n++;if(n<3)continue;
  for(k=1;k<=3&&n>=k+2;k++){ /* dura k imagens */
   img*P=I+(n-k-2)%6,*N=I+(n-2)%6,*D=I+(n-1)%6;static unsigned char g[H];int run=0,best=0,bi=0,tot=0;long sc=0;
   for(a=0;a<H;a++){int d1=0,d2=0,d3=0;for(b=0;b<W;b++){d1+=dif(P->p[a][b],N->p[a][b]);d2+=dif(D->p[a][b],N->p[a][b]);d3+=dif(P->p[a][b],D->p[a][b]);}i=(d1<d2?d1:d2)-d3;g[a]=i>W;tot+=g[a];sc+=g[a]?i:0;}
   for(a=0;a<H;a++){run=g[a]?run+1:0;if(run>best){best=run;bi=a-run+1;}}
   if(best>=4&&tot<200&&sai<max){sai++;printf("img %d quadro %llu t %.2f dura %d: linhas %d a %d (%d no total), forca %ld\n",n-2,N->q,N->t,k,bi,bi+best-1,tot,sc/(tot?tot:1)/W);break;}}}
 printf("%d imagens lidas\n",n);return 0;}
/* tira par A B [max]: cada imagem de A contra as de B do mesmo momento do jogo (quadro +-4), a mais parecida; linhas que sobram diferentes */
static int par(int c,char**v){FILE*f=fopen(v[2],"r"),*g=fopen(v[3],"r");static img A,B[12];int na=0,nb=0,k,a,b,max=c>4?atoi(v[4]):60,sai=0,com=0,sem=0;if(!f||!g)return 1;
 while(fread(&A,sizeof A,1,f)==1){int bt=1<<30,br0=0,br1=0,bn=0,tem=0,idx=0;na++;
  while(nb==0||B[(nb-1)%12].q<A.q+4){if(fread(B+nb%12,sizeof(img),1,g)!=1)break;nb++;}
  for(k=0;k<12&&k<nb;k++){img*I=B+(nb-1-k)%12;long long d=(long long)I->q-(long long)A.q;int t=0,r0=-1,r1=-1,n=0;if(d<-4||d>4)continue;tem=1;
   for(a=0;a<H;a++){int x=0;for(b=0;b<W;b++){int y=dif(A.p[a][b],I->p[a][b]);if(y>4)x+=y;}t+=x;if(x>60){n++;if(r0<0)r0=a;r1=a;}}
   if(t<bt){bt=t;br0=r0;br1=r1;bn=n;idx=nb-1-k;}}
  if(!tem){sem++;continue;}com++;
  if(bn>=3&&sai<max){sai++;printf("A %d B %d quadro %llu t %.2f: %d linhas, de %d a %d, forca %d\n",na-1,idx,A.q,A.t,bn,br0,br1,bt/bn/W);}}
 printf("%d imagens, %d comparadas, %d sem par\n",na,com,sem);return 0;}
static int ppm(char**v){FILE*f=fopen(v[2],"r"),*o=fopen(v[4],"w");static img I;int a,b,k;if(!f||!o||fseeko(f,(off_t)atoi(v[3])*sizeof I,0)||fread(&I,sizeof I,1,f)!=1)return 1;fprintf(o,"P6 %d %d 255\n",W*4,H);for(a=0;a<H;a++)for(b=0;b<W;b++)for(k=0;k<4;k++){unsigned z=I.p[a][b];fputc((z>>11)<<3,o);fputc((z>>5&63)<<2,o);fputc((z&31)<<3,o);}return 0;}
int main(int c,char**v){if(c>4&&!strcmp(v[1],"grava"))return grava(v);if(c>2&&!strcmp(v[1],"acha"))return acha(c,v);if(c>3&&!strcmp(v[1],"par"))return par(c,v);if(c>4&&!strcmp(v[1],"ppm"))return ppm(v);return 9;}
