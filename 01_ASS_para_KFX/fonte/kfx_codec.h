/* KFX1: independently seekable cropped, premultiplied BGRA frames.
   LZ4 block codec implemented against the public block format specification.
   No external runtime dependency. */
#ifndef KFX_CODEC_H
#define KFX_CODEC_H
typedef unsigned int K32;
typedef unsigned char K8;
#define KFX_W 1280u
#define KFX_H 720u
#define KFX_PIX (KFX_W*KFX_H)
#define KFX_MAXFILE 0xf0000000u
#define KFX_MAGIC 0x3158464bu
#define KFX_HSIZE 32u
#define KFX_RSIZE 28u
#define KFX_BOUND (KFX_PIX*4u + KFX_PIX*4u/255u + 32u)
typedef struct {K32 magic,header,w,h,fps,frames,index,data;} KHeader;
typedef struct {K32 x,y,w,h,off,n,mode;} KFrame;
static int ksame(const KFrame*a,const KFrame*b){return a->x==b->x&&a->y==b->y&&a->w==b->w&&a->h==b->h&&a->off==b->off&&a->n==b->n&&a->mode==b->mode;}
static int kheader_valid(const KHeader*h,K32 size){return h->magic==KFX_MAGIC&&h->header==KFX_HSIZE&&h->w==KFX_W&&h->h==KFX_H&&(h->fps>=10&&h->fps<=60)&&h->frames>0&&h->frames<=h->fps*3600u&&h->index==KFX_HSIZE&&h->data==h->index+h->frames*KFX_RSIZE&&h->data<=size&&size<=KFX_MAXFILE;}
static int kindex_valid(const KHeader*h,const KFrame*f,K32 size){K32 i,end=h->data;for(i=0;i<h->frames;i++){const KFrame*r=f+i;K32 raw;if(!r->mode){if(r->x||r->y||r->w||r->h||r->off||r->n)return 0;continue;}
 if(r->x>=KFX_W||r->y>=KFX_H||!r->w||!r->h||r->w>KFX_W-r->x||r->h>KFX_H-r->y)return 0;
 raw=r->w*r->h*4u;if((r->mode==1&&r->n!=raw)||(r->mode==2&&(!r->n||r->n>=raw))||(r->mode!=1&&r->mode!=2))return 0;
 if(i&&ksame(r,r-1))continue;
 if(r->off!=end||r->n>size-end)return 0;end+=r->n;
 }return end==size;}
static int klength(const K8**p,const K8*end,K32*len,K32 max){K32 b;do{if(*p>=end)return 0;b=*(*p)++;if(*len>max||b>max-*len)return 0;*len+=b;}while(b==255);return 1;}
/* Strictly bounded decoder: all offsets, input and output lengths checked. */
static int kdecode(const K8*src,K32 ns,K8*dst,K32 nd){const K8*p=src,*end=src+ns;K32 o=0;while(p<end){K32 tok=*p++,lit=tok>>4,m,off,i;if(lit==15&&!klength(&p,end,&lit,nd))return 0;if(lit>(K32)(end-p)||lit>nd-o)return 0;for(i=0;i<lit;i++)dst[o+i]=p[i];p+=lit;o+=lit;if(p==end)return o==nd;if(end-p<2)return 0;off=p[0]|((K32)p[1]<<8);p+=2;if(!off||off>o)return 0;m=(tok&15)+4;if((tok&15)==15&&!klength(&p,end,&m,nd))return 0;if(m>nd-o)return 0;
 /* Fast paths for non-overlapping and repeated pixels. */
 if(off>=4){for(i=0;i+4<=m;i+=4){K32 at=o+i-off;dst[o+i]=dst[at];dst[o+i+1]=dst[at+1];dst[o+i+2]=dst[at+2];dst[o+i+3]=dst[at+3];}for(;i<m;i++)dst[o+i]=dst[o+i-off];}else for(i=0;i<m;i++)dst[o+i]=dst[o+i-off];o+=m;
 }return 0;}
#ifdef KFX_ENCODER
static K32 kread32(const K8*p){return (K32)p[0]|((K32)p[1]<<8)|((K32)p[2]<<16)|((K32)p[3]<<24);}
static K32 khash(K32 v){return (v*2654435761u)>>16;}
static K8* kputlen(K8*p,K32 n){while(n>=255){*p++=255;n-=255;}*p++=(K8)n;return p;}
/* Caller provides >= n+n/255+32 bytes and a 65536-entry hash table. */
static K32 kencode(const K8*s,K32 n,K8*out,K32*table){K32 i,pos=0,anchor=0;K8*p=out;for(i=0;i<65536;i++)table[i]=0xffffffffu;
 while(pos+12<=n){K32 hash=khash(kread32(s+pos)),old=table[hash],m,lit,ml,off,j;table[hash]=pos;if(old==0xffffffffu||pos-old>65535||kread32(s+old)!=kread32(s+pos)){pos++;continue;}m=4;while(pos+m<n-5&&s[old+m]==s[pos+m])m++;lit=pos-anchor;ml=m-4;off=pos-old;*p++=(K8)(((lit<15?lit:15)<<4)|(ml<15?ml:15));if(lit>=15)p=kputlen(p,lit-15);for(j=anchor;j<pos;j++)*p++=s[j];*p++=(K8)off;*p++=(K8)(off>>8);if(ml>=15)p=kputlen(p,ml-15);pos+=m;anchor=pos;if(pos>=2&&pos+2<n)table[khash(kread32(s+pos-2))]=pos-2;
 }
 i=n-anchor;*p++=(K8)((i<15?i:15)<<4);if(i>=15)p=kputlen(p,i-15);while(anchor<n)*p++=s[anchor++];return (K32)(p-out);}
#endif
#endif
