#pragma once
#include "image-frame.h"
#include <windows.h>
#include <functional>

// `cancelled` is polled during long RAW work: switching photographs must not
// leave a demosaic of the previous one running to completion.
std::shared_ptr<Image> Decode(const std::wstring& path, std::wstring& error,
                              const std::function<bool()>& cancelled = {});
// Cheapest path to a small image: embedded RAW preview or a scaled JPEG decode.
// Returns null for formats that have no such shortcut; decode those in full.
std::shared_ptr<Image> DecodeThumb(const std::wstring& path, unsigned maxEdge);
// Decoder-native (or streaming) screen decode for formats where going through
// a full BGRA Image would be avoidable work. Returns null when the format has
// no specialised path, so pipeline.cpp can retain its measured fallback.
std::shared_ptr<Image> DecodeRenderReady(const std::wstring& path, unsigned maxEdge,
                                         const std::function<bool()>& cancelled = {});
std::shared_ptr<Image> DecodePsd(const uint8_t* bytes, size_t size,
                                 const uint8_t** jpegPreview, size_t* jpegSize,
                                 std::wstring* variantError = nullptr);
std::shared_ptr<Image> DecodePsdScreen(const uint8_t* bytes, size_t size,
                                       unsigned maxEdge,
                                       std::wstring* variantError = nullptr);
bool Supported(const std::wstring& path);
std::wstring ExplorerSelection(HWND window);
bool ExplorerCanPreview(HWND window);
