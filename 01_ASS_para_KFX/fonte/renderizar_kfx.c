/* Standalone Windows x86 authoring tool. No player-side dependencies. */
typedef unsigned int U;typedef unsigned short W;typedef int I;typedef void* P;typedef unsigned char B;
#define API __declspec(dllimport) __stdcall
#define WIN __stdcall
#define C __cdecl
#include "segmentos.h"
#include <wchar.h>
#define KFX_ENCODER
#include "kfx_codec.h"
P API LoadLibraryW(const W*);I API FreeLibrary(P);P API GetProcAddress(P,const char*);U API GetModuleFileNameW(P,W*,U);P API CreateFileW(const W*,U,U,P,U,U,P);I API WriteFile(P,const P,U,U*,P);I API CloseHandle(P);P API GetProcessHeap(void);P API HeapAlloc(P,U,U);I API HeapFree(P,U,P);I API SetFilePointerEx(P,long long,P,U);U API GetFileAttributesW(const W*);I API MoveFileExW(const W*,const W*,U);I API DeleteFileW(const W*);typedef const W* WC;typedef W** WARGV;WC API GetCommandLineW(void);WARGV API CommandLineToArgvW(const W*,I*);P API LocalFree(P);P API GetStdHandle(U);void API ExitProcess(U);U API GetTickCount(void);I API FlushFileBuffers(P);
static Track track;
typedef I(C *OpenWindow)(P,P,U);static OpenWindow openwindow;
static W root[1024],path[1024],tmp[2048];static P core,ctx,out,heap;static U* canvas,*raw,*prev,*hashes,*check;static K8* packed;static KFrame* idx;static I temp_created;
typedef P(C *Create)(const W*);typedef I(C *Open)(P,const W*);typedef I(C *Draw)(P,P,U,U,I,double);typedef void(C *Stop)(P);static Open openass;static Draw draw;static Stop stopass,destroyctx;
static void say(const char*s){U n=0,got;while(s[n])n++;WriteFile(GetStdHandle((U)-11),(P)s,n,&got,0);}
static void num(U n){char buf[12];U i=0,j;do{buf[i++]=(char)('0'+n%10);n/=10;}while(n);for(j=0;j<i/2;j++){char c=buf[j];buf[j]=buf[i-1-j];buf[i-1-j]=c;}buf[i]=0;say(buf);}
static I wappend(W*a,U cap,const W*b){U i=0,j=0;while(i<cap&&a[i])i++;if(i==cap)return 0;while(b[j]){if(i+1>=cap)return 0;a[i++]=b[j++];}a[i]=0;return 1;}
static I toolpath(const W*s){path[0]=0;return wappend(path,1024,root)&&wappend(path,1024,s);}
static I parse(const W*s,U*v){U n=0,i=0;while(s[i]){if(s[i]<'0'||s[i]>'9'||n>3600000u/10u)return 0;n=n*10u+s[i++]-'0';}if(!i||n>3600000u)return 0;*v=n;return 1;}
static I write_exact(const P b,U n){U got=0;return WriteFile(out,b,n,&got,0)&&got==n;}
static I abs_i(I a){return a<0?-a:a;}
static U premul(U p){U a=255-(p>>24),b=p&255,g=(p>>8)&255,r=(p>>16)&255;if(b>a)b=a;if(g>a)g=a;if(r>a)r=a;return (a<<24)|(r<<16)|(g<<8)|b;}
static I load_renderer(void){Create create;U n=GetModuleFileNameW(0,root,1024);if(!n||n>=1024)return 0;while(n&&root[n-1]!=92)n--;root[n]=0;if(!toolpath(L"EustiaKaraokeCore.dll"))return 0;core=LoadLibraryW(path);if(!core)return 0;create=(Create)GetProcAddress(core,"KfxCreate");openass=(Open)GetProcAddress(core,"KfxOpenAss");draw=(Draw)GetProcAddress(core,"KfxDrawBgrx");stopass=(Stop)GetProcAddress(core,"KfxStop");destroyctx=(Stop)GetProcAddress(core,"KfxDestroy");openwindow=(OpenWindow)GetProcAddress(core,"KfxOpenWindow");if(!openwindow||!create||!openass||!draw||!stopass||!destroyctx||!toolpath(L"VSFilterMod.dll"))return 0;ctx=create(path);return ctx!=0;}
static I calibration(void){U i,k,rr,gg;if(!toolpath(L"calibracao.ass")||openass(ctx,path))return 0;for(i=0;i<KFX_PIX;i++){canvas[i]=0xff000000u;check[i]=0xff142640u;}if(draw(ctx,canvas,KFX_W,KFX_H,KFX_W*4,1.0)||draw(ctx,check,KFX_W,KFX_H,KFX_W*4,1.0))return 0;rr=canvas[128*KFX_W+128];gg=canvas[128*KFX_W+300];if(canvas[0]!=0xff000000u||(rr>>24)>2||((rr>>16)&255)<250||abs_i((I)(gg>>24)-128)>2||abs_i((I)((gg>>8)&255)-127)>3)return 0;
 for(i=0;i<KFX_PIX;i++){U inv=canvas[i]>>24,a=255-inv;for(k=0;k<3;k++){U shift=k*8,v=(canvas[i]>>shift)&255,bg=(0x142640u>>shift)&255,pred=v+(bg*inv+127)/255,actual=(check[i]>>shift)&255;if(pred>255)pred=255;if(v>a+2||abs_i((I)pred-(I)actual)>4)return 0;}}stopass(ctx);return 1;}
/* Check actual effect against a second opaque background every ten seconds.
   Non-source-over effects and CSRI rounding may fail this diagnostic. */
static I check_effect(double t,U*maxdiff,U*bad_pixels){U i,k;for(i=0;i<KFX_PIX;i++)check[i]=0xff142640u;if(draw(ctx,check,KFX_W,KFX_H,KFX_W*4,t))return 0;for(i=0;i<KFX_PIX;i++){U inv=canvas[i]>>24,a=255-inv,bad=0;for(k=0;k<3;k++){U shift=k*8,v=(canvas[i]>>shift)&255,bg=(0x142640u>>shift)&255,pred=(v>a?a:v)+(bg*inv+127)/255,actual=(check[i]>>shift)&255,d;if(pred>255)pred=255;d=(U)abs_i((I)pred-(I)actual);if(d>*maxdiff)*maxdiff=d;if(d>4||v>a+2)bad=1;}*bad_pixels+=bad;}return 1;}
/* Bounding rect is padded and aligned to 16 pixels to reduce DIB reallocations.
   RGB is premultiplied, and all fully transparent pixels are normalized to zero. */
static U crop(KFrame*r){U x,y,i=0,x0=KFX_W,y0=KFX_H,x1=0,y1=0;for(y=0;y<KFX_H;y++)for(x=0;x<KFX_W;x++,i++){U v=canvas[i];if((v>>24)!=255){if(x<x0)x0=x;if(y<y0)y0=y;if(x+1>x1)x1=x+1;if(y+1>y1)y1=y+1;}}
 if(!x1)return 0;
 x0=x0?((x0-1)&~15u):0;y0=y0?((y0-1)&~15u):0;x1=(x1+16)&~15u;y1=(y1+16)&~15u;if(x1>KFX_W)x1=KFX_W;if(y1>KFX_H)y1=KFX_H;r->x=x0;r->y=y0;r->w=x1-x0;r->h=y1-y0;
 i=0;for(y=y0;y<y1;y++)for(x=x0;x<x1;x++)raw[i++]=premul(canvas[y*KFX_W+x]);return i*4u;}
static I equal(const U*a,const U*b,U n){U i;for(i=0;i<n;i++)if(a[i]!=b[i])return 0;return 1;}
static I generate(const W*ass,const W*dest,U ms,U fps){KHeader h={KFX_MAGIC,KFX_HSIZE,KFX_W,KFX_H,0,0,KFX_HSIZE,0};U i,j,n,enc,offset,empty=0,repeated=0,maxdiff=0,bad_pixels=0,samples=0,t0=GetTickCount();KFrame *r,*last=0;P ptr;
 h.fps=fps;h.frames=(ms*fps+999)/1000;h.data=h.index+h.frames*KFX_RSIZE;offset=h.data;heap=GetProcessHeap();canvas=HeapAlloc(heap,0,KFX_PIX*4);raw=HeapAlloc(heap,0,KFX_PIX*4);prev=HeapAlloc(heap,0,KFX_PIX*4);check=HeapAlloc(heap,0,KFX_PIX*4);packed=HeapAlloc(heap,0,KFX_BOUND);hashes=HeapAlloc(heap,0,65536u*4u);idx=HeapAlloc(heap,8,h.frames*sizeof(KFrame));if(!canvas||!raw||!prev||!check||!packed||!hashes||!idx){say("ERRO: memoria.\r\n");return 0;}
 if(!load_renderer()){say("ERRO: carregar VSFilterMod/core x86.\r\n");return 0;}if(!calibration()){say("ERRO: calibracao de alpha CSRI.\r\n");return 0;}say("CSRI x86: alpha calibrado em dois fundos.\r\n");if(!track_index(&track,_wfopen(ass,L"rb"),h.frames,fps))return 0;
 if(GetFileAttributesW(dest)!=0xffffffffu){say("ERRO: destino ja existe. Renomeie ou remova o arquivo antes.\r\n");return 0;}if(!wappend(tmp,2048,dest)||!wappend(tmp,2048,L".tmp")){say("ERRO: caminho longo.\r\n");return 0;}out=CreateFileW(tmp,0x40000000u,0,0,1,0x80,0);if(out==(P)-1){out=0;say("ERRO: criar .tmp; verifique se ja existe.\r\n");return 0;}temp_created=1;if(!SetFilePointerEx(out,(long long)offset,0,0))return 0;
 for(i=0;i<h.frames;i++){r=idx+i;
 if(i==track.until){
  stopass(ctx);
  if(!track_next(&track,i)){say("ERRO: montar trecho ASS.\r\n");return 0;}
  fprintf(stderr,"Trecho %u: quadros %u a %u, %u KiB.\n",track.windows,i,track.until-1,track.bytes/1024);
  if(track.bytes&&openwindow(ctx,track.buf,track.bytes)){say("ERRO: abrir trecho CSRI.\r\n");return 0;}
 }
 if(!track.bytes){empty++;last=r;continue;}
 for(j=0;j<KFX_PIX;j++)canvas[j]=0xff000000u;if(draw(ctx,canvas,KFX_W,KFX_H,KFX_W*4,(double)i/fps)){say("ERRO: render CSRI.\r\n");return 0;}if(i%(fps*10u)==0||i+1==h.frames){if(!check_effect((double)i/fps,&maxdiff,&bad_pixels)){say("ERRO: verificacao de alpha.\r\n");return 0;}samples++;}n=crop(r);
  if(!n){empty++;last=r;}
  else if(last&&last->mode&&r->x==last->x&&r->y==last->y&&r->w==last->w&&r->h==last->h&&equal(raw,prev,n/4)){*r=*last;repeated++;last=r;}
  else{enc=kencode((K8*)raw,n,packed,hashes);r->mode=enc<n?2:1;r->n=enc<n?enc:n;r->off=offset;if(r->n>KFX_MAXFILE-offset){say("ERRO: arquivo excede 3,75 GiB; reduza FPS/duracao.\r\n");return 0;}if(r->mode==2&&(!kdecode(packed,enc,(K8*)check,n)||!equal(raw,check,n/4))){say("ERRO: verificacao lossless do bloco.\r\n");return 0;}ptr=r->mode==2?(P)packed:(P)raw;if(!write_exact(ptr,r->n)){say("ERRO: escrita (espaco livre?).\r\n");return 0;}offset+=r->n;for(j=0;j<n/4;j++)prev[j]=raw[j];last=r;}
  if(i% (fps*5u)==0||i+1==h.frames){say("Frames ");num(i+1);say("/");num(h.frames);say(" | MiB ");num(offset/1048576u);say("\r\n");}
 }
 if(!kheader_valid(&h,offset)||!kindex_valid(&h,idx,offset)||!SetFilePointerEx(out,0,0,0)||!write_exact(&h,sizeof(h))||!write_exact(idx,h.frames*sizeof(KFrame))||!FlushFileBuffers(out)){say("ERRO: finalizar indice.\r\n");return 0;}CloseHandle(out);out=0;if(!MoveFileExW(tmp,dest,0)){say("ERRO: renomear temporario.\r\n");return 0;}temp_created=0;say("[OK] KFX finalizado; frames=");num(h.frames);say("; vazios=");num(empty);say("; repetidos=");num(repeated);say("; bytes=");num(offset);say("; segundos de producao=");num((GetTickCount()-t0)/1000);say("\r\nAlpha: amostras=");num(samples);say("; maior diferenca RGB=");num(maxdiff);say("; pixels fora da tolerancia=");num(bad_pixels);say("\r\n");if(bad_pixels)say("AVISO: alguns efeitos podem variar com o fundo; compare a composicao.\r\n");return 1;}
int wmain(int argc,W**argv){
 U ms=0,fps=0;
 _Static_assert(sizeof(KFrame)==28,"index ABI");
 _Static_assert(sizeof(KHeader)==32,"header ABI");
 if(argc!=5||!parse(argv[3],&ms)||!parse(argv[4],&fps)||ms<1||fps<10||fps>60){
  say("Uso: renderizar_kfx.exe entrada.ass saida.kfx duracao_ms fps\r\n");return 1;
 }
 say("Eustia KFX V9 - ASS segmentado\r\n");
 I ok=generate(argv[1],argv[2],ms,fps);
 if(out)CloseHandle(out);
 if(temp_created)DeleteFileW(tmp);
 if(ctx&&destroyctx)destroyctx(ctx);
 if(core)FreeLibrary(core);
 track_free(&track);
 return ok?0:1;
}
