// Vetro Look, GPL-3.0-or-later.
#include "smart-onnx.h"
#include "gallery-input.h"

#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace vetro {
namespace {

constexpr std::array<int64_t, 4> InputShape{1, 3, 224, 224};
constexpr std::array<int64_t, 2> OutputShape{1, 6};

Ort::SessionOptions sessionOptions()
{
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(1);
    options.SetExecutionMode(ORT_SEQUENTIAL);
    options.AddConfigEntry("session.intra_op.allow_spinning", "0");
    return options;
}

}

struct SmartOnnx::Impl {
    Ort::Env env{ORT_LOGGING_LEVEL_WARNING, "Vetro Look Smart Gallery"};
    Ort::Session session;
    std::string input, output;

    explicit Impl(const std::vector<uint8_t> &model) : session(env, model.data(), model.size(), sessionOptions())
    {
        if (session.GetInputCount() != 1 || session.GetOutputCount() != 1)
            throw std::runtime_error("Expected one input and one output for Smart Gallery.");
        const auto inputType = session.GetInputTypeInfo(0);
        const auto outputType = session.GetOutputTypeInfo(0);
        const auto in = inputType.GetTensorTypeAndShapeInfo();
        const auto out = outputType.GetTensorTypeAndShapeInfo();
        const auto shapeMatches = [](const auto &info, const auto &shape) {
            const auto actual = info.GetShape();
            return info.GetElementType() == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT &&
                   std::ranges::equal(actual, shape);
        };
        if (!shapeMatches(in, InputShape) || !shapeMatches(out, OutputShape))
            throw std::runtime_error("Expected an RGB NCHW six-class FP32 model.");
        Ort::AllocatorWithDefaultOptions allocator;
        input = session.GetInputNameAllocated(0, allocator).get();
        output = session.GetOutputNameAllocated(0, allocator).get();
    }
};

SmartOnnx::SmartOnnx(const std::vector<uint8_t> &model) : impl_(std::make_unique<Impl>(model)) {}
SmartOnnx::~SmartOnnx() = default;

bool SmartOnnx::run(const Image &thumbnail, std::array<float, 6> &probabilities)
{
    auto values = PrepareGalleryInput(thumbnail);
    const auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    auto tensor = Ort::Value::CreateTensor<float>(memory, values.data(), values.size(), InputShape.data(), InputShape.size());
    const char *input[] = {impl_->input.c_str()};
    const char *output[] = {impl_->output.c_str()};
    auto results = impl_->session.Run(Ort::RunOptions{nullptr}, input, &tensor, 1, output, 1);
    if (results.empty() || !results.front().IsTensor() ||
        results.front().GetTensorTypeAndShapeInfo().GetElementCount() != probabilities.size())
        return false;
    const auto *logits = results.front().GetTensorData<float>();
    if (std::any_of(logits, logits + probabilities.size(), [](float x) { return !std::isfinite(x); }))
        return false;
    const float maximum = *std::max_element(logits, logits + probabilities.size());
    float total = 0;
    for (size_t i = 0; i < probabilities.size(); ++i) {
        probabilities[i] = std::exp(logits[i] - maximum);
        total += probabilities[i];
    }
    for (float &value : probabilities)
        value /= total;
    return true;
}

}
