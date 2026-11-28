// Vetro Look, GPL-3.0-or-later.
#include "image-files.h"
#include "image-codecs.h"
#include "media-file.h"
#include "media.h"
#include <algorithm>
#include <string_view>

bool PreviewExtension(const std::filesystem::path& path){
 const auto nativeExtension=path.extension().native();
 std::string extension;
 for(auto c:nativeExtension){
  if(static_cast<unsigned>(c)>127)return false;
  extension.push_back(static_cast<char>(c>='A'&&c<='Z'?c-'A'+'a':c));
 }
 return extension==".jpg"||extension==".jpeg"||extension==".jfif"||
        extension==".png"||extension==".gif";
}

std::vector<std::filesystem::path> ListImageFiles(const std::filesystem::path& folder,std::error_code& error){
 std::vector<std::filesystem::path> files;
 auto fullFolder=std::filesystem::absolute(folder,error).lexically_normal();
 if(error)return files;
 for(std::filesystem::directory_iterator it(fullFolder,error),end;!error&&it!=end;it.increment(error)){
  std::error_code entryError;
  if(PreviewExtension(it->path())&&it->is_regular_file(entryError))files.push_back(it->path());
 }
 std::sort(files.begin(),files.end(),[](const auto& a,const auto& b){
  return NaturalNameLess(a.filename().native(),b.filename().native());
 });
 return files;
}

ImageOpenResult OpenImagePreview(const std::filesystem::path& file,unsigned edge,
                                 const std::function<bool()>& cancelled){
 auto stopped=[&]{return cancelled&&cancelled();};
 if(stopped())return {{},ImageOpenError::Cancelled};
 try{
  const auto bytes=ReadMediaFile(file,std::size_t{512}<<20,cancelled);
  if(stopped())return {{},ImageOpenError::Cancelled};
  if(bytes.empty())return {{},ImageOpenError::Unavailable};

  const auto route=RouteForBytes(bytes.data(),(std::min)(bytes.size(),HeaderProbeBytes));
  const std::wstring_view format=route.container;
  std::shared_ptr<Image> frame;
  if(format==L"JPEG"){
   frame=DecodeJpeg(bytes.data(),bytes.size(),edge);
  }else if(format==L"PNG"||format==L"APNG"||format==L"GIF"||format==L"Animated GIF"){
   frame=DecodeWuffs(bytes);
  }else{
   return {{},ImageOpenError::Unsupported};
  }
  if(stopped())return {{},ImageOpenError::Cancelled};
  if(!frame)return {{},ImageOpenError::DecodeFailed};
  if(edge)frame=Downsample(frame,edge);
  if(stopped())return {{},ImageOpenError::Cancelled};
  if(format!=L"JPEG"){
   // A box mean stays below 255 exactly when one of its pixels does, so the
   // reduced frame answers the question with a fraction of the reads.
   for(std::size_t i=3;i<frame->pixels.size();i+=4){
    if(frame->pixels[i]<255){frame->hasAlpha=true;break;}
   }
  }
  return {std::move(frame),ImageOpenError::None};
 }catch(const std::exception&){
  return {{},ImageOpenError::DecodeFailed};
 }
}
