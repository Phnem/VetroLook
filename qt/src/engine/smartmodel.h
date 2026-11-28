// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The six-class TinyNeXt gallery model of 2.4.1 and its calibrated policy.
// No Qt here: the Windows runtime headers and Qt's keyword macros do not mix.

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

struct Image;

namespace vetro {

class SmartModel {
public:
    // Opens gallery-tinynext.onnx with its policy from `folder`. The model is
    // only used with a validation record or the user's explicit acceptance
    // beside it, exactly as in 2.4.1. Null on failure, with `error` set.
    static std::unique_ptr<SmartModel> open(const std::filesystem::path &folder, std::string &error);
    virtual ~SmartModel() = default;

    // Softmax probabilities for photo, screenshot, document, icon, artwork, other.
    virtual bool run(const Image &thumbnail, std::array<float, 6> &probabilities) = 0;

    std::array<double, 6> thresholds{};
    double photoCeiling = 0;
    double minimumMargin = 1;
    uint32_t version = 0;  // changes with the model or the policy
};

}  // namespace vetro
