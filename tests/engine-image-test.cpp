// Vetro Look, GPL-3.0-or-later.
#include "image-codecs.h"
#include "image-files.h"
#include "media-file.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace{

std::vector<uint8_t> ReadFixture(const std::filesystem::path& path){
 std::ifstream file(path,std::ios::binary);
 if(!file)throw std::runtime_error("could not open the codec fixture");
 return {std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
}

}

int main(int argc,char** argv){
 if(argc!=2)return 2;
 std::filesystem::path fixtures(argv[1]);
 int failures=0;
 auto check=[&](bool ok,const char* name){
  std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n';
  if(!ok)++failures;
 };

 try{
  std::error_code error;
  auto catalog=ListImageFiles(fixtures,error);
  check(!error&&catalog.size()>2,"index a real folder of portable image formats");
  auto file=OpenImagePreview(fixtures/"testorig.jpg",96);
  check(file.frame&&file.frame->w==96&&file.error==ImageOpenError::None,
        "open a JPEG from a native path and fit the preview edge");
  check(OpenImagePreview(fixtures/"testorig.ppm",96).error==ImageOpenError::Unsupported,
        "report an unsupported format separately from a read error");
  check(OpenImagePreview(fixtures/"missing.jpg",96).error==ImageOpenError::Unavailable,
        "report a missing image");
  check(OpenImagePreview(fixtures/"testorig.jpg",96,[]{return true;}).error==ImageOpenError::Cancelled,
        "cancel before reading a native path");

  auto jpeg=ReadFixture(fixtures/"testorig.jpg");
  auto full=DecodeJpeg(jpeg.data(),jpeg.size());
  check(full->w>full->h&&full->h>0&&full->tier==TierFullRes&&
        full->pixels.size()==size_t(full->w)*full->h*4,"JPEG decodes to full-size BGRA");

  auto edge=full->w/2;
  auto preview=DecodeJpeg(jpeg.data(),jpeg.size(),edge);
  check(preview->w>=edge&&preview->w<full->w&&preview->tier==TierScreenRes&&
        preview->SourceW()==full->w&&preview->SourceH()==full->h,
        "DCT scaling preserves source dimensions");

  // APP1 with a little-endian TIFF IFD containing EXIF orientation 6.
  const std::array<uint8_t,36> orientation={
   0xff,0xe1,0,34,'E','x','i','f',0,0,'I','I',42,0,8,0,0,0,
   1,0,0x12,1,3,0,1,0,0,0,6,0,0,0,0,0,0,0
  };
  jpeg.insert(jpeg.begin()+2,orientation.begin(),orientation.end());
  auto rotated=DecodeJpeg(jpeg.data(),jpeg.size(),edge);
  auto expected=OrientPixels(preview,6);
  check(rotated->w==preview->h&&rotated->h==preview->w&&
        rotated->SourceW()==full->h&&rotated->SourceH()==full->w&&
        rotated->pixels==expected->pixels,
        "EXIF orientation is applied to scaled pixels and source dimensions");

  auto png=DecodeWuffs(ReadFixture(fixtures/"testorig.png"));
  check(png&&png->w==full->w&&png->h==full->h&&
        png->pixels.size()==full->pixels.size(),"Wuffs decodes PNG to BGRA");
  check(!DecodeWuffs({0x89,0x50,0x4e,0x47}),"Wuffs rejects a truncated PNG");

  const std::vector<uint8_t> gif={
   'G','I','F','8','9','a',1,0,1,0,0x80,0,0,0,0,0,255,255,255,
   0x2c,0,0,0,0,1,0,1,0,0,2,2,0x44,1,0,0x3b
  };
  auto gifFrame=DecodeWuffs(gif);
  check(gifFrame&&gifFrame->w==1&&gifFrame->h==1&&gifFrame->pixels.size()==4,
        "Wuffs decodes a GIF frame to BGRA");

  auto exact=Downsample(full,edge);
  check(exact&&exact->w==edge&&exact->h<full->h&&
        exact->SourceW()==full->w&&exact->SourceH()==full->h&&exact->tier==TierScreenRes,
        "box filtering fits the target and keeps the original dimensions");
  check(Downsample(full,full->w)==full,"reuse a frame already within the target edge");

  // The banded, threaded reduction must give the bytes of a direct box mean.
  auto reference=[](const Image& src,unsigned w,unsigned h){
   std::vector<uint8_t> out(size_t(w)*h*4);
   for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
    uint64_t sum[4]={},n=0;
    unsigned x0=unsigned(uint64_t(x)*src.w/w),x1=unsigned(uint64_t(x+1)*src.w/w);
    unsigned y0=unsigned(uint64_t(y)*src.h/h),y1=unsigned(uint64_t(y+1)*src.h/h);
    if(x1<=x0)x1=x0+1;
    if(y1<=y0)y1=y0+1;
    for(unsigned sy=y0;sy<y1;sy++)for(unsigned sx=x0;sx<x1;sx++,n++)
     for(int c=0;c<4;c++)sum[c]+=src.pixels[(size_t(sy)*src.w+sx)*4+c];
    for(int c=0;c<4;c++)out[(size_t(y)*w+x)*4+c]=uint8_t(sum[c]/n);
   }
   return out;
  };
  bool same=true;
  uint32_t seed=12345;
  for(auto size:{std::array<unsigned,3>{3001,1999,1280},{4096,4096,2560},{257,3,100},{7,9000,1}}){
   auto noise=std::make_shared<Image>();
   noise->w=size[0];noise->h=size[1];noise->pixels.resize(size_t(size[0])*size[1]*4);
   for(auto& byte:noise->pixels){seed=seed*1664525u+1013904223u;byte=uint8_t(seed>>24);}
   auto reduced=Downsample(noise,size[2]);
   same=same&&reduced&&reduced->pixels==reference(*noise,reduced->w,reduced->h);
  }
  check(same,"threaded box reduction matches the direct box mean byte for byte");

  using Name=std::filesystem::path::string_type;
  auto name=[](const char* text){return std::filesystem::path(text).native();};
  std::vector<Name> names={name("IMG_10.jpg"),name("b.png"),name("IMG_2.jpg"),
                           name("A.png"),name("img_1.jpg")};
  std::sort(names.begin(),names.end(),NaturalNameLess);
  check(names==std::vector<Name>{name("A.png"),name("b.png"),name("img_1.jpg"),
                                 name("IMG_2.jpg"),name("IMG_10.jpg")},
        "catalog order is case-insensitive and numeric like a file manager");
  check(ScreenEdgeFor(1000)==1280&&ScreenEdgeFor(1920)==2560,
        "screen preview sizes use the existing viewport buckets");
  auto backdrop=SampleBackdrop(*full,32);
  check(backdrop&&backdrop->w>=31&&backdrop->w<=32&&backdrop->h>0&&backdrop->h<backdrop->w,
        "sample the existing backdrop size");
  uint8_t average[4]{};
  check(AverageColour(*full,average)&&average[3]==255,"average colour keeps the opaque alpha channel");
 }catch(const std::exception& error){
  std::cerr<<error.what()<<'\n';
  return 1;
 }
 return failures?1:0;
}
