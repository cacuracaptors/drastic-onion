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
/* tira janela WAIT SECS OUT q0 q1 : entre os quadros q0 e q1 do jogo, sem descanso, TODAS as mudancas das 3 paginas (q = quadro | pagina<<40 | a da tela<<44) */
static int janela(char**v){int p=0,i,m,fb=open("/dev/fb0",O_RDWR);char f[64];unsigned long long n=0,q0=atoll(v[5]),q1=atoll(v[6]);double t0,s=atof(v[3]),us=0;struct fb_var_screeninfo S;struct fb_fix_screeninfo X;unsigned y=0,h,lh[3]={0},nf=0,nl=0;pthread_t th;
 for(i=0;i<600&&!(p=pid());i++)usleep(100000);if(!p)return 1;snprintf(f,64,"/proc/%d/mem",p);m=open(f,O_RDONLY);if(m<0)return 2;
 for(i=0;i<600;i++){n=0;if(pread(m,&n,8,0x083f4000)==8&&n>30)break;usleep(100000);}usleep((unsigned)(atof(v[2])*1e6));
 ioctl(fb,FBIOGET_FSCREENINFO,&X);unsigned char*M=mmap(0,X.smem_len,PROT_READ,MAP_SHARED,fb,0);if(M==MAP_FAILED)return 3;
 O=fopen(v[4],"w");R=malloc(sizeof(img)*NR*2);if(!O||!R)return 4;setvbuf(O,0,_IOFBF,1<<18);pthread_create(&th,0,esc,0);t0=now();
 while(now()<t0+s){if(pread(m,&n,8,0x083f4000)!=8||n>q1)break;if(n<q0){usleep(5000);continue;}
  for(i=0;i<3;i++){int a,b;img*I;double x=now();if(ioctl(fb,FBIOGET_VSCREENINFO,&S)==0)y=S.yoffset/H;if((unsigned)(i*H+H)*X.line_length>X.smem_len)continue;if(in-out>=NR){perdi++;usleep(1000);continue;}I=R+in%NR;I->q=n|(unsigned long long)i<<40|(unsigned long long)y<<44;I->t=x-t0;
   for(h=0,a=0;a<H;a++){const unsigned*q=(const unsigned*)(M+(i*H+H-1-a)*X.line_length);for(b=0;b<W;b++){unsigned c=q[639-3-b*8];unsigned short z=(c>>8&0xf800)|(c>>5&0x7e0)|(c>>3&31);I->p[a][b]=z;h=h*31+z;}}
   us+=now()-x;nl++;if(h!=lh[i]){lh[i]=h;nf++;__sync_synchronize();in++;}}}
 fim=1;pthread_join(th,0);fclose(O);printf("%u imagens, %u perdidas, %u leituras de %.1f ms, ate o quadro %llu\n",nf,perdi,nl,us/(nl?nl:1)*1e3,n);return 0;}
/* tira vigia WAIT SECS q0 q1 : so a pagina que esta na tela, varias vezes por atualizacao: o que muda nela depois de pedida, e quanto tempo depois */
static int vigia(char**v){int p=0,i,m,fb=open("/dev/fb0",O_RDWR);char f[64];unsigned long long n=0,q0=atoll(v[4]),q1=atoll(v[5]);double t0,tf=0,s=atof(v[3]);struct fb_var_screeninfo S;struct fb_fix_screeninfo X;unsigned y=~0u,nl=0,nf=0,nm=0;static unsigned h[48],g[48];
 for(i=0;i<600&&!(p=pid());i++)usleep(100000);if(!p)return 1;snprintf(f,64,"/proc/%d/mem",p);m=open(f,O_RDONLY);if(m<0)return 2;
 for(i=0;i<600;i++){n=0;if(pread(m,&n,8,0x083f4000)==8&&n>30)break;usleep(100000);}usleep((unsigned)(atof(v[2])*1e6));
 ioctl(fb,FBIOGET_FSCREENINFO,&X);unsigned char*M=mmap(0,X.smem_len,PROT_READ,MAP_SHARED,fb,0);if(M==MAP_FAILED)return 3;t0=now();
 while(now()<t0+s){int a,b,c,novo;double x;if(pread(m,&n,8,0x083f4000)!=8||n>q1)break;if(n<q0){usleep(5000);continue;}
  ioctl(fb,FBIOGET_VSCREENINFO,&S);x=now();novo=S.yoffset!=y;if(novo){y=S.yoffset;tf=x;nf++;}
  for(a=0;a<48;a++){unsigned z=0;for(b=0;b<10;b+=2){const unsigned*q=(const unsigned*)(M+(y+479-a*10-b)*X.line_length);for(c=40;c<640;c+=80)z=z*31+q[c];}g[a]=z;}
  nl++;if(!novo){int k=0,r0=-1,r1=0;for(a=0;a<48;a++)if(g[a]!=h[a]){k++;if(r0<0)r0=a;r1=a;}if(k){nm++;printf("quadro %llu t %.3f pagina %u: %d ms depois do pedido mudaram %d faixas de 10 linhas, de %d a %d\n",n,x-t0,y/480,(int)((x-tf)*1e3),k,r0*10,r1*10+9);}}
  memcpy(h,g,sizeof h);}
 printf("%u leituras, %u trocas, %u mudancas com a pagina na tela\n",nl,nf,nm);return 0;}
/* tira tempos IN a b : numero, quadro, pagina/pagina na tela, tempo, linhas com chuvisco (pontos vizinhos muito diferentes, de cima a baixo e de lado) */
static int dif(unsigned a,unsigned b);
static int tempos(char**v){FILE*f=fopen(v[2],"r");static img I;int n=0,a,b,de=atoi(v[3]),ate=atoi(v[4]);if(!f)return 1;fseeko(f,(off_t)de*sizeof I,0);for(n=de;n<=ate&&fread(&I,sizeof I,1,f)==1;n++){int r=0,r0=-1,r1=0;for(a=1;a<H-1;a++){int c=0;for(b=1;b<W-1;b++)if(dif(I.p[a][b],I.p[a][b-1])>12&&dif(I.p[a][b],I.p[a][b+1])>12&&dif(I.p[a][b],I.p[a-1][b])>12)c++;if(c>12){r++;if(r0<0)r0=a;r1=a;}}
  printf("%d:%llu p%d/%d %.3f",n,I.q&0xffffffffffull,(int)(I.q>>40&15),(int)(I.q>>44&15),I.t);if(r)printf(" CHUVISCO %d linhas %d-%d",r,r0,r1);printf("\n");}return 0;}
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
/* tira luz IN : brilho medio; onde comeca a escurecer */
static int luz(int c,char**v){int de=c>4?atoi(v[3]):-1,ate=c>4?atoi(v[4]):-1;FILE*f=fopen(v[2],"r");static img I;int n=0,a,b,ant=-1,cai=0;if(!f)return 1;while(fread(&I,sizeof I,1,f)==1){long s=0;for(a=0;a<H;a+=3)for(b=0;b<W;b+=3){unsigned z=I.p[a][b];s+=(z>>11)+(z>>6&31)+(z&31);}s=s*100/(160*27*3);if(n>=de&&n<=ate)printf("%d:%ld ",n,s);if(ant>=0&&s<ant*97/100){if(!cai)printf("img %d quadro %llu t %.2f: %d -> %ld\n",n,I.q,I.t,ant,s);cai=1;}else cai=0;ant=s;n++;}return 0;}
static unsigned crct[256];static unsigned crc(unsigned c,const unsigned char*p,size_t n){if(!crct[1]){unsigned i,j,k;for(i=0;i<256;i++){for(k=i,j=0;j<8;j++)k=k&1?0xedb88320u^(k>>1):k>>1;crct[i]=k;}}while(n--)c=crct[(c^*p++)&255]^(c>>8);return c;}
static void be(unsigned char*p,unsigned x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static void peca(FILE*o,const char*t,unsigned char*d,size_t n){unsigned char h[8];unsigned c;be(h,n);memcpy(h+4,t,4);fwrite(h,1,8,o);fwrite(d,1,n,o);c=crc(crc(~0u,h+4,4),d,n)^~0u;be(h,c);fwrite(h,1,4,o);}
/* tira folha IN primeira quantas OUT.png : lado a lado, 160x480 cada */
static int folha(int c,char**v){int st=c>6?atoi(v[6]):1;FILE*f=fopen(v[2],"r"),*o=fopen(v[5],"w");int p=atoi(v[3]),q=atoi(v[4]),a,b,k,w=164*q;static img I;unsigned char*r=calloc(H,w*3+1),h[13]={0},*z;size_t n=(size_t)H*(w*3+1),i,m;unsigned A=1,B=0;if(!f||!o)return 1;fseeko(f,(off_t)p*sizeof I,0);
 for(k=0;k<q&&!fseeko(f,(off_t)(p+k*st)*sizeof I,0)&&fread(&I,sizeof I,1,f)==1;k++)for(a=0;a<H;a++)for(b=0;b<160;b++){unsigned c=I.p[a][b/2];unsigned char*d=r+a*(w*3+1)+1+(k*164+b)*3;d[0]=c>>11<<3;d[1]=(c>>5&63)<<2;d[2]=(c&31)<<3;}
 z=malloc(n+n/65535*5+20);m=0;z[m++]=0x78;z[m++]=1;for(i=0;i<n;){size_t l=n-i>65535?65535:n-i;z[m++]=i+l==n;z[m++]=l;z[m++]=l>>8;z[m++]=~l;z[m++]=~l>>8;memcpy(z+m,r+i,l);m+=l;i+=l;}
 for(i=0;i<n;i++){A=(A+r[i])%65521;B=(B+A)%65521;}be(z+m,B<<16|A);m+=4;
 fwrite("\x89PNG\r\n\x1a\n",1,8,o);be(h,w);be(h+4,H);h[8]=8;h[9]=2;peca(o,"IHDR",h,13);peca(o,"IDAT",z,m);peca(o,"IEND",h,0);fclose(o);return 0;}
int main(int c,char**v){if(c>6&&!strcmp(v[1],"janela"))return janela(v);if(c>5&&!strcmp(v[1],"vigia"))return vigia(v);if(c>4&&!strcmp(v[1],"tempos"))return tempos(v);if(c>2&&!strcmp(v[1],"luz"))return luz(c,v);if(c>5&&!strcmp(v[1],"folha"))return folha(c,v);if(c>4&&!strcmp(v[1],"grava"))return grava(v);if(c>2&&!strcmp(v[1],"acha"))return acha(c,v);if(c>3&&!strcmp(v[1],"par"))return par(c,v);if(c>4&&!strcmp(v[1],"ppm"))return ppm(v);return 9;}
