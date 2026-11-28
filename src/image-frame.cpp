// Vetro Look, GPL-3.0-or-later.
#include "image-frame.h"
#include <algorithm>
#include <cstring>
#include <iterator>
#include <thread>
#include <vector>

// Keep the row-wise paths and cache-friendly transpose for large previews.
std::shared_ptr<Image> OrientPixels(const std::shared_ptr<Image>& src,unsigned o){
 if(!src||o<2||o>8)return src;
 unsigned w=src->w,h=src->h;bool transpose=o>=5;
 auto out=std::make_shared<Image>();
 out->w=transpose?h:w;out->h=transpose?w:h;out->codec=src->codec;out->hasAlpha=src->hasAlpha;
 out->tier=src->tier;
 out->sourceW=transpose?src->SourceH():src->SourceW();
 out->sourceH=transpose?src->SourceW():src->SourceH();
 out->pixels.resize(size_t(out->w)*out->h*4);
 auto in=reinterpret_cast<const uint32_t*>(src->pixels.data());
 auto dst=reinterpret_cast<uint32_t*>(out->pixels.data());
 unsigned ow=out->w;
 if(!transpose){
  for(unsigned y=0;y<h;y++){
   const uint32_t* s=in+size_t(y)*w;
   uint32_t* d=dst+size_t(o==3||o==4?h-1-y:y)*ow;
   if(o==2||o==3)for(unsigned x=0;x<w;x++)d[w-1-x]=s[x];
   else memcpy(d,s,size_t(w)*4);
  }
 }else{
  constexpr unsigned Tile=32;
  for(unsigned y0=0;y0<h;y0+=Tile)for(unsigned x0=0;x0<w;x0+=Tile){
   unsigned ylimit=(std::min)(y0+Tile,h),xlimit=(std::min)(x0+Tile,w);
   for(unsigned y=y0;y<ylimit;y++){
    const uint32_t* s=in+size_t(y)*w;
    for(unsigned x=x0;x<xlimit;x++){
     unsigned dx=y,dy=x;
     switch(o){case 6:dx=h-1-y;break;case 7:dx=h-1-y;dy=w-1-x;break;case 8:dy=w-1-x;break;}
     dst[size_t(dy)*ow+dx]=s[x];
    }
   }
  }
 }
 return out;
}

std::shared_ptr<Image> Downsample(const std::shared_ptr<Image>& src,unsigned edge){
 if(!src||!src->w||!src->h||!edge)return {};
 unsigned longEdge=(std::max)(src->w,src->h);
 if(longEdge<=edge)return src;
 auto out=std::make_shared<Image>();
 out->w=(std::max)(1u,unsigned((uint64_t(src->w)*edge+longEdge/2)/longEdge));
 out->h=(std::max)(1u,unsigned((uint64_t(src->h)*edge+longEdge/2)/longEdge));
 out->codec=src->codec;out->hasAlpha=src->hasAlpha;
 // Reducing a frame does not change which asset it came from.
 out->sourceW=src->SourceW();out->sourceH=src->SourceH();
 out->tier=(out->w<out->sourceW||out->h<out->sourceH)?TierScreenRes:src->tier;
 out->pixels.resize(size_t(out->w)*out->h*4);
 const unsigned sw=src->w,sh=src->h,ow=out->w,oh=out->h;
 // Each output pixel is the mean of an integer box [x0,x1) x [y0,y1). The
 // boxes are computed once per column, rows are summed into one accumulator
 // line, and bands of output rows run in parallel. The result is identical to
 // a direct per-pixel box mean.
 std::vector<unsigned> left(ow),right(ow);
 for(unsigned x=0;x<ow;x++){
  left[x]=unsigned(uint64_t(x)*sw/ow);right[x]=unsigned(uint64_t(x+1)*sw/ow);
  if(right[x]<=left[x])right[x]=left[x]+1;
 }
 const uint8_t* in=src->pixels.data();uint8_t* dst=out->pixels.data();
 // 32-bit sums hold boxes up to 16 million pixels; only absurd reductions need 64.
 auto band=[&]<typename Sum>(Sum,unsigned yBegin,unsigned yEnd){
  std::vector<Sum> acc(size_t(ow)*4);
  for(unsigned y=yBegin;y<yEnd;y++){
   unsigned y0=unsigned(uint64_t(y)*sh/oh),y1=unsigned(uint64_t(y+1)*sh/oh);
   if(y1<=y0)y1=y0+1;
   std::fill(acc.begin(),acc.end(),0u);
   for(unsigned sy=y0;sy<y1;sy++){
    const uint8_t* row=in+size_t(sy)*sw*4;Sum* a=acc.data();
    for(unsigned x=0;x<ow;x++,a+=4){
     Sum s0=0,s1=0,s2=0,s3=0;
     const uint8_t* p=row+size_t(left[x])*4;const uint8_t* end=row+size_t(right[x])*4;
     for(;p<end;p+=4){s0+=p[0];s1+=p[1];s2+=p[2];s3+=p[3];}
     a[0]+=s0;a[1]+=s1;a[2]+=s2;a[3]+=s3;
    }
   }
   uint8_t* d=dst+size_t(y)*ow*4;const Sum* a=acc.data();
   for(unsigned x=0;x<ow;x++,a+=4,d+=4){
    const Sum n=Sum(right[x]-left[x])*Sum(y1-y0);
    d[0]=uint8_t(a[0]/n);d[1]=uint8_t(a[1]/n);d[2]=uint8_t(a[2]/n);d[3]=uint8_t(a[3]/n);
   }
  }
 };
 // Threads pay off only for screen-sized work; thumbnails stay on the caller.
 const uint64_t pixels=uint64_t(sw)*sh;
 unsigned threads=(std::min)({8u,(std::max)(1u,std::thread::hardware_concurrency()),
                              unsigned((std::max)(uint64_t(1),pixels/(uint64_t(1)<<20))),oh});
 const bool wide=(uint64_t(sw)/ow+2)*(uint64_t(sh)/oh+2)>(uint64_t(1)<<24);
 auto run=[&](unsigned yBegin,unsigned yEnd){
  if(wide)band(uint64_t{},yBegin,yEnd);else band(uint32_t{},yBegin,yEnd);
 };
 std::vector<std::thread> pool;
 for(unsigned t=1;t<threads;t++)pool.emplace_back(run,unsigned(uint64_t(oh)*t/threads),
                                                  unsigned(uint64_t(oh)*(t+1)/threads));
 run(0,unsigned(oh/threads));
 for(auto& worker:pool)worker.join();
 return out;
}

std::shared_ptr<Image> SampleBackdrop(const Image& src,unsigned edge){
 if(!src.w||!src.h||!edge)return {};
 auto out=std::make_shared<Image>();
 float scale=float(edge)/float((std::max)(src.w,src.h));
 out->w=(std::max)(1u,unsigned(src.w*scale));out->h=(std::max)(1u,unsigned(src.h*scale));
 out->pixels.resize(size_t(out->w)*out->h*4);out->hasAlpha=src.hasAlpha;
 // Sixteen stratified samples per output pixel preserve colour placement
 // without a full-resolution reduction in the presentation thread.
 for(unsigned y=0;y<out->h;++y)for(unsigned x=0;x<out->w;++x){
  unsigned sums[4]={};
  for(unsigned sy=0;sy<4;++sy)for(unsigned sx=0;sx<4;++sx){
   unsigned px=(std::min)(src.w-1,unsigned((x+(sx+.5f)/4)*src.w/out->w));
   unsigned py=(std::min)(src.h-1,unsigned((y+(sy+.5f)/4)*src.h/out->h));
   auto p=&src.pixels[(size_t(py)*src.w+px)*4];
   for(int c=0;c<4;++c)sums[c]+=p[c];
  }
  for(int c=0;c<4;++c)out->pixels[(size_t(y)*out->w+x)*4+c]=uint8_t(sums[c]/16);
 }
 return out;
}
bool AverageColour(const Image& src,uint8_t rgba[4]){
 if(!src.w||!src.h||src.pixels.empty())return false;
 // At most ~64x64 samples: the backdrop is a blurred wash, and walking a
 // 36 megapixel buffer to compute it is work nobody can see.
 unsigned stepX=(std::max)(1u,src.w/64),stepY=(std::max)(1u,src.h/64);
 uint64_t sum[4]={0,0,0,0},n=0;
 for(unsigned y=0;y<src.h;y+=stepY)for(unsigned x=0;x<src.w;x+=stepX){
  const uint8_t* p=&src.pixels[((size_t)y*src.w+x)*4];
  for(int c=0;c<4;c++)sum[c]+=p[c];
  n++;
 }
 if(!n)return false;
 for(int c=0;c<4;c++)rgba[c]=uint8_t(sum[c]/n);
 return true;
}

unsigned ScreenEdgeFor(unsigned viewportEdge){
 // Buckets, not exact pixels: dragging a window edge must not throw away
 // every screen-ready frame the cache is holding.
 static const unsigned buckets[]={1280,1600,2048,2560,3200,4096,5120};
 unsigned want=unsigned(viewportEdge*1.2f);
 for(unsigned b:buckets)if(b>=want)return b;
 return buckets[std::size(buckets)-1];
}
