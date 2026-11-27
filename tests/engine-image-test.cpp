// Vetro Look, GPL-3.0-or-later.
#include "image-codecs.h"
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
 }catch(const std::exception& error){
  std::cerr<<error.what()<<'\n';
  return 1;
 }
 return failures?1:0;
}
