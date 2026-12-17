#include "codec2.h"
#include <wchar.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#define MAIN wmain
#define DIGIT L'0'
static FILE*create(Path*p){
 int fd=_wopen(p,_O_BINARY|_O_RDWR|_O_CREAT|_O_EXCL,_S_IREAD|_S_IWRITE);
 if(fd<0)return NULL;
 FILE*f=_wfdopen(fd,L"w+b");if(!f)_close(fd);return f;
}
#else
#define MAIN main
#define DIGIT '0'
#define create(p) fopen(p,"w+bx")
#endif
static Reader a,b;
static unsigned char *encode(KFrame r,int q){
 unsigned char *map=a.tmp,*p=map+r.w*r.h/16;
 for(unsigned y=0;y<r.h;y++){
  unsigned char *raw=a.raw+4*y*r.w,*prev=a.canvas+4*((y+r.y)*1280+r.x);
  for(unsigned x=0;x<r.w;x+=16,raw+=64,prev+=64){
   int nz=0,diff=0,cost=0,dt=0;
   for(int i=0;i<64;i+=4){
    if(q&&raw[i+3]){
     int step=q*2+1;
     for(int c=3;c>=0;c--){
      int v=raw[i+c],m=prev[i+c],limit=c==3?255:raw[i+3];
      int z=r.mode==2&&abs(v-m)<=q?m:((v+q)/step)*step;
      if(c==3&&z==0)z=1;
      raw[i+c]=z>limit?limit:z;
     }
    }
    for(int j=i;j<i+4;j++){
     int v=raw[j],u=abs(v-prev[j]);
     nz|=v;diff|=u;cost+=v;dt+=u;
    }
   }
   if(!nz){*map++=0;continue;}
   if(!diff&&r.mode==2){*map++=1;continue;}
   int delta=r.mode==2&&dt<cost;*map++=2+delta;
   for(int k=0;k<16;k++){
    int i=4*k,g=raw[i+1]-(delta?prev[i+1]:0);
    p[k]=g;p[k+16]=raw[i]-(delta?prev[i]:0)-g;
    p[k+32]=raw[i+2]-(delta?prev[i+2]:0)-g;p[k+48]=raw[i+3]-(delta?prev[i+3]:0)-g;
   }
   p+=64;
  }
 }
 return p;
}
#include "sample.inc"
#define CHECK(c,msg) do{if(!(c)){fprintf(stderr,"ERRO quadro %u: %s\n",i,msg);goto done;}}while(0)
int MAIN(int argc,Path**argv){
 unsigned i=0;int ok=0,q=0,created=0;FILE*out=NULL;KFrame *idx=NULL;ZSTD_CCtx*ctx=NULL;
 if(argc<3||argc>4||(argc==4&&(!argv[3][0]||argv[3][1]||(q=argv[3][0]-DIGIT)<0||q>3))){
  puts("converter_kfx2.exe entrada.kfx novo.kfx2 [0=exato, 1..3=erro maximo por canal]");return 1;
 }
 CHECK(open2(&a,argv[1],1)&&a.h.magic==KFX_MAGIC,"entrada KFX1 invalida");
 KHeader h=a.h;h.magic=MAGIC2;unsigned off=h.data;
 idx=calloc(h.frames,28);ctx=ZSTD_createCCtx();
 CHECK(idx&&ctx,"memoria");
 ZSTD_CCtx_setParameter(ctx,ZSTD_c_compressionLevel,7);
 ZSTD_CCtx_setParameter(ctx,ZSTD_c_checksumFlag,1);
 if(argc==3&&argv[2][0]=='-'&&argv[2][1]=='s'&&!argv[2][2]){
  ok=estimate(&a,ctx);if(!ok)puts("Falha na amostragem.");goto done;
 }
 out=create(argv[2]);CHECK(out,"escolha destino novo");created=1;
 CHECK(!SEEK(out,off,SEEK_SET),"indice");
 printf("KFX2 | %u fps | %u quadros | erro maximo %d/255 por canal\n",h.fps,h.frames,q);
 for(i=0;i<h.frames;i++){
  CHECK(get2(&a,i),"leitura KFX1");
  KFrame r=a.idx[i];
  if(r.mode){
   CHECK(!(r.w%16),"largura fora do padrao V9");
   r.mode=(i%GOP==0||!idx[i-1].mode)?1:2;
   size_t used=encode(r,q)-a.tmp;
   size_t n=ZSTD_compress2(ctx,a.buf,ZSTD_compressBound(BLOCK),a.tmp,used);
   CHECK(!ZSTD_isError(n)&&n<=KFX_MAXFILE-off,"compressao ou limite de tamanho");
   CHECK(fwrite(a.buf,1,n,out)==n,"espaco livre");
   r.off=off;r.n=n;off+=n;idx[i]=r;
   a.last=(int)i-1;commit(&a,r);a.last=i;
  }else memset(a.canvas,0,KFX_PIX*4);
  if(!(i%300)){printf("%u/%u | %.2f MB\n",i,h.frames,off/1e6);fflush(stdout);}
 }
 CHECK(!SEEK(out,0,SEEK_SET)&&fwrite(&h,32,1,out)==1&&fwrite(idx,28,h.frames,out)==h.frames,"indice");
 int rc=fclose(out);out=NULL;CHECK(!rc,"fechamento");
 CHECK(open2(&b,argv[2],0)&&!memcmp(&h,&b.h,32),"reabrir");
 a.last=-1;int maxerr=0;
 puts("Verificando todos os quadros BGRA...");
 for(i=0;i<h.frames;i++){
  CHECK(!memcmp(a.idx+i,b.idx+i,16)&&get2(&a,i)&&get2(&b,i),"quadro invalido");
  unsigned len=a.idx[i].w*a.idx[i].h*4;
  if(!q){CHECK(!memcmp(a.raw,b.raw,len),"pixels diferentes");}
  else for(unsigned k=0;k<len;k++){
   int e=abs(a.raw[k]-b.raw[k]);CHECK(e<=q,"tolerancia excedida");
   if(e>maxerr)maxerr=e;
   CHECK(b.raw[k]<=b.raw[k|3],"alpha invalido");
  }
 }
 SEEK(a.f,0,SEEK_END);
 printf("[OK] %u quadros verificados | %u fps | erro maximo %d | %.2f MB | economia %.2f%%\n",h.frames,h.fps,maxerr,off/1e6,100.-100.*off/TELL(a.f));
 ok=1;
done:
 if(out)fclose(out);
 close2(&a);close2(&b);
 if(created&&!ok){
#ifdef _WIN32
  _wremove(argv[2]);
#else
  remove(argv[2]);
#endif
 }
 free(idx);ZSTD_freeCCtx(ctx);return !ok;
}
