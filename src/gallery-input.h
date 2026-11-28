// Vetro Look, GPL-3.0-or-later.
#pragma once
#include <vector>

struct Image;

namespace vetro {
std::vector<float> PrepareGalleryInput(const Image &image);
}
