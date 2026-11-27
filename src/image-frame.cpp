// Vetro Look, GPL-3.0-or-later.
#include "image-frame.h"
#include <algorithm>
#include <cstring>
#include <iterator>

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
 for(unsigned y=0;y<out->h;y++)for(unsigned x=0;x<out->w;x++){
  uint64_t sum[4]={0,0,0,0};uint64_t n=0;
  unsigned x0=unsigned(uint64_t(x)*src->w/out->w),x1=unsigned(uint64_t(x+1)*src->w/out->w);
  unsigned y0=unsigned(uint64_t(y)*src->h/out->h),y1=unsigned(uint64_t(y+1)*src->h/out->h);
  if(x1<=x0)x1=x0+1;if(y1<=y0)y1=y0+1;
  for(unsigned sy=y0;sy<y1;sy++)for(unsigned sx=x0;sx<x1;sx++){
   const uint8_t* p=&src->pixels[((size_t)sy*src->w+sx)*4];
   for(int c=0;c<4;c++)sum[c]+=p[c];
   n++;
  }
  uint8_t* d=&out->pixels[((size_t)y*out->w+x)*4];
  for(int c=0;c<4;c++)d[c]=n?uint8_t(sum[c]/n):0;
 }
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
