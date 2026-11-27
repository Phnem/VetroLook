// Vetro Look, GPL-3.0-or-later.
#include "image-frame.h"
#include <algorithm>
#include <cstring>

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
