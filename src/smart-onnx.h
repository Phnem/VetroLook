// Vetro Look, GPL-3.0-or-later.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

struct Image;

namespace vetro {

class SmartOnnx {
public:
    explicit SmartOnnx(const std::vector<uint8_t> &model);
    ~SmartOnnx();
    bool run(const Image &thumbnail, std::array<float, 6> &probabilities);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
