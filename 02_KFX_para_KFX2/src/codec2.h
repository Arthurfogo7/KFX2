#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "zstd.h"
#include "kfx_codec.h"
#ifdef _WIN32
#define SEEK _fseeki64
#define TELL _ftelli64
#define OPEN(f) _wfopen(f,L"rb")
typedef wchar_t Path;
#else
#define SEEK fseeko
#define TELL ftello
#define OPEN(f) fopen(f,"rb")
typedef char Path;
#endif
#define MAGIC2 0x3258464bu
#define BLOCK (KFX_PIX*4+KFX_PIX/16)
#define GOP 30
typedef struct {
 FILE*f; KHeader h; KFrame*idx;
 unsigned char *buf,*raw,*tmp,*canvas;
 int last;
 ZSTD_DCtx *dc;
} Reader;
static void close2(Reader*d){
 if(d->f)fclose(d->f);
 free(d->idx);free(d->buf);free(d->raw);free(d->tmp);free(d->canvas);
 ZSTD_freeDCtx(d->dc);memset(d,0,sizeof(*d));
}
static int open2(Reader*d,const Path*path,int allow1){
 close2(d); d->last=-1;d->f=OPEN(path);
 if(!d->f||SEEK(d->f,0,SEEK_END))goto fail;
 int64_t size=TELL(d->f);
 if(size<32||size>KFX_MAXFILE||SEEK(d->f,0,SEEK_SET)||fread(&d->h,32,1,d->f)!=1)goto fail;
 KHeader h=d->h;
 if(h.magic!=MAGIC2&&(!allow1||h.magic!=KFX_MAGIC))goto fail;
 h.magic=KFX_MAGIC;
 if(!kheader_valid(&h,size))goto fail;
 d->idx=calloc(h.frames,sizeof(KFrame));
 if(!d->idx||fread(d->idx,28,h.frames,d->f)!=h.frames)goto fail;
 if(d->h.magic==MAGIC2){
  unsigned off=h.data;
  for(unsigned i=0;i<h.frames;i++){
   KFrame r=d->idx[i];
   if(!r.mode){if(r.x|r.y|r.w|r.h|r.off|r.n)goto fail;continue;}
   if(r.x>=1280||r.y>=720||!r.w||r.w>1280-r.x||!r.h||r.h>720-r.y||
      (r.w%16)||!r.n||r.n>ZSTD_compressBound(BLOCK)||r.off!=off||r.n>size-off||
      r.mode>2||(r.mode==2&&(i%GOP==0||!d->idx[i-1].mode)))goto fail;
   off+=r.n;
  }
  if(off!=size)goto fail;
 }else if(!kindex_valid(&h,d->idx,size))goto fail;
 d->buf=malloc(ZSTD_compressBound(BLOCK));d->raw=malloc(KFX_PIX*4);
 d->tmp=malloc(BLOCK);d->canvas=calloc(KFX_PIX,4);d->dc=ZSTD_createDCtx();
 if(!d->buf||!d->raw||!d->tmp||!d->canvas||!d->dc)goto fail;
 return 1;
fail:close2(d);return 0;
}
// Frame dependencies use absolute screen coordinates. Clear the old crop on commit.
static void commit(Reader*d,KFrame r){
 if(d->last>=0){
  KFrame p=d->idx[d->last];
  for(unsigned y=0;y<p.h;y++)memset(d->canvas+4*((y+p.y)*1280+p.x),0,p.w*4);
 }
 for(unsigned y=0;y<r.h;y++)memcpy(d->canvas+4*((y+r.y)*1280+r.x),d->raw+4*y*r.w,4*r.w);
}
static int one(Reader*d,int i){
 KFrame r=d->idx[i];unsigned len=r.w*r.h*4;
 if(!r.mode){commit(d,r);d->last=i;return 1;}
 if(SEEK(d->f,r.off,SEEK_SET)||fread(d->buf,1,r.n,d->f)!=r.n)return 0;
 if(d->h.magic==KFX_MAGIC){
  if(r.mode==1)memcpy(d->raw,d->buf,len);
  else if(!kdecode(d->buf,r.n,d->raw,len))return 0;
  d->last=i;return 1;
 }
 size_t m=ZSTD_decompressDCtx(d->dc,d->tmp,BLOCK,d->buf,r.n);
 unsigned count=len/64;
 if(m<count||m>count+len)return 0;
 unsigned char *p=d->tmp+count,*end=d->tmp+m,*map=d->tmp;
 for(unsigned y=0;y<r.h;y++){
  unsigned char *out=d->raw+4*y*r.w,*ref=d->canvas+4*((y+r.y)*1280+r.x);
  for(unsigned x=0;x<r.w;x+=16,out+=64,ref+=64){
   int mode=*map++;
   if(mode==0){memset(out,0,64);continue;}
   if(mode==1&&r.mode==2){memcpy(out,ref,64);continue;}
   if((mode!=2&&mode!=3)||(mode==3&&r.mode!=2)||end-p<64)return 0;
   for(int k=0;k<16;k++){
    unsigned char*g=out+4*k;
    unsigned v=p[k];
    g[1]=v;g[0]=v+p[16+k];g[2]=v+p[32+k];g[3]=v+p[48+k];
    if(mode==3)for(int c=0;c<4;c++)g[c]+=ref[4*k+c];
   }
   p+=64;
  }
 }
 if(p!=end)return 0;
 commit(d,r);d->last=i;return 1;
}
static int get2(Reader*d,unsigned i){
 if(i>=d->h.frames)return 0;
 if(d->last==(int)i)return 1;
 unsigned j=i;
 if(d->h.magic==MAGIC2)while(j&&d->idx[j].mode==2&&d->last!=(int)j-1)j--;
 for(;j<=i;j++)if(!one(d,j))return 0;
 return 1;
}
