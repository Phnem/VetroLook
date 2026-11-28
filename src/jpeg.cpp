// Vetro Look, GPL-3.0-or-later.
#include "image-codecs.h"
#include "exif.h"
#include <turbojpeg.h>
#include <algorithm>
#include <climits>
#include <stdexcept>

static void Check(bool ok){if(!ok)throw std::runtime_error("decode");}

// maxEdge asks the JPEG decoder for the smallest DCT scaling that still covers
// that long edge; a filmstrip thumbnail never pays for a full-size decode.
std::shared_ptr<Image> DecodeJpeg(const uint8_t* bytes,size_t size,unsigned maxEdge){
 Check(bytes&&size);
 auto tj=tj3Init(TJINIT_DECOMPRESS);Check(tj!=nullptr);
 struct Guard{tjhandle p;~Guard(){tj3Destroy(p);}} guard{tj};
 Check(tj3DecompressHeader(tj,bytes,size)==0);
 int fullW=tj3Get(tj,TJPARAM_JPEGWIDTH),fullH=tj3Get(tj,TJPARAM_JPEGHEIGHT);
 int w=fullW,h=fullH;
 if(maxEdge&&unsigned((std::max)(fullW,fullH))>maxEdge){
  int count=0;auto factors=tj3GetScalingFactors(&count);
  for(int i=0;i<count;i++){
   // Only 1/1, 1/2, 1/4 and 1/8 have SIMD inverse DCTs. A 45 MP photo takes
   // 118 ms at 3/8 against 107 ms at 1/2, and 3/4 is slower than full size.
   if(factors[i].num!=1)continue;
   int sw=TJSCALED(fullW,factors[i]),sh=TJSCALED(fullH,factors[i]);
   if(unsigned((std::max)(sw,sh))<maxEdge||int64_t(sw)*sh>=int64_t(w)*h)continue;
   if(tj3SetScalingFactor(tj,factors[i])==0){w=sw;h=sh;}
  }
 }
 Check(w>0&&h>0&&uint64_t(w)*h<=100000000);
 auto im=std::make_shared<Image>();
 im->w=unsigned(w);im->h=unsigned(h);
 im->pixels.resize(size_t(w)*h*4);
 Check(tj3Decompress8(tj,bytes,size,im->pixels.data(),0,TJPF_BGRA)==0);im->codec=L"libjpeg-turbo";
 // The asset is the full JPEG, whatever DCT scaling this decode used.
 im->sourceW=unsigned(fullW);im->sourceH=unsigned(fullH);
 im->tier=(w<fullW||h<fullH)?TierScreenRes:TierFullRes;
 easyexif::EXIFInfo exif; exif.clear();
 if(size<=UINT_MAX&&exif.parseFrom(bytes,unsigned(size))==0)im=OrientPixels(im,exif.Orientation);
 return im;
}
