// SPDX-License-Identifier: GPL-3.0-or-later
// Local TinyNeXt inference through Windows ML, ported from 2.4.1
// smartgallery.cpp: the same preprocessing, policy checks and validation gate.
#include "smartmodel.h"
#include "image-frame.h"

#include <windows.h>
#include <bcrypt.h>
#include <winrt/Windows.AI.MachineLearning.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <windows.ai.machinelearning.native.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;
using namespace winrt::Windows::AI::MachineLearning;

namespace vetro {
namespace {

std::vector<uint8_t> readBytes(const fs::path &path, size_t limit)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    const auto size = in.tellg();
    if (!in || size < 0 || uint64_t(size) > limit)
        throw std::runtime_error("invalid model or policy file size");
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    in.seekg(0);
    in.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(bytes.size()));
    if (!in)
        throw std::runtime_error("model or policy read failed");
    return bytes;
}

std::array<uint8_t, 32> sha256(const std::vector<uint8_t> &bytes)
{
    struct Handles {
        BCRYPT_ALG_HANDLE algorithm = nullptr;
        BCRYPT_HASH_HANDLE hash = nullptr;
        ~Handles()
        {
            if (hash)
                BCryptDestroyHash(hash);
            if (algorithm)
                BCryptCloseAlgorithmProvider(algorithm, 0);
        }
    } h;
    std::array<uint8_t, 32> result{};
    if (BCryptOpenAlgorithmProvider(&h.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0 ||
        BCryptCreateHash(h.algorithm, &h.hash, nullptr, 0, nullptr, 0, 0) < 0 ||
        BCryptHashData(h.hash, const_cast<PUCHAR>(bytes.data()), ULONG(bytes.size()), 0) < 0 ||
        BCryptFinishHash(h.hash, result.data(), ULONG(result.size()), 0) < 0)
        throw std::runtime_error("SHA-256 failed");
    return result;
}

std::wstring hex(const std::array<uint8_t, 32> &bytes)
{
    const wchar_t *digits = L"0123456789abcdef";
    std::wstring text;
    for (uint8_t byte : bytes) {
        text += digits[byte >> 4];
        text += digits[byte & 15];
    }
    return text;
}

winrt::Windows::Data::Json::JsonObject readJson(const fs::path &path)
{
    const auto bytes = readBytes(path, 65536);
    return winrt::Windows::Data::Json::JsonObject::Parse(winrt::to_hstring(std::string(bytes.begin(), bytes.end())));
}

// The 2.4.1 resampler: separable antialiased bilinear in Pillow's 8-bit
// fixed point, composited on paper white, ImageNet normalisation, NCHW.
std::vector<float> prepare(const Image &image)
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

class WinMlModel final : public SmartModel {
public:
    void open(const fs::path &folder)
    {
        const fs::path path = folder / L"gallery-tinynext.onnx";
        const fs::path policyPath = folder / L"gallery-policy.json";
        const wchar_t *classes[] = {L"photo", L"screenshot", L"document", L"icon_ui_asset", L"artwork", L"other"};
        auto policy = readJson(policyPath);
        auto names = policy.GetNamedArray(L"classes"), hides = policy.GetNamedArray(L"hide_thresholds");
        if (policy.GetNamedNumber(L"schema") != 1 || names.Size() != 6 || hides.Size() != 6 ||
            !policy.GetNamedBoolean(L"calibrated") || !policy.GetNamedBoolean(L"uncertain_is_visible") ||
            !policy.GetNamedBoolean(L"user_override_wins"))
            throw std::runtime_error("invalid calibrated policy");
        for (unsigned i = 0; i < 6; i++) {
            thresholds[i] = hides.GetNumberAt(i);
            if (names.GetStringAt(i) != classes[i] || !std::isfinite(thresholds[i]) || thresholds[i] < 0 ||
                thresholds[i] > 1.01)
                throw std::runtime_error("invalid policy classes or thresholds");
        }
        photoCeiling = policy.GetNamedNumber(L"photo_ceiling");
        minimumMargin = policy.GetNamedNumber(L"minimum_margin");
        if (!std::isfinite(photoCeiling) || !std::isfinite(minimumMargin) || photoCeiling < 0 || photoCeiling > 1 ||
            minimumMargin < 0 || minimumMargin > 1 || thresholds[0] <= 1)
            throw std::runtime_error("invalid photo protection policy");
        const std::wstring modelHash = hex(sha256(readBytes(path, 64 * 1024 * 1024)));
        const std::wstring policyHash = hex(sha256(readBytes(policyPath, 65536)));
        if (policy.GetNamedString(L"model_sha256") != modelHash)
            throw std::runtime_error("policy and model SHA-256 differ");

        // A scientific gate or the user's explicit local risk acceptance.
        auto gate = readJson(folder / L"gallery-validated.txt");
        if (gate.GetNamedString(L"model_sha256") != modelHash || gate.GetNamedString(L"policy_sha256") != policyHash)
            throw std::runtime_error("unvalidated model or policy");
        bool approved = gate.GetNamedBoolean(L"quality_gate_passed");
        if (!approved) {
            auto acceptance = readJson(folder / L"gallery-user-authorization.json");
            const auto evaluation = gate.GetNamedString(L"evaluation_sha256");
            approved = acceptance.GetNamedNumber(L"schema") == 1 &&
                       acceptance.GetNamedBoolean(L"deployment_authorized") &&
                       acceptance.GetNamedString(L"authorization_kind") == L"explicit_user_risk_acceptance" &&
                       acceptance.GetNamedString(L"model_sha256") == modelHash &&
                       acceptance.GetNamedString(L"policy_sha256") == policyHash && evaluation.size() == 64 &&
                       acceptance.GetNamedString(L"evaluation_sha256") == evaluation;
        }
        if (!approved)
            throw std::runtime_error("unvalidated model or policy");

        const auto signature = winrt::to_string(modelHash + L"\n" + policyHash + L"\nalgorithm:2");
        const auto identity = sha256(std::vector<uint8_t>(signature.begin(), signature.end()));
        for (unsigned i = 0; i < 4; i++)
            version |= uint32_t(identity[i]) << (8 * i);

        model_ = LearningModel::LoadFromFilePath(path.wstring());
        if (model_.InputFeatures().Size() != 1 || model_.OutputFeatures().Size() != 1)
            throw std::runtime_error("model features");
        auto in = model_.InputFeatures().GetAt(0).as<TensorFeatureDescriptor>();
        auto out = model_.OutputFeatures().GetAt(0).as<TensorFeatureDescriptor>();
        auto inShape = in.Shape(), outShape = out.Shape();
        if (in.TensorKind() != TensorKind::Float || out.TensorKind() != TensorKind::Float || inShape.Size() != 4 ||
            inShape.GetAt(0) != 1 || inShape.GetAt(1) != 3 || inShape.GetAt(2) != 224 || inShape.GetAt(3) != 224 ||
            outShape.Size() != 2 || outShape.GetAt(0) != 1 || outShape.GetAt(1) != 6)
            throw std::runtime_error("expected an RGB NCHW six-class FP32 model");
        input_ = model_.InputFeatures().GetAt(0).Name();
        output_ = model_.OutputFeatures().GetAt(0).Name();
        LearningModelSessionOptions options;
        options.BatchSizeOverride(1);
        // One core: the classifier is background work and must not compete
        // with thumbnails or the photo on screen.
        auto native = options.as<ILearningModelSessionOptionsNative>();
        winrt::check_hresult(native->SetIntraOpNumThreadsOverride(1));
        session_ = LearningModelSession(model_, LearningModelDevice(LearningModelDeviceKind::Cpu), options);
    }

    bool run(const Image &thumbnail, std::array<float, 6> &p) override
    {
        try {
            auto values = prepare(thumbnail);
            std::vector<int64_t> dims{1, 3, 224, 224};
            auto tensor = TensorFloat::CreateFromArray(dims, values);
            LearningModelBinding binding(session_);
            binding.Bind(input_, tensor);
            auto result = session_.Evaluate(binding, L"gallery");
            auto logits = result.Outputs().Lookup(output_).as<TensorFloat>().GetAsVectorView();
            if (logits.Size() != 6)
                return false;
            float maximum = logits.GetAt(0), sum = 0;
            for (uint32_t i = 0; i < 6; i++) {
                if (!std::isfinite(logits.GetAt(i)))
                    return false;
                maximum = std::max(maximum, logits.GetAt(i));
            }
            for (uint32_t i = 0; i < 6; i++) {
                p[i] = std::exp(logits.GetAt(i) - maximum);
                sum += p[i];
            }
            for (float &value : p)
                value /= sum;
            return true;
        } catch (...) {
            return false;
        }
    }

private:
    LearningModel model_{nullptr};
    LearningModelSession session_{nullptr};
    winrt::hstring input_, output_;
};

}  // namespace

std::unique_ptr<SmartModel> SmartModel::open(const fs::path &folder, std::string &error)
{
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
    } catch (...) {
        // Already initialised on this thread in another mode; Windows ML works in both.
    }
    try {
        auto model = std::make_unique<WinMlModel>();
        model->open(folder);
        return model;
    } catch (const winrt::hresult_error &e) {
        error = winrt::to_string(e.message());
    } catch (const std::exception &e) {
        error = e.what();
    } catch (...) {
        error = "the gallery model could not be opened";
    }
    return nullptr;
}

}  // namespace vetro
