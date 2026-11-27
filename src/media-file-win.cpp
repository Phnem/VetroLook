// Vetro Look, GPL-3.0-or-later.
#include "media-file.h"
#include "media.h"
#include <windows.h>
#include <algorithm>
#include <cwctype>

std::size_t ReadMediaHeader(const std::filesystem::path& path,std::span<uint8_t> buffer){
 // A camera import or a screen recorder may still be writing this file.
 HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,
  FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
  FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
 if(file==INVALID_HANDLE_VALUE)return 0;
 DWORD read=0;
 bool ok=ReadFile(file,buffer.data(),static_cast<DWORD>(buffer.size()),&read,nullptr)!=FALSE;
 CloseHandle(file);
 return ok?read:0;
}

std::wstring MediaSignature(const std::wstring& path){
 WIN32_FILE_ATTRIBUTE_DATA info{};
 uint64_t size=0,written=0;
 if(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&info)){
  size=(uint64_t(info.nFileSizeHigh)<<32)|info.nFileSizeLow;
  written=(uint64_t(info.ftLastWriteTime.dwHighDateTime)<<32)|info.ftLastWriteTime.dwLowDateTime;
 }
 std::error_code ec;
 auto absolute=std::filesystem::absolute(std::filesystem::path(path),ec);
 auto normalised=ec?path:absolute.wstring();
 std::transform(normalised.begin(),normalised.end(),normalised.begin(),towlower);
 return normalised+L"|"+std::to_wstring(size)+L"|"+std::to_wstring(written);
}
