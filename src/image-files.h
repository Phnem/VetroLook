#pragma once
// Vetro Look, GPL-3.0-or-later.
#include "image-frame.h"
#include <filesystem>
#include <functional>
#include <system_error>

enum class ImageOpenError{None,Unavailable,Unsupported,DecodeFailed,Cancelled};

struct ImageOpenResult{
 std::shared_ptr<Image> frame;
 ImageOpenError error=ImageOpenError::None;
};

// An initial catalog for folders of images handled by the portable decoders.
std::vector<std::filesystem::path> ListImageFiles(const std::filesystem::path& folder,std::error_code& error);

// Decode a native path to one SDR preview, scaled down to edge. Zero requests full size.
ImageOpenResult OpenImagePreview(const std::filesystem::path& file,unsigned edge,
                                 const std::function<bool()>& cancelled={});
