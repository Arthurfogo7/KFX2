/* ASS UTF-8 in Aegisub order. File offsets stay 64-bit on Win32.
   Selection is conservative by one sample at each side. Original event
   order and all time tags are preserved even across window boundaries. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifdef _WIN32
#define seek64 _fseeki64
#else
#include <strings.h>
#define _strnicmp strncasecmp
#define seek64 fseeko
#endif
#ifndef TARGET_BYTES
#define TARGET_BYTES (16u<<20)
#endif
#define MAX_WINDOW (64u<<20)
typedef struct {int64_t offset; unsigned len,first,end;} Ev;
typedef struct {
 FILE *file;
 Ev *events;
 size_t used,capacity;
 char *header,*buf;
 unsigned hn,frames,until,bytes,windows;
 uint64_t *starts,*ends;
} Track;
static void track_free(Track*t){
 if(t->file)fclose(t->file);
 free(t->events);free(t->header);free(t->buf);free(t->starts);free(t->ends);
 memset(t,0,sizeof(*t));
}
static int time_ass(const char*s,unsigned *out){
 unsigned h,m,sec,cs; int n=0;
 if(sscanf(s," %2u:%2u:%2u.%2u%n",&h,&m,&sec,&cs,&n)!=4||m>=60||sec>=60||h>99||cs>99||n<2||s[n-2]=='.')return 0;
 while(s[n]==' '||s[n]=='\t')n++;
 if(s[n]!=',')return 0;
 *out=((h*60+m)*60+sec)*100+cs;return 1;
}
static int record_line(Track*t,char*line,unsigned len,int64_t off,int *section,unsigned fps){
 char*s=line;
 if(!off&&len>=3&&!memcmp(s,"\xef\xbb\xbf",3))s+=3;
 while(*s==' '||*s=='\t')s++;
 if(*s=='['){
  if(!_strnicmp(s,"[Events]",8))*section=1;
  else if(*section)*section=2;
 }
 if(*section==2){
  if(!_strnicmp(s,"[Fonts]",7)||!_strnicmp(s,"[Graphics]",10)){
   fprintf(stderr,"Anexos apos Events: instale as fontes e exporte o ASS sem anexos.\n");return 0;
  }
  return 1;
 }
 if(*section==1){
  if(!_strnicmp(s,"Dialogue:",9)){
   unsigned a,b;
   char*start=strchr(s,',');char*end=start?strchr(start+1,','):NULL;
   if(!start||!end||!time_ass(start+1,&a)||!time_ass(end+1,&b))return 0;
   if(b<=a||(uint64_t)a*fps>=(uint64_t)t->frames*100)return 1;
   unsigned lo=a*fps/100,hi=(b*fps+99)/100+1;
   if(lo)lo--;
   if(hi>t->frames)hi=t->frames;
   if(t->used==t->capacity){
    size_t cap=t->capacity?t->capacity+t->capacity/2:8192;
    if(cap>SIZE_MAX/sizeof(Ev))return 0;
    Ev*tmp=realloc(t->events,cap*sizeof(Ev));if(!tmp)return 0;
    t->events=tmp;t->capacity=cap;
   }
   t->events[t->used++]=(Ev){off,len,lo,hi};
   t->starts[lo]+=len+2;t->ends[hi]+=len+2;return 1;
  }
  if(_strnicmp(s,"Format:",7)&&_strnicmp(s,"[Events]",8))return 1;
 }
 if(len+2>MAX_WINDOW-t->hn)return 0;
 memcpy(t->header+t->hn,line,len);t->hn+=len;
 t->header[t->hn++]='\r';t->header[t->hn++]='\n';return 1;
}
static int track_index(Track*t,FILE*f,unsigned frames,unsigned fps){
 t->file=f;t->frames=frames;
 t->starts=calloc(frames+1,sizeof(uint64_t));t->ends=calloc(frames+1,sizeof(uint64_t));
 t->header=malloc(MAX_WINDOW);
 if(!f||!t->header||!t->starts||!t->ends)return 0;
 unsigned cap=65536,lineNo=0;char*line=malloc(cap);if(!line)return 0;
 int64_t off=0;int section_state=0;
 for(;;){
  unsigned n=0;
  do{
   if(cap-n<2){
    if(cap>=MAX_WINDOW)goto fail;
    cap*=2;char*p=realloc(line,cap);if(!p)goto fail;line=p;
   }
   if(!fgets(line+n,cap-n,f))break;
   unsigned add=strlen(line+n);if(!add)goto fail;n+=add;
  }while(line[n-1]!='\n');
  if(!n)break;
  lineNo++;
  unsigned len=n;
  while(len&&(line[len-1]=='\n'||line[len-1]=='\r'))len--;
  line[len]=0;
  if(!record_line(t,line,len,off,&section_state,fps))goto fail;
  off+=n;
 }
 if(ferror(f)||!t->used)goto fail;
 free(line);
 char*small=realloc(t->header,t->hn+1);if(small)t->header=small;
 fprintf(stderr,"ASS: %zu eventos, %lld MiB.\n",t->used,(long long)(off>>20));
 return 1;
fail:
 fprintf(stderr,"Erro no indice ASS (linha %u). Confira UTF-8, tempos, memoria e eventos aplicados.\n",lineNo);
 free(line);return 0;
}
static int track_next(Track*t,unsigned first){
 uint64_t active=t->hn;
 for(unsigned i=0;i<first;i++){active+=t->starts[i];active-=t->ends[i+1];}
 unsigned end=first;
 while(end<t->frames){
  uint64_t next=active+t->starts[end];
  if(end>first&&next>TARGET_BYTES)break;
  if(next>MAX_WINDOW){
   fprintf(stderr,"Eventos simultaneos excedem 64 MiB no quadro %u.\n",first);return 0;
  }
  active=next;end++;
 }
 t->until=end;t->windows++;t->bytes=0;
 if(active==t->hn)return 1;
 char*b=realloc(t->buf,(size_t)active+1);if(!b)return 0;t->buf=b;
 memcpy(b,t->header,t->hn);unsigned n=t->hn;
 int64_t cursor=-1;
 for(size_t j=0;j<t->used;j++){
  Ev e=t->events[j];if(e.first>=end||e.end<=first)continue;
  if(n+e.len+2>active)return 0;
  if(cursor!=e.offset){
   if(cursor>=0&&e.offset>cursor&&e.offset-cursor<=2){
    while(cursor<e.offset){if(fgetc(t->file)==EOF)return 0;cursor++;}
   }else if(seek64(t->file,e.offset,SEEK_SET))return 0;
  }
  if(fread(b+n,1,e.len,t->file)!=e.len)return 0;
  cursor=e.offset+e.len;n+=e.len;b[n++]='\r';b[n++]='\n';
 }
 b[n]=0;t->bytes=n;return n==active;
}
