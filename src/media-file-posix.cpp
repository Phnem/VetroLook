// Vetro Look, GPL-3.0-or-later.
#include "media-file.h"
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

bool NaturalNameLess(const std::string& a,const std::string& b){
 // Names are bytes here; ASCII letters fold, digit runs compare by value and
 // everything else by byte, with a raw comparison breaking ties.
 auto digit=[](unsigned char c){return c>='0'&&c<='9';};
 auto fold=[](unsigned char c){return c>='A'&&c<='Z'?static_cast<unsigned char>(c-'A'+'a'):c;};
 std::size_t i=0,j=0;
 while(i<a.size()&&j<b.size()){
  const unsigned char ca=a[i],cb=b[j];
  if(digit(ca)&&digit(cb)){
   std::size_t ia=i,jb=j;
   while(ia<a.size()&&a[ia]=='0')++ia;
   while(jb<b.size()&&b[jb]=='0')++jb;
   std::size_t ea=ia,eb=jb;
   while(ea<a.size()&&digit(a[ea]))++ea;
   while(eb<b.size()&&digit(b[eb]))++eb;
   if(ea-ia!=eb-jb)return ea-ia<eb-jb;
   if(int order=a.compare(ia,ea-ia,b,jb,eb-jb))return order<0;
   i=ea;j=eb;
   continue;
  }
  if(fold(ca)!=fold(cb))return fold(ca)<fold(cb);
  ++i;++j;
 }
 if(i<a.size()||j<b.size())return j<b.size();
 return a<b;
}

std::size_t ReadMediaHeader(const std::filesystem::path& path,std::span<uint8_t> buffer){
 // A named pipe would otherwise block on open when no writer is connected.
 int file=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NONBLOCK);
 if(file<0)return 0;
 struct stat info{};
 ssize_t count=0;
 if(fstat(file,&info)==0&&S_ISREG(info.st_mode)){
  do{
   count=read(file,buffer.data(),buffer.size());
  }while(count<0&&errno==EINTR);
 }
 close(file);
 return count>0?static_cast<std::size_t>(count):0;
}

std::vector<uint8_t> ReadMediaFile(const std::filesystem::path& path,std::size_t maxBytes,
                                   const std::function<bool()>& cancelled){
 int file=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NONBLOCK);
 if(file<0)return {};
 struct Guard{int file;~Guard(){close(file);}} owner{file};
 struct stat info{};
 if(fstat(file,&info)!=0||!S_ISREG(info.st_mode)||info.st_size<=0||
    static_cast<uintmax_t>(info.st_size)>maxBytes)return {};

 std::vector<uint8_t> bytes(static_cast<std::size_t>(info.st_size));
 for(std::size_t at=0;at<bytes.size();){
  if(cancelled&&cancelled())return {};
  auto chunk=(std::min)(bytes.size()-at,std::size_t{1}<<20);
  auto count=read(file,bytes.data()+at,chunk);
  if(count<0&&errno==EINTR)continue;
  if(count<=0)return {};
  at+=static_cast<std::size_t>(count);
 }
 return bytes;
}
