// Vetro Look, GPL-3.0-or-later.
#include "media-file.h"
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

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
