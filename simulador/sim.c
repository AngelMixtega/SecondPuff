/* Simulador minimo de Cortex-M0 + pantalla. uso: m0 bin pc_hex prefijo guion   guion: "ms:accion ..."
 * Acciones: t = toca, s = suelta, d = foto (.ppm), b<n> = lectura del ADC de la pila, ? = estado, r = FPS desde la ultima vez,
 *           v<dir hex> = ver una palabra de la RAM, f = fin.
 * Entorno: FLASH = archivo de 64 KB (se actualiza), NOR = memoria externa, NID = su identificacion en hex,
 *          LSI = Hz reales del oscilador lento, NODMA = 1 para simular que el DMA no responde.
 * Se detiene con "ALTO ..." ante cualquier uso invalido: accesos desalineados, dos chips en el bus, borrar sin permiso, etc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t u;
static uint8_t fl[65536]; static u flcr=0x80,flsr,flar,flkey,exti[6],scr; static uint64_t flbusy; static int stops,borr,LZ; static int32_t sleepms;
static uint8_t ram[8192],fb[128][160][3],aa[4]; static u r[16],cyc_hi; static uint64_t cy; static int N,Z,C,V; static u spmin=0x20002000;
static u gpA=0,gpB=0,rcc[16],spi_end_lo; static uint64_t spi_end; static int touch,cc,nn,X0,X1,Y0,Y1,px,py,bad,shots; static const char*pre; static u adc_ch=1,adcv=2440; static uint64_t lastf; static uint64_t fmin=~0ull,fmax,fsum; static int fn; static int div_=8000; static void die(const char*m);
static void die(const char*m){printf("ALTO %s pc=%08x lr=%08x sp=%08x\n",m,r[15],r[14],r[13]);exit(1);}
static void dump(void){char f[300];sprintf(f,"%s%d.ppm",pre,shots++);FILE*o=fopen(f,"wb");fprintf(o,"P6 160 128 255\n");fwrite(fb,1,sizeof fb,o);fclose(o);}
static uint8_t *nor; static u ncap=0x400000,nid=0x207116,nst,ncmd,nad,nrd; static int nwel,ndp,nwr; static uint64_t nbusy; static uint8_t pg[256]; static int pgn; static long nborr,nprog,nlec;
static uint64_t rqt[4]; static uint8_t rqv[4]; static int rqn; static u gbm,gam,gba=0xFFFFFFFF;
static void ncs(int alto){ if(alto){ if(nst==4&&ncmd==0x20){if(!nwel)die("borrar sin permiso");memset(nor+(nad&(ncap-1)&~4095u),255,4096);nbusy=cy+480000;nwel=0;nborr++;nwr++;} if(nst>=4&&ncmd==2&&pgn){if(!nwel)die("programar sin permiso");for(int i=0;i<pgn;i++){u a=((nad&~255u)|((nad+i)&255))&(ncap-1);nor[a]&=pg[i];}nbusy=cy+6400;nwel=0;nprog++;nwr++;} } nst=0;pgn=0; }
static uint8_t norb(uint8_t b){ if((gbm>>6&63)!=0x2A||(gba>>12&0xFFF)||(gam>>30)!=1)die("pines de la memoria"); if(nst==0){ncmd=b;nst=1;nad=0;if(b==0xAB)ndp=0;else if(ndp)ncmd=0;else if(b==0xB9)ndp=1;else if(cy<nbusy&&b!=5)die("memoria ocupada");if(b==6)nwel=1;return 0xFF;}
 if(ncmd==0x9F){u v=nid>>(16-8*(nst-1))&255;nst++;return v;} if(ncmd==5)return (cy<nbusy)|nwel<<1; if(nst<4){nad=nad<<8|b;nst++;nrd=nad;return 0xFF;}
 if(ncmd==3){nlec++;return nor[nrd++&(ncap-1)];} if(ncmd==2){if(pgn<256)pg[pgn++]=b;else die("pagina larga");nst=5;return 0xFF;} return 0xFF;}
static void lcd(uint8_t b){ if(gpA>>4&1)bad++; if(!(gpA>>6&1)){cc=b;nn=0;if(b==0x2C){px=X0;py=Y0;if(!Y0&&!X0&&X1==159){if(lastf){uint64_t d=cy-lastf;if(d<48000*400){fsum+=d;fn++;if(d<fmin)fmin=d;if(d>fmax)fmax=d;}}lastf=cy;}}return;}
 if(cc==0x2A||cc==0x2B){aa[nn++&3]=b;if(nn==4){int p=aa[0]<<8|aa[1],q=aa[2]<<8|aa[3];if(cc==0x2A)X0=p,X1=q;else Y0=p,Y1=q;}}
 else if(cc==0x2C){aa[nn&1]=b;if(nn++&1){int v=aa[0]<<8|aa[1];if(px>159||py>127||py>Y1)bad++;else{fb[py][px][0]=(v>>11)*255/31;fb[py][px][1]=(v>>5&63)*255/63;fb[py][px][2]=(v&31)*255/31;}if(++px>X1)px=X0,py++;}}}
static void spi(uint8_t b){if(spi_end<cy)spi_end=cy;spi_end+=16;if(spi_end>cy+16*6)bad++;uint8_t v=0xFF;if(!(gpA>>15&1)){if(!(gpA>>4&1))die("dos chips a la vez");v=norb(b);}else if((gam>>30)==1&&(gpA>>4&1)&&nor)bad++;else lcd(b);if(rqn<4){rqt[rqn]=spi_end;rqv[rqn++]=v;}else if(!(gpA>>15&1))die("se perdio un byte");}
static u dm[43]; static int don,dpos,dn; static uint64_t dt0; static int nodma;
static void dmarun(void){if(!don)return;int k=(int)((cy-dt0)/32)+2;if(k>dn)k=dn;for(;dpos<k;dpos++){u a=dm[15]-0x20000000+dpos*2;if(a>8190)die("dma");lcd(ram[a]);lcd(ram[a+1]);}if(dpos==dn&&cy>=dt0+32*(uint64_t)(dn-2)){don=0;dm[0]|=1<<9;spi_end=dt0+32*(uint64_t)dn;}}
static void flw(u a,u v,int n){if(n!=2||(flcr&0x81)!=1||cy<flbusy)die("escritura flash");uint16_t o;memcpy(&o,fl+(a-0x08000000),2);if(o!=0xFFFF){flsr|=4;bad++;return;}memcpy(fl+(a-0x08000000),&v,2);flbusy=cy+2400;flsr|=0x20;}
static void flreg(u a,u v){switch(a&31){case 4:if(v==0x45670123)flkey=1;else if(v==0xCDEF89AB&&flkey==1){flcr&=~0x80u;flkey=0;}else die("llave");break;case 0xC:flsr&=~v;break;case 0x14:flar=v;break;
 case 0x10:if(flcr&0x80){if(v!=flcr&&!(v&0x80))die("flash cerrada");break;}if((v&0x40)&&(v&2)){if(cy<flbusy)die("ocupada");memset(fl+((flar-0x08000000)&0xFC00),0xFF,1024);borr++;flbusy=cy+1000000;flsr|=0x20;}flcr=v&~0x40u;}}
static double real_,rtc0=-1; static double lsi=43000; static u rcr,risr=7,ralr,rdr; static int rwk,rinit;
static double rtcs(void){return rtc0<0?0:(real_-rtc0)/1000*lsi/40000;} static u bcd2(u v){return v/10<<4|v%10;}
static u rtcr(u o){double q=rtcs();u s=(u)q;switch(o){case 0:return bcd2(s/3600%24)<<16|bcd2(s/60%60)<<8|bcd2(s%60);case 4:return 0x2100|bcd2(s/86400+1);case 0x28:return 999-(u)((q-s)*1000);case 8:return rcr;case 0xC:return risr|0x20|(rinit?0x40:0)|1;}return 0;}
static void rtcw(u o,u v){if(o==0x24){if(v==0xCA)rwk=1;else if(v==0x53&&rwk==1)rwk=2;else rwk=0;return;}if(rwk!=2)die("rtc sin llave");switch(o){case 8:rcr=v;break;case 0xC:if(v&0x80)rinit=1;else if(rinit){rinit=0;rtc0=real_;}break;case 0:case 4:case 0x10:if(!rinit)die("rtc sin init");break;case 0x1C:if(rcr&0x100)die("alarma activa");ralr=v;break;}}
static u ior(u a){ dmarun(); if(a>=0x40002800&&a<0x40002830)return rtcr(a&63); if(a==0x40021024)return rcc[9]|2; if(a>=0x40022000&&a<0x40022020)return (a&31)==0x10?flcr:(a&31)==0xC?flsr|(cy<flbusy):(a&31)==0?0x31:0; if(a>=0x40010400&&a<0x40010418)return exti[(a&31)/4]; if(a==0xE000ED10)return scr; if(a-0x40020000<172)return dm[(a-0x40020000)/4];
 switch(a){case 0x40013008:{u q=(u)(spi_end>cy?(spi_end-cy+15)/16:0);return (q<=3?2:0)|(q?0x80:0)|(rqn&&rqt[0]<=cy);}
 case 0x4001300C:{uint8_t v=rqv[0];if(!rqn||rqt[0]>cy)die("lectura SPI vacia");rqn--;memmove(rqt,rqt+1,24);memmove(rqv,rqv+1,3);return v;}
 case 0x48000014:return gpA; case 0x48000000:return gam; case 0x48000400:return gbm; case 0x48000420:return gba;
 case 0x40021000:return rcc[0]|(rcc[0]>>24&1)<<25|2; case 0x40021004:return (rcc[1]&~12u)|(rcc[1]&3)<<2; case 0xE000E018:return 0xFFFFFF-(u)(cy&0xFFFFFF);
 case 0x40012400:return 5; case 0x40012408:return 1; case 0x40012440:return adc_ch==1?adcv:1514; case 0x48000010:return (u)touch<<10|1u<<9; case 0x48000410:return 4; case 0x48001410:return 1;}
 if(a==0x1FFFF7BA)return 1514; return a<0x40000000?(die("lectura"),0):a>=0x40021000&&a<0x40021040?rcc[(a&63)/4]:0;}
static void iow(u a,u v,int n){ dmarun(); if(a>=0x40002800&&a<0x40002830){if((rcc[8]&0x8300)!=0x8200)die("rtc apagado");rtcw(a&63,v);return;} if(a>=0x40022000&&a<0x40022020){flreg(a,v);return;} if(a-0x08000000<65536){flw(a,v,n);return;} if(a>=0x40010400&&a<0x40010418){exti[(a&31)/4]=v;return;} if(a==0xE000ED10){scr=v;return;} if(a==0xE000ED0C)die("REINICIO POR FALLA"); if(a-0x40020000<172){int i=(a-0x40020000)/4;if(i==1){dm[0]&=~v;return;}dm[i]=v;if(i==12&&(v&1)&&!nodma){if((dm[42]&0xF00)!=0x300||v!=0x591||dm[14]!=0x4001300C||!(rcc[5]&1))die("dma mal configurado");if(don)bad++;don=1;dpos=0;dn=dm[13];dt0=spi_end>cy?spi_end:cy;}return;}
 if(don&&(a==0x48000018||a==0x4001300C))bad++; if(a==0x4001300C){spi((uint8_t)v);if(n==2)spi((uint8_t)(v>>8));return;}
 if(a==0x48000018){u q=gpA;gpA=(gpA&~(v>>16))|(v&0xFFFF);if((q^gpA)>>15&1){if(spi_end>cy)die("CS a medio byte");ncs(gpA>>15&1);}if(((q^gpA)>>4&1)&&spi_end>cy)bad++;return;} if(a==0x48000000)gam=v; if(a==0x48000400)gbm=v; if(a==0x48000420)gba=v; if(a==0x48000418){gpB=(gpB&~(v>>16))|(v&0xFFFF);return;} if(a==0x40012428)adc_ch=v; if(a>=0x40021000&&a<0x40021040)rcc[(a&63)/4]=v; if(a<0x40000000)die("escritura");}
static int extra;
static u ld(u a,int n){if(a&(n-1))die("desalineado");if(a-0x20000000<8192){u v=0;memcpy(&v,ram+(a-0x20000000),n);return v;}if(a-0x08000000<65536){u v=0;memcpy(&v,fl+(a-0x08000000),n);cy++;extra++;return v;}return ior(a);}
static void st(u a,u v,int n){if(a&(n-1))die("desalineado");if(a-0x20000000<8192){memcpy(ram+(a-0x20000000),&v,n);return;}iow(a,v,n);}
static u nz(u v){N=v>>31;Z=!v;return v;} static u add(u a,u b,u c){uint64_t s=(uint64_t)a+b+c;u v=(u)s;C=(int)(s>>32);V=(~(a^b)&(a^v))>>31;return nz(v);}
static int cond(int c){int k;switch(c>>1){case 0:k=Z;break;case 1:k=C;break;case 2:k=N;break;case 3:k=V;break;case 4:k=C&&!Z;break;case 5:k=N==V;break;default:k=!Z&&N==V;}return c&1?!k:k;}
static uint32_t prof[4096],pf[32768];
int main(int ac,char**av){FILE*f=fopen(av[1],"rb");srand(7);for(int i=0;i<8192;i++)ram[i]=rand();if(f)fread(ram,1,8192,f);if(f)fclose(f);r[15]=strtoul(av[2],0,16)&~1u;r[13]=0x20002000;char*ff=getenv("FLASH");if(ff){f=fopen(ff,"rb");memset(fl,255,65536);fread(fl,1,65536,f);fclose(f);if(!r[15]){memcpy(&r[13],fl,4);memcpy(&r[15],fl+4,4);r[15]&=~1u;}}r[14]=0xFFFFFFFF;pre=av[3];nor=malloc(0x400000);memset(nor,255,0x400000);char*nf=getenv("NOR");if(getenv("NID"))nid=strtoul(getenv("NID"),0,16);ncap=1u<<(nid&255);if(ncap>0x400000)ncap=0x400000;if(nf){f=fopen(nf,"rb");if(f){fread(nor,1,ncap,f);fclose(f);}}
 char*g=av[4];uint64_t base=0;double real=0;uint64_t prev=0;int perf=ac>5;if(getenv("LSI"))lsi=atof(getenv("LSI"));srand(7);nodma=getenv("NODMA")!=0; long evt=strtol(g,&g,10);char act=g[1];
 for(;;){ uint64_t dc=cy-prev;prev=cy;real+=dc*(rcc[1]&2?1/48000.0:1/8000.0);real_=real;
  while(real>=evt){switch(act){case't':touch=1;break;case's':touch=0;break;case'd':dump();break;case'b':adcv=strtol(g+2,&g,10);g-=2;break;case'?':printf("%ld ms: luz %d, siestas %d, borrados %d\n",evt,!(gpA>>12&1),stops,borr);break;case'v':{u q=strtoul(g+2,&g,16);printf("%ld ms: [%x]=%u\n",evt,q,*(u*)(ram+(q-0x20000000)));g-=2;break;}case'p':memset(prof,0,sizeof prof);memset(pf,0,sizeof pf);break;case'r':printf("%ld ms: FPS %.1f (peor %.1f)\n",evt,fn?48e6*fn/fsum:0,fmax?48e6/fmax:0);fn=0;fsum=0;fmax=0;fmin=~0ull;break;case'f':fin:
    printf("cuadros %d | FPS medio %.1f, peor %.1f, mejor %.1f | errores %d | pila usada %u bytes\n",fn,fn?48e6*fn/fsum:0,fmax?48e6/fmax:0,48e6/fmin,bad,0x20002000-spmin);
    if(perf){FILE*p=fopen(av[5],"wb");for(int i=0;i<4096;i++)fprintf(p,"%x %u\n",0x20000000+i*2,prof[i]);for(int i=0;i<32768;i++)fprintf(p,"%x %u\n",0x08000000+i*2,pf[i]);fclose(p);}
    {char b[300];sprintf(b,"%sram.bin",pre);FILE*p=fopen(b,"wb");fwrite(ram,1,8192,p);fclose(p);if(ff){p=fopen(ff,"wb");fwrite(fl,1,65536,p);fclose(p);}if(nf&&nwr){p=fopen(nf,"wb");fwrite(nor,1,ncap,p);fclose(p);}} return 0;}
   g+=2;evt=strtol(g,&g,10);act=g[1];}
  u pc=r[15];int enfl=pc-0x08000000<65536;if(pc-0x20000000>=8190&&!enfl)die("pc fuera");uint16_t o;memcpy(&o,enfl?fl+(pc-0x08000000):ram+(pc-0x20000000),2);extra=0;r[15]=pc+2;u P=pc+4;int d=o&7,s=o>>3&7,m=o>>6&7,k=1,i5=o>>6&31,D8=o>>8&7;u i8=o&255; uint64_t c0=cy;
  switch(o>>11){
  case 0:{u v=r[s];if(i5){C=v>>(32-i5)&1;v<<=i5;}r[d]=nz(v);break;}
  case 1:{u v=r[s];int n=i5?i5:32;C=v>>(n-1)&1;r[d]=nz(n==32?0:v>>n);break;}
  case 2:{int32_t v=(int32_t)r[s];int n=i5?i5:32;C=(n==32?v>>31:v>>(n-1))&1;r[d]=nz((u)(n==32?v>>31:v>>n));break;}
  case 3:{u b=o>>10&1?(u)m:r[m];r[d]=o>>9&1?add(r[s],~b,1):add(r[s],b,0);break;}
  case 4:r[D8]=nz(i8);break; case 5:add(r[D8],~i8,1);break; case 6:r[D8]=add(r[D8],i8,0);break; case 7:r[D8]=add(r[D8],~i8,1);break;
  case 8: if(!(o>>10&1)){u a=r[d],b=r[s];switch(o>>6&15){case 0:r[d]=nz(a&b);break;case 1:r[d]=nz(a^b);break;
     case 2:{b&=255;if(b){C=b>32?0:a>>(32-b)&1;a=b>31?0:a<<b;}r[d]=nz(a);break;} case 3:{b&=255;if(b){C=b>32?0:a>>(b-1)&1;a=b>31?0:a>>b;}r[d]=nz(a);break;}
     case 4:{b&=255;if(b){if(b>31){C=a>>31;a=(u)((int32_t)a>>31);}else{C=a>>(b-1)&1;a=(u)((int32_t)a>>b);}}r[d]=nz(a);break;}
     case 5:r[d]=add(a,b,C);break;case 6:r[d]=add(a,~b,C);break;case 7:{b&=255;if(b){b&=31;a=b?a>>b|a<<(32-b):a;C=a>>31;}r[d]=nz(a);break;}
     case 8:nz(a&b);break;case 9:r[d]=add(0,~b,1);break;case 10:add(a,~b,1);break;case 11:add(a,b,0);break;case 12:r[d]=nz(a|b);break;case 13:r[d]=nz(a*b);break;case 14:r[d]=nz(a&~b);break;case 15:r[d]=nz(~b);break;}}
    else{int h=(o>>4&8)|d,q=o>>3&15;u b=q==15?P:r[q];switch(o>>8&3){case 0:if(h==15){r[15]=(P+b)&~1u;k=3;}else r[h]+=b;break;case 1:add(h==15?P:r[h],~b,1);break;case 2:if(h==15){r[15]=b&~1u;k=3;}else r[h]=b;break;
      case 3:if(o&0x80)r[14]=(pc+2)|1;if(!(b&1))die("bx par");r[15]=b&~1u;k=3;}} break;
  case 9:r[D8]=ld((P&~3u)+i8*4,4);k=2;break;
  case 10:case 11:{u a=r[s]+r[m];k=2;switch(o>>9&7){case 0:st(a,r[d],4);break;case 1:st(a,r[d],2);break;case 2:st(a,r[d],1);break;case 3:r[d]=(u)(int8_t)ld(a,1);break;case 4:r[d]=ld(a,4);break;case 5:r[d]=ld(a,2);break;case 6:r[d]=ld(a,1);break;case 7:r[d]=(u)(int16_t)ld(a,2);}break;}
  case 12:st(r[s]+i5*4,r[d],4);k=2;break;case 13:r[d]=ld(r[s]+i5*4,4);k=2;break;case 14:st(r[s]+i5,r[d],1);k=2;break;case 15:r[d]=ld(r[s]+i5,1);k=2;break;
  case 16:st(r[s]+i5*2,r[d],2);k=2;break;case 17:r[d]=ld(r[s]+i5*2,2);k=2;break;case 18:st(r[13]+i8*4,r[D8],4);k=2;break;case 19:r[D8]=ld(r[13]+i8*4,4);k=2;break;
  case 20:r[D8]=(P&~3u)+i8*4;break;case 21:r[D8]=r[13]+i8*4;break;
  case 22:case 23:{int h=o>>8&15;if(h==0){r[13]+=(o&0x80?-1:1)*(o&127)*4;}
    else if((h&14)==4){u l=o&255;int n=__builtin_popcount(l)+(h&1);r[13]-=4*n;u a=r[13];for(int i=0;i<8;i++)if(l>>i&1){st(a,r[i],4);a+=4;}if(h&1)st(a,r[14],4);k=1+n;}
    else if((h&14)==12){u l=o&255;u a=r[13];int n=0;for(int i=0;i<8;i++)if(l>>i&1){r[i]=ld(a,4);a+=4;n++;}k=1+n;if(h&1){u t=ld(a,4);a+=4;if(!(t&1))die("pop pc par");r[15]=t&~1u;k=4+n;}r[13]=a;}
    else if(h==2){u v=r[s];switch(o>>6&3){case 0:v=(u)(int16_t)v;break;case 1:v=(u)(int8_t)v;break;case 2:v&=0xFFFF;break;case 3:v&=255;}r[d]=v;}
    else if(h==10){u v=r[s];r[d]=(o>>6&3)==0?__builtin_bswap32(v):(o>>6&3)==1?(v>>8&0xFF00FF)|(v&0xFF00FF)<<8:(u)(int16_t)(v>>8|v<<8);}
    else if(h==15){if(o==0xBF30){if(!(scr&4)||(rcc[1]&3)==0)die("wfi raro");stops++;if(don||spi_end>cy)bad++;/* STOP: espera el toque */rcc[1]&=~3u;rcc[0]&=~(1u<<24);while(!touch){if((rcr&0x1100)==0x1100&&(exti[0]>>17&1)){u T=((ralr>>20&3)*10+(ralr>>16&15))*3600+((ralr>>12&7)*10+(ralr>>8&15))*60+(ralr>>4&7)*10+(ralr&15);double w=rtc0+T*1000.0*40000/lsi;if(w<=evt){real=w>real?w:real;real_=real;printf("%.0f ms: despierta por la alarma\n",real);break;}}real=evt>real?evt:real;real_=real;switch(act){case't':touch=1;break;case's':break;case'd':dump();break;case'b':adcv=strtol(g+2,&g,10);g-=2;break;case'?':printf("%ld ms: dormido, luz %d, siestas %d\n",evt,!(gpA>>12&1),stops);break;case'f':goto fin;}g+=2;evt=strtol(g,&g,10);act=g[1];}}}
    else if(h==6){} else if(h==14){printf("bkpt resultado %08x detalle %08x\n",*(u*)(ram+0x70c),*(u*)(ram+0x710));goto fin;} else die("instruccion"); if(r[13]<spmin)spmin=r[13]; break;}
  case 24:case 25:{u a=r[D8];int n=0;for(int i=0;i<8;i++)if(i8>>i&1){if(o>>11&1)r[i]=ld(a,4);else st(a,r[i],4);a+=4;n++;}if(!(o>>11&1)||!(i8>>D8&1))r[D8]=a;k=1+n;break;}
  case 26:case 27:{int c=o>>8&15;if(c>13)die("udf");if(cond(c)){r[15]=P+(u)((int8_t)i8*2);k=3;}break;}
  case 28:r[15]=P+(u)(((int32_t)((u)o<<21))>>20);k=3;break;
  case 30:{uint16_t q;memcpy(&q,enfl?fl+(pc+2-0x08000000):ram+(pc+2-0x20000000),2);if(o==0xF3BF){r[15]=pc+4;break;}if((q&0xD000)!=0xD000)die("32 bits");u S=o>>10&1,J1=q>>13&1,J2=q>>11&1;u im=(S?0xFF000000u:0)|(!(J1^S))<<23|(!(J2^S))<<22|(o&1023u)<<12|(q&2047u)<<1;r[14]=(pc+4)|1;r[15]=P+im;k=4;break;}
  default:die("instruccion"); }
  cy=c0+k+(enfl&&k>=3&&r[15]!=pc+2)+extra; if(perf){if(enfl)pf[(pc-0x08000000)/2]+=(u)(cy-c0);else prof[(pc-0x20000000)/2]+=(u)(cy-c0);} }
}
