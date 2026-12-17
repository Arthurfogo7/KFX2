/* EustiaKaraokeCore - CSRI bridge, x86. No hooks, no game modifications.
   Caller must serialize operations on a single rendering thread. */
typedef unsigned int U32;
typedef unsigned short W;
typedef void *P;
typedef int BOOL;
#define API __declspec(dllimport) __stdcall
#define EXPORT __declspec(dllexport) __cdecl
P API LoadLibraryW(const W *);
BOOL API FreeLibrary(P);
P API GetProcAddress(P,const char *);
P API CreateFileW(const W *,U32,U32,P,U32,U32,P);
U32 API GetFileSize(P,U32 *);
BOOL API ReadFile(P,P,U32,U32 *,P);
BOOL API CloseHandle(P);
P API GetProcessHeap(void);
P API HeapAlloc(P,U32,U32);
BOOL API HeapFree(P,U32,P);
typedef struct { U32 format,width,height; } Fmt;
typedef struct { U32 format; P planes[4]; int strides[4]; } Frame;
typedef P (__cdecl *DefaultFn)(void);
typedef P (__cdecl *OpenFn)(P,P,U32,P);
typedef int (__cdecl *RequestFn)(P,Fmt *);
typedef void (__cdecl *RenderFn)(P,Frame *,double);
typedef void (__cdecl *CloseFn)(P);
typedef struct { P mod,renderer,inst,bytes; OpenFn open; RequestFn request; RenderFn render; CloseFn close; U32 width,height; } Context;
static int same(const char*a,const char*b){if(!a||!b)return 0;while(*a&&*a==*b){++a;++b;}return *a==*b;}
static void release(P p){if(p)HeapFree(GetProcessHeap(),0,p);}
static void stop(Context*c){if(!c)return;if(c->inst)c->close(c->inst);c->inst=0;release(c->bytes);c->bytes=0;c->width=c->height=0;}
int EXPORT KfxVersion(void){return 100;}
/* Exact scenario names from the supplied ARC. 0 = no known native ending. */
int EXPORT KfxRoute(const char*s){if(same(s,"aiy10290")||same(s,"aiy20250")||same(s,"aiy30310")||same(s,"aiy40450"))return 104;if(same(s,"aiy50320"))return 105;return 0;}
P EXPORT KfxCreate(const W*dll){Context*c;DefaultFn def;if(!dll||!dll[0])return 0;c=(Context*)HeapAlloc(GetProcessHeap(),8,sizeof(Context));if(!c)return 0;c->mod=LoadLibraryW(dll);if(!c->mod){release(c);return 0;}
 def=(DefaultFn)GetProcAddress(c->mod,"csri_renderer_default");c->open=(OpenFn)GetProcAddress(c->mod,"csri_open_mem");c->request=(RequestFn)GetProcAddress(c->mod,"csri_request_fmt");c->render=(RenderFn)GetProcAddress(c->mod,"csri_render");c->close=(CloseFn)GetProcAddress(c->mod,"csri_close");
 if(!def||!c->open||!c->request||!c->render||!c->close||!(c->renderer=def())){FreeLibrary(c->mod);release(c);return 0;}return c;}
void EXPORT KfxStop(Context*c){stop(c);}
void EXPORT KfxDestroy(Context*c){if(!c)return;stop(c);if(c->mod)FreeLibrary(c->mod);release(c);}
/* A missing or invalid ASS always clears the previous track. */
int EXPORT KfxOpenAss(Context*c,const W*path){P f;U32 hi=0,n,got=0;P data;if(!c)return -1;stop(c);if(!path||!path[0])return -1;f=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(f==(P)-1)return -2;n=GetFileSize(f,&hi);if(hi||!n||n>64u*1024u*1024u){CloseHandle(f);return -3;}data=HeapAlloc(GetProcessHeap(),0,n);if(!data){CloseHandle(f);return -4;}if(!ReadFile(f,data,n,&got,0)||got!=n){CloseHandle(f);release(data);return -5;}CloseHandle(f);c->inst=c->open(c->renderer,data,n,0);if(!c->inst){release(data);return -6;}c->bytes=data;return 0;}
/* dir is an absolute path to karaoke. Filename is chosen only from the audited mapping. */
int EXPORT KfxOpenRoute(Context*c,const W*dir,const char*scenario){W path[1024];const W*name;U32 i=0,j=0;int r=KfxRoute(scenario);static const W n104[]={98,103,109,95,48,49,48,52,46,97,115,115,0};static const W n105[]={98,103,109,95,48,49,48,53,46,97,115,115,0};if(!c)return -1;stop(c);if(!r)return 1;if(!dir||!dir[0])return -1;name=r==104?n104:n105;while(dir[i]){if(i>=1000)return -1;path[i]=dir[i];++i;}if(path[i-1]!=92&&path[i-1]!=47)path[i++]=92;while(name[j])path[i++]=name[j++];path[i]=0;return KfxOpenAss(c,path);}
/* Render on an opaque TOP-DOWN BGRX8888 frame. Caller supplies the actual playback clock.
   This function intentionally does not infer timing from wall clock or file loading.
   1 = no active subtitle; 0 = rendered; negative = invalid arguments or rejected format. */
int EXPORT KfxDrawBgrx(Context*c,P pixels,U32 width,U32 height,int stride,double seconds){Fmt fmt;Frame frame;U32 i;if(!c)return -1;if(!c->inst)return 1;if(!pixels||!width||!height||width>8192||height>8192||stride<(int)(width*4)||!(seconds>=0.0&&seconds<86400.0))return -1;if(c->width!=width||c->height!=height){fmt.format=0x102;fmt.width=width;fmt.height=height;if(c->request(c->inst,&fmt)!=0){c->width=c->height=0;return -2;}c->width=width;c->height=height;}frame.format=0x102;for(i=0;i<4;i++){frame.planes[i]=0;frame.strides[i]=0;}frame.planes[0]=pixels;frame.strides[0]=stride;c->render(c->inst,&frame,seconds);return 0;}

/* Borrow caller memory until KfxStop. */
int EXPORT KfxOpenWindow(Context*c,P data,U32 n){
 if(!c||!data||!n)return -1;
 stop(c);
 c->inst=c->open(c->renderer,data,n,0);
 return c->inst?0:-6;
}
