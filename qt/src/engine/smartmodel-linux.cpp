// SPDX-License-Identifier: GPL-3.0-or-later
#include "smartmodel.h"
#include "smart-onnx.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <stdexcept>

namespace vetro {
namespace {

QByteArray readFile(const std::filesystem::path &path, qint64 limit)
{
    QFile file(QFile::decodeName(QByteArray::fromStdString(path.native())));
    if (!file.open(QIODevice::ReadOnly) || file.size() <= 0 || file.size() > limit)
        throw std::runtime_error("Could not read the gallery model or policy files.");
    auto bytes = file.read(limit + 1);
    if (bytes.isEmpty() || bytes.size() > limit || !file.atEnd())
        throw std::runtime_error("Could not read the gallery model or policy files.");
    return bytes;
}

QJsonObject readJson(const std::filesystem::path &path)
{
    return QJsonDocument::fromJson(readFile(path, 65536)).object();
}

QByteArray sha(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

class OnnxModel final : public SmartModel {
public:
    explicit OnnxModel(const std::filesystem::path &folder)
    {
        const auto bytes = readFile(folder / "gallery-tinynext.onnx", 64LL << 20);
        const auto policyBytes = readFile(folder / "gallery-policy.json", 65536);
        const auto policy = QJsonDocument::fromJson(policyBytes).object();
        const auto modelHash = sha(bytes).toHex();
        const auto policyHash = sha(policyBytes).toHex();
        const auto names = policy.value("classes").toArray();
        const auto levels = policy.value("hide_thresholds").toArray();
        const QStringList classes{"photo", "screenshot", "document", "icon_ui_asset", "artwork", "other"};
        if (policy.value("schema").toInt() != 1 || !policy.value("calibrated").toBool() ||
            !policy.value("uncertain_is_visible").toBool() || !policy.value("user_override_wins").toBool() ||
            names.size() != classes.size() || levels.size() != classes.size() ||
            policy.value("model_sha256").toString().toLatin1() != modelHash)
            throw std::runtime_error("Invalid calibrated gallery policy.");
        for (qsizetype i = 0; i < classes.size(); ++i) {
            const double value = levels[i].toDouble(-1);
            if (names[i].toString() != classes[i] || value < 0 || value > 1.01)
                throw std::runtime_error("Invalid gallery classes or thresholds.");
            thresholds[size_t(i)] = value;
        }
        photoCeiling = policy.value("photo_ceiling").toDouble(-1);
        minimumMargin = policy.value("minimum_margin").toDouble(-1);
        if (photoCeiling < 0 || photoCeiling > 1 || minimumMargin < 0 || minimumMargin > 1 || thresholds[0] <= 1)
            throw std::runtime_error("Invalid photo protection policy.");

        const auto gate = readJson(folder / "gallery-validated.txt");
        const auto hashesMatch = [&](const QJsonObject &record) {
            return record.value("model_sha256").toString().toLatin1() == modelHash &&
                   record.value("policy_sha256").toString().toLatin1() == policyHash;
        };
        if (!hashesMatch(gate))
            throw std::runtime_error("Unvalidated gallery model or policy.");
        if (!gate.value("quality_gate_passed").toBool()) {
            const auto acceptance = readJson(folder / "gallery-user-authorization.json");
            const auto evaluation = gate.value("evaluation_sha256").toString();
            if (acceptance.value("schema").toInt() != 1 || !acceptance.value("deployment_authorized").toBool() ||
                acceptance.value("authorization_kind").toString() != QLatin1String("explicit_user_risk_acceptance") ||
                !hashesMatch(acceptance) || evaluation.size() != 64 ||
                acceptance.value("evaluation_sha256").toString() != evaluation)
                throw std::runtime_error("Unvalidated gallery model or policy.");
        }
        const auto identity = sha(modelHash + '\n' + policyHash + "\nalgorithm:2");
        for (unsigned i = 0; i < 4; ++i)
            version |= uint32_t(uint8_t(identity[i])) << (8 * i);
        const auto *modelStart = reinterpret_cast<const uint8_t *>(bytes.constData());
        runtime_ = std::make_unique<SmartOnnx>(std::vector<uint8_t>(modelStart, modelStart + bytes.size()));
    }

    bool run(const Image &thumbnail, std::array<float, 6> &probabilities) override
    {
        try {
            return runtime_->run(thumbnail, probabilities);
        } catch (const std::exception &) {
            return false;
        }
    }

private:
    std::unique_ptr<SmartOnnx> runtime_;
};

}

std::unique_ptr<SmartModel> SmartModel::open(const std::filesystem::path &folder, std::string &error)
{
    try {
        return std::make_unique<OnnxModel>(folder);
    } catch (const std::exception &e) {
        error = e.what();
        return {};
    }
}

}
