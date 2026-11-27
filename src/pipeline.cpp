// Vetro Look, GPL-3.0-or-later.
#include "pipeline.h"
#include <libraw/libraw.h>
#include <algorithm>
#include <chrono>
#include <filesystem>

RawStageMetrics MeasureRawStages(const std::wstring& path,bool halfSize){
 RawStageMetrics result;
 if(!IsRawPath(path)){result.error=L"not RAW";return result;}
 using Clock=std::chrono::steady_clock;
 auto elapsed=[](Clock::time_point at){
  return std::chrono::duration<double,std::milli>(Clock::now()-at).count();
 };
 try{
  LibRaw raw;
  auto started=Clock::now();int status=raw.open_file(path.c_str());result.parseMs=elapsed(started);
  if(status!=LIBRAW_SUCCESS){result.error=L"parse failed";return result;}
  result.rawWidth=raw.imgdata.sizes.raw_width;result.rawHeight=raw.imgdata.sizes.raw_height;
  raw.imgdata.params.output_bps=8;raw.imgdata.params.use_camera_wb=1;
  raw.imgdata.params.half_size=halfSize?1:0;raw.imgdata.params.user_qual=halfSize?0:3;
  started=Clock::now();status=raw.unpack();result.unpackMs=elapsed(started);
  if(status!=LIBRAW_SUCCESS){result.error=L"unpack failed";return result;}
  // LibRaw's unpacked Bayer storage is ushort for the ordinary mosaic path.
  // Non-Bayer/Foveon variants are reported as zero rather than guessed.
  if(raw.imgdata.rawdata.raw_image)
   result.bayerBytes=uint64_t(result.rawWidth)*result.rawHeight*sizeof(ushort);
  started=Clock::now();status=raw.dcraw_process();result.demosaicAndColorMs=elapsed(started);
  if(status!=LIBRAW_SUCCESS){result.error=L"dcraw_process failed";return result;}
  int error=0;started=Clock::now();
  auto processed=raw.dcraw_make_mem_image(&error);
  std::unique_ptr<libraw_processed_image_t,decltype(&LibRaw::dcraw_clear_mem)>
   owner(processed,LibRaw::dcraw_clear_mem);
  if(!processed||error||processed->type!=LIBRAW_IMAGE_BITMAP||processed->colors<3||processed->bits!=8){
   result.error=L"RGB image failed";return result;
  }
  result.outputWidth=processed->width;result.outputHeight=processed->height;
  std::vector<uint8_t> bgra(size_t(result.outputWidth)*result.outputHeight*4);
  for(size_t i=0;i<size_t(result.outputWidth)*result.outputHeight;i++){
   bgra[i*4]=processed->data[i*processed->colors+2];
   bgra[i*4+1]=processed->data[i*processed->colors+1];
   bgra[i*4+2]=processed->data[i*processed->colors];bgra[i*4+3]=255;
  }
  result.rgbCopyMs=elapsed(started);result.success=true;return result;
 }catch(...){result.error=L"exception";return result;}
}

bool IsRawPath(const std::wstring& path){
 auto extension=std::filesystem::path(path).extension().wstring();
 for(auto& c:extension)c=towlower(c);
 return !extension.empty()&&
  std::wstring(L"|.cr2|.cr3|.nef|.arw|.dng|.raf|.rw2|.orf|.pef|").find(L"|"+extension+L"|")!=std::wstring::npos;
}

std::shared_ptr<Image> DecodeRawHalf(const std::wstring& path,const std::function<bool()>& cancelled){
 if(!IsRawPath(path))return {};
 try{
  LibRaw raw;
  if(cancelled)raw.set_progress_handler([](void* state,enum LibRaw_progress,int,int){
   return (*static_cast<const std::function<bool()>*>(state))()?1:0;
  },(void*)&cancelled);
  if(raw.open_file(path.c_str())!=LIBRAW_SUCCESS)return {};
  // half_size drops the demosaic entirely: each output pixel comes from one
  // Bayer quad. At fit-to-window that is indistinguishable from the full
  // develop, and it is around five times faster.
  raw.imgdata.params.output_bps=8;
  raw.imgdata.params.use_camera_wb=1;
  raw.imgdata.params.half_size=1;
  raw.imgdata.params.user_qual=0;
  raw.imgdata.params.no_auto_bright=0;
  if(raw.unpack()!=LIBRAW_SUCCESS)return {};
  if(cancelled&&cancelled())return {};
  if(raw.dcraw_process()!=LIBRAW_SUCCESS)return {};
  if(cancelled&&cancelled())return {};
  int error=0;
  auto processed=raw.dcraw_make_mem_image(&error);
  std::unique_ptr<libraw_processed_image_t,decltype(&LibRaw::dcraw_clear_mem)>
   owner(processed,LibRaw::dcraw_clear_mem);
  if(!processed||error||processed->type!=LIBRAW_IMAGE_BITMAP||processed->colors<3||processed->bits!=8)return {};
  auto out=std::make_shared<Image>();
  out->w=processed->width;out->h=processed->height;
  if(!out->w||!out->h||uint64_t(out->w)*out->h>100000000ull)return {};
  out->pixels.resize(size_t(out->w)*out->h*4);
  for(size_t i=0;i<size_t(out->w)*out->h;i++){
   for(int c=0;c<3;c++)out->pixels[i*4+c]=processed->data[i*processed->colors+2-c];
   out->pixels[i*4+3]=255;
  }
  out->codec=L"LibRaw · half-size develop";
  // Half-size means exactly that: the asset is twice this in each direction.
  out->sourceW=out->w*2;out->sourceH=out->h*2;out->tier=TierScreenRes;
  // LibRaw reports dcraw flip codes, not EXIF orientation numbers.
  int flip=raw.imgdata.sizes.flip;
  return OrientPixels(out,unsigned(flip==3?3:flip==5?8:flip==6?6:1));
 }catch(...){return {};}
}

std::shared_ptr<Image> DecodeScreen(const std::wstring& path,unsigned edge,
                                    const std::function<bool()>& cancelled){
 // Step one for every format: whatever the file hands over cheaply. For RAW
 // that is the camera's embedded JPEG, for JPEG a DCT-scaled decode.
 auto quick=DecodeThumb(path,edge);
 if(quick&&(std::max)(quick->w,quick->h)>=edge){
  // DCT and embedded-preview dimensions are discrete. Keep a close decoder
  // frame, but do one worker-side box reduction when it carries >10% extra
  // edge (and therefore >21% extra upload bytes). The cache/GPU then hold the
  // render bucket, not whichever native size happened to be available.
  if((std::max)(quick->w,quick->h)>uint64_t(edge)*11/10)return Downsample(quick,edge);
  return quick;
 }
 if(cancelled&&cancelled())return quick;
 if(IsRawPath(path)){
  // The embedded preview is too small for this window — some bodies store a
  // 1600 px JPEG. A half-size develop is the next rung, still far short of a
  // full demosaic.
  if(auto half=DecodeRawHalf(path,cancelled)){
   if((std::max)(half->w,half->h)>edge)return Downsample(half,edge);
   return half;
  }
  return quick;
 }
 // A PSD thumbnail can be only 160 px wide. It is an excellent immediate
 // preview, but not a render-ready frame for a desktop viewport. Give native
 // screen decoders a chance to produce the next rung before accepting it.
 if(auto native=DecodeRenderReady(path,edge,cancelled))return native;
 if(quick)return quick;
 std::wstring error;
 auto full=Decode(path,error,cancelled);
 if(!full)return {};
 return Downsample(full,edge);
}
