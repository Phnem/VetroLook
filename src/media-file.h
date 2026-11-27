#pragma once
// Vetro Look, GPL-3.0-or-later.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

std::size_t ReadMediaHeader(const std::filesystem::path& path,std::span<uint8_t> buffer);
