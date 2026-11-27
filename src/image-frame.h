#pragma once
// Vetro Look, GPL-3.0-or-later.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Which rung of the decode ladder a frame came from.
enum ImageTier{TierFullRes=0,TierScreenRes=1,TierThumbRes=2};

// A decoded frame, and — separately — the asset it was decoded from.
//
// `w`/`h` are the pixels this frame actually has, which is what the renderer
// and the GPU need. `sourceW`/`sourceH` are what the file contains, which is
// what the header reports and what Save must write. Conflating the two is how
// a viewer ends up either uploading 138 MB to draw a 1400 px window, or
// silently saving somebody's photograph at a third of its resolution.
struct Image {
 unsigned w=0,h=0;                 // this frame
 std::vector<uint8_t> pixels;
 std::wstring codec; double ms=0; bool hasAlpha=false;
 unsigned sourceW=0,sourceH=0;     // the asset, after EXIF orientation
 int tier=TierFullRes;
 // Scale of this frame against the asset. 1.0 for a full-resolution decode.
 float Scale()const{return sourceW&&w?float(w)/float(sourceW):1.f;}
 unsigned SourceW()const{return sourceW?sourceW:w;}
 unsigned SourceH()const{return sourceH?sourceH:h;}
};
// EXIF orientation 1..8 applied to a premultiplied BGRA frame.
std::shared_ptr<Image> OrientPixels(const std::shared_ptr<Image>& src,unsigned orientation);

// Long edge a SCREEN frame should carry for a window whose long edge is
// `viewportEdge` device pixels. Bucketed, so a resize by a few pixels does not
// invalidate every cached frame.
unsigned ScreenEdgeFor(unsigned viewportEdge);

// Box-filtered reduction to `edge` pixels on the long side. Returns `src`
// itself when it is already small enough.
std::shared_ptr<Image> Downsample(const std::shared_ptr<Image>& src,unsigned edge);

// The average colour of an image, as the 1x1 reduction the backdrop wants.
// Reads at most a few thousand pixels regardless of source size.
bool AverageColour(const Image& src,uint8_t rgba[4]);
// A spatial colour wash with bounded work, even for a 100 MP photograph.
std::shared_ptr<Image> SampleBackdrop(const Image& src,unsigned edge=32);
