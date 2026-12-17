static int estimate(Reader*d,ZSTD_CCtx*ctx){
 unsigned groups=(d->h.frames+GOP-1)/GOP,used=0;
 unsigned long long totals[4]={0};unsigned long long all=0,part=0;
 for(unsigned i=0;i<d->h.frames;i++)all+=d->idx[i].n;
 if(!all)return 0;
 unsigned stride=groups>=200?12:(groups>=50?4:1);
 for(unsigned j=0;j<groups;j+=stride){
  unsigned group=j,choices=0,seed=12345+65537*j;
  for(unsigned g=j;g<groups&&g<j+stride;g++){
   int visible=0;
   for(unsigned i=g*GOP;i<(g+1)*GOP&&i<d->h.frames;i++)if(d->idx[i].mode){visible=1;break;}
   if(visible){seed=seed*1664525u+1013904223u;if(seed%(++choices)==0)group=g;}
  }
  if(!choices)continue;
  for(int q=0;q<=3;q++){
   d->last=-1;memset(d->canvas,0,KFX_PIX*4);
   for(unsigned i=group*GOP;i<(group+1)*GOP&&i<d->h.frames;i++){
    if(!get2(d,i))return 0;
    KFrame r=d->idx[i];if(!r.mode)continue;
    if(r.w%16)return 0;
    if(!q)part+=r.n;
    r.mode=(i%GOP==0||!d->idx[i-1].mode)?1:2;
    size_t bytes=encode(r,q)-d->tmp;
    size_t n=ZSTD_compress2(ctx,d->buf,ZSTD_compressBound(BLOCK),d->tmp,bytes);
    if(ZSTD_isError(n))return 0;
    totals[q]+=n;
    d->last=(int)i-1;commit(d,r);d->last=i;
   }
  }
  printf("Amostra %u | quadro %u de %u\n",++used,group*GOP,d->h.frames);fflush(stdout);
 }
 if(!part)return 0;
 printf("Estimativas por amostragem (%.1f%% dos blocos em bytes). Nao sao garantia.\n",100.*part/all);
 for(int q=0;q<=3;q++)printf("Modo %d: %.1f MB | erro maximo %d/255\n",q,(d->h.data+totals[q]*(double)all/part)/1e6,q);
 return 1;
}
