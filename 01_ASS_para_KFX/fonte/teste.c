#include "segmentos.h"
#include <assert.h>
#define KFX_ENCODER
#include "kfx_codec.h"
int main(void){
 Track t={0}; FILE*f=tmpfile();assert(f);
 fputs("\xef\xbb\xbf[Script Info]\r\nPlayResX: 1280\r\nPlayResY: 720\r\n[Events]\r\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\r\n",f);
 const char*longline="Dialogue: 1,0:00:00.00,0:00:20.00,Default,,0,0,0,,{\\move(1,2,3,4)\\fad(200,300)}Ação";
 fprintf(f,"%s\nComment: 0,ignorar\n",longline);
 char pad[1025];memset(pad,'Z',1024);pad[1024]=0;
 for(int j=0;j<5000;j++)for(int k=19;k>=0;k--)
  fprintf(f,"Dialogue: 0,0:00:%02d.00,0:00:%02d.00,Default,,0,0,0,,%02d-%04d%s\r\n",k,k+1,k,j,pad);
 rewind(f);assert(track_index(&t,f,1200,60));assert(t.used==100001);
 unsigned i=0;
 while(i<1200){
  assert(track_next(&t,i));assert(t.until>i&&t.bytes<=TARGET_BYTES);
  assert(strstr(t.buf,longline)&&!strstr(t.buf,"Comment:"));
  const char*p=strstr(t.buf,longline)+strlen(longline)+2;
  for(int j=0;j<5000;j++)for(int k=19;k>=0;k--){
   if((unsigned)(k*60)>=t.until+1||(unsigned)((k+1)*60+1)<=i)continue;
   char mark[120];sprintf(mark,"Dialogue: 0,0:00:%02d.00,0:00:%02d.00,Default,,0,0,0,,%02d-%04d",k,k+1,k,j);
   assert(!memcmp(p,mark,strlen(mark)));p+=strlen(mark);assert(!memcmp(p,pad,1024));p+=1026;
  }
  assert(!strstr(p,"Dialogue:"));i=t.until;
 }
 printf("%u windows / %u samples OK\n",t.windows,i);track_free(&t);
 unsigned char raw[4096]={1,2,3},packed[5000],out[4096];unsigned hashes[65536];
 unsigned n=kencode(raw,4096,packed,hashes);assert(n&&kdecode(packed,n,out,4096)&&!memcmp(raw,out,4096));
 KHeader h={KFX_MAGIC,32,1280,720,60,3,32,116};KFrame a[3]={{0,0,32,32,116,n,2},{0,0,32,32,116,n,2},{0}};
 assert(kheader_valid(&h,116+n)&&kindex_valid(&h,a,116+n));puts("KFX1 OK");
}
