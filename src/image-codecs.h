#pragma once
// Vetro Look, GPL-3.0-or-later.
#include "image-frame.h"
#include <cstddef>

// Decode a complete JPEG byte buffer, using DCT scaling for a nonzero edge.
// Retains the source dimensions after EXIF orientation. Throws on decode failure.
std::shared_ptr<Image> DecodeJpeg(const uint8_t* bytes,std::size_t size,unsigned maxEdge=0);
std::shared_ptr<Image> DecodeWuffs(const std::vector<uint8_t>& data);
