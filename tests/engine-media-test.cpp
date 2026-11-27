// Vetro Look, GPL-3.0-or-later.
#include "media.h"
#include "image-files.h"
#include "modes.h"
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace fs=std::filesystem;

int main(){
 auto nonce=std::chrono::steady_clock::now().time_since_epoch().count();
 auto sandbox=fs::temp_directory_path()/("vetro-engine-media-"+std::to_string(nonce));
 if(!fs::create_directory(sandbox))return 1;
 int failures=0;
 auto check=[&](bool ok,const char* name){
  std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n';
  if(!ok)++failures;
 };

 constexpr std::array<uint8_t,3> jpeg{0xff,0xd8,0xff};
 const auto unicodeFile=sandbox/fs::path(u8"\u0444\u043e\u0442\u043e.JPG");
 {
  std::ofstream out(unicodeFile,std::ios::binary);
  out.write(reinterpret_cast<const char*>(jpeg.data()),jpeg.size());
 }
 auto photo=RouteForPath(unicodeFile);
 check(photo.IsImage()&&photo.probed&&!photo.mislabelled,"read a native path with a Unicode name");

 const auto wrongExtension=sandbox/"photo.mp4";
 fs::copy_file(unicodeFile,wrongExtension);
 auto mislabeled=RouteForPath(wrongExtension);
 check(mislabeled.IsImage()&&mislabeled.probed&&mislabeled.mislabelled,"prefer bytes over a wrong extension");
 auto missing=RouteForPath(sandbox/"missing.MKV");
 check(missing.IsVideo()&&!missing.probed,"use the extension when the file could not be read");
#ifndef _WIN32
 const auto bytePath=sandbox/"photo-\xff.jpg";
 fs::copy_file(unicodeFile,bytePath);
 check(RouteForPath(bytePath).probed,"read a POSIX filename with non-UTF-8 bytes");
 const auto pipe=sandbox/"named-pipe.mp4";
 check(mkfifo(pipe.c_str(),0600)==0,"create the named pipe fixture");
 check(!RouteForPath(pipe).probed,"skip a named pipe without waiting for a writer");
 check(OpenImagePreview(pipe,64).error==ImageOpenError::Unavailable,
       "skip a named pipe during preview reads");
#endif

 ModeMachine modes;
 auto image=modes.Open(photo.kind);
 check(image.to==ModeState::ImagePreparing,"route opens the existing presentation state machine");
 fs::remove_all(sandbox);
 return failures?1:0;
}
