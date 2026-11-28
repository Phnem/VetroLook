// Vetro Look, GPL-3.0-or-later.
#include "gallery-input.h"
#include "image-frame.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace vetro {

// The 2.4.1 resampler: separable antialiased bilinear in Pillow's 8-bit
// fixed point, composited on paper white, ImageNet normalisation, NCHW.
std::vector<float> PrepareGalleryInput(const Image &image)
{
    if (!image.w || !image.h || image.pixels.size() != size_t(image.w) * image.h * 4)
        throw std::runtime_error("invalid thumbnail");
    std::vector<float> rgb(3 * 224 * 224);
    const float means[] = {.485f, .456f, .406f}, deviations[] = {.229f, .224f, .225f};
    constexpr int Bits = 22, One = 1 << Bits;
    struct Weights {
        unsigned first = 0;
        std::vector<int> values;
    };
    auto weights = [](unsigned size) {
        std::vector<Weights> all(224);
        const double scale = double(size) / 224, filter = std::max(1., scale);
        for (unsigned x = 0; x < 224; x++) {
            const double center = (x + .5) * scale;
            const int first = std::max(0, int(center - filter + .5));
            const int last = std::min(int(size), int(center + filter + .5));
            all[x].first = unsigned(first);
            std::vector<double> values;
            double sum = 0;
            for (int i = first; i < last; i++) {
                const double weight = std::max(0., 1. - std::abs((i - center + .5) / filter));
                values.push_back(weight);
                sum += weight;
            }
            for (double weight : values)
                all[x].values.push_back(int(.5 + weight / sum * One));
        }
        return all;
    };
    const auto wx = weights(image.w), wy = weights(image.h);
    std::vector<uint8_t> source(size_t(image.w) * image.h * 3), horizontal(size_t(224) * image.h * 3);
    const unsigned background[] = {248, 240, 222};
    for (size_t i = 0; i < size_t(image.w) * image.h; i++) {
        for (unsigned c = 0; c < 3; c++)
            source[i * 3 + c] = uint8_t(std::min(255u, unsigned(image.pixels[i * 4 + 2 - c]) +
                                                           (background[c] * (255 - image.pixels[i * 4 + 3]) + 127) / 255));
    }
    for (unsigned y = 0; y < image.h; y++) {
        for (unsigned x = 0; x < 224; x++) {
            for (unsigned c = 0; c < 3; c++) {
                int64_t sum = One / 2;
                for (size_t i = 0; i < wx[x].values.size(); i++)
                    sum += int64_t(source[(size_t(y) * image.w + wx[x].first + i) * 3 + c]) * wx[x].values[i];
                horizontal[(size_t(y) * 224 + x) * 3 + c] = uint8_t(std::min(int64_t(255), sum >> Bits));
            }
        }
    }
    for (unsigned y = 0; y < 224; y++) {
        for (unsigned x = 0; x < 224; x++) {
            for (unsigned c = 0; c < 3; c++) {
                int64_t sum = One / 2;
                for (size_t i = 0; i < wy[y].values.size(); i++)
                    sum += int64_t(horizontal[(size_t(wy[y].first + i) * 224 + x) * 3 + c]) * wy[y].values[i];
                const float value = float(std::min(int64_t(255), sum >> Bits)) / 255.f;
                rgb[size_t(c) * 224 * 224 + y * 224 + x] = (value - means[c]) / deviations[c];
            }
        }
    }
    return rgb;
}

} // namespace vetro
