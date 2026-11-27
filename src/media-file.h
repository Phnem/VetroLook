#pragma once
// Vetro Look, GPL-3.0-or-later.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <vector>

std::size_t ReadMediaHeader(const std::filesystem::path& path,std::span<uint8_t> buffer);

std::vector<uint8_t> ReadMediaFile(const std::filesystem::path& path,std::size_t maxBytes,
                                   const std::function<bool()>& cancelled);
