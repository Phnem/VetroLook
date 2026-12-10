// SPDX-License-Identifier: GPL-3.0-or-later
#include "mediaimage.h"

#include <QBuffer>
#include <QColorSpace>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSemaphore>
#include <QSet>
#include <algorithm>

namespace vetro {
namespace {

const QStringList rawSuffixes{"dng", "cr2", "cr3", "nef", "arw", "raf", "orf", "rw2", "pef"};

bool stopped(const DecodeCancelled &cancel)
{
    return cancel && cancel();
}

MediaPicture readQtImage(QImageReader &reader, unsigned edge)
{
    reader.setAutoTransform(true);
    QSize original = reader.size();
    if (original.isValid() && edge && std::max(original.width(), original.height()) > int(edge))
        reader.setScaledSize(original.scaled(int(edge), int(edge), Qt::KeepAspectRatio));
    if (reader.transformation() & QImageIOHandler::TransformationRotate90)
        original.transpose();
    QImage image = reader.read();
    if (image.isNull())
        return {};
    if (!original.isValid())
        original = image.size();
    const QColorSpace display = QColorSpace::SRgb;
    if (image.colorSpace().isValid() && image.colorSpace() != display) {
        image.convertToColorSpace(display);
    } else if (!image.colorSpace().isValid()) {
        image.setColorSpace(display);
    }
    if (edge && std::max(image.width(), image.height()) > int(edge))
        image = image.scaled(int(edge), int(edge), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return {std::move(image), original};
}

MediaPicture readExtendedImage(const QString &path, const QString &suffix, unsigned edge,
                               const DecodeCancelled &cancel, const QByteArray &bytes = {})
{
    if (!imageSuffixes().contains(suffix) || stopped(cancel))
        return {};
    const QString coder = rawSuffixes.contains(suffix) ? QStringLiteral("dng") : suffix;
    QStringList arguments{"-limit", "thread", "2", "-limit", "memory", "384MiB", "-limit", "map", "768MiB",
                          "-limit", "disk", "1GiB", coder + ":-[0]", "-auto-orient"};
    arguments << "-format" << "%w %h\n" << "-write" << "info:-";
    if (edge)
        arguments << "-resize" << QStringLiteral("%1x%1>").arg(edge);
    if (suffix == "exr" || suffix == "hdr")
        arguments << "-colorspace" << "sRGB";
    if (rawSuffixes.contains(suffix) || edge)
        arguments << "-depth" << "8";
    arguments << "png:-";
    const auto output = runMediaTool("magick", arguments, 256 * 1024 * 1024, cancel, path, bytes);
    const auto newline = output.indexOf('\n');
    if (newline < 1 || newline > 32)
        return {};
    const auto dimensions = output.first(newline).trimmed().split(' ');
    if (dimensions.size() != 2)
        return {};
    QBuffer buffer;
    buffer.setData(output.sliced(newline + 1));
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "png");
    auto decoded = readQtImage(reader, edge);
    if (!decoded.image.isNull())
        decoded.originalSize = QSize(dimensions[0].toInt(), dimensions[1].toInt());
    return decoded;
}

} // namespace

const QStringList &imageSuffixes()
{
    static const auto types = QStringList{"jpg", "jpeg", "jfif", "png", "bmp", "tif", "tiff", "gif", "webp", "avif",
                       "jxl", "heic", "heif", "svg", "ico", "icns", "psd", "psb", "tga", "dds",
                       "exr", "hdr"} + rawSuffixes;
    return types;
}

const QStringList &archiveSuffixes()
{
    static const QStringList types{"zip", "rar", "7z", "cbz", "cbr"};
    return types;
}

constexpr qint64 maximumMemberBytes = 96 * 1024 * 1024;

QList<ArchivePicture> archivePictures(const QString &archive, const DecodeCancelled &cancel)
{
    const auto listing = QString::fromUtf8(runMediaTool("7z", {"l", "-slt", "-sccUTF-8",
        "-p", "--", QFileInfo(archive).absoluteFilePath()}, 16 * 1024 * 1024, cancel));
    const auto lines = listing.split('\n');
    const auto header = std::find_if(lines.cbegin(), lines.cend(),
                                    [](const QString &line) { return line.trimmed() == "----------"; });
    if (header == lines.cend())
        return {};
    QList<ArchivePicture> pictures;
    QSet<QString> seen;
    ArchivePicture entry;
    bool regular = true;
    for (auto i = header + 1; i != lines.cend(); ++i) {
        const auto line = QStringView(*i).chopped(i->endsWith(u'\r') ? 1 : 0);
        if (line.isEmpty()) {
            if (regular && entry.size > 0 && entry.size <= maximumMemberBytes &&
                imageSuffixes().contains(QFileInfo(entry.name).suffix().toLower()) &&
                !entry.name.startsWith(u'@') && !seen.contains(entry.name)) {
                seen.insert(entry.name);
                pictures.append(entry);
            }
            entry = {};
            regular = true;
        } else if (line.startsWith(u"Path = ")) {
            entry.name = line.sliced(7).toString();
        } else if (line.startsWith(u"Size = ")) {
            entry.size = line.sliced(7).toLongLong();
        } else if (line == u"Folder = +" || line == u"Encrypted = +" ||
                   line.startsWith(u"Symbolic Link = ") || line.startsWith(u"Hard Link = ")) {
            regular = false;
        }
    }
    return pictures;
}

MediaPicture readArchivePicture(const QString &archive, const QString &member, qint64 size,
                                unsigned edge, const DecodeCancelled &cancel)
{
    if (member.isEmpty() || member.startsWith(u'@') || size <= 0 || size > maximumMemberBytes)
        return {};
    const auto contents = runMediaTool("7z", {"x", "-so", "-bd", "-spd", "-sccUTF-8", "-p", "--",
                                             QFileInfo(archive).absoluteFilePath(), member}, size, cancel);
    return contents.size() == size
        ? readMediaPicture(contents, QFileInfo(member).suffix().toLower(), edge, cancel) : MediaPicture{};
}

QString bundledMediaTool(const QString &name)
{
    const QDir tools(QCoreApplication::applicationDirPath() + "/media-tools");
#ifdef Q_OS_WIN
    const auto path = tools.filePath(name + '/' + name + ".exe");
#else
    const auto path = tools.filePath(name + '/' + name);
#endif
    return QFileInfo(path).isExecutable() ? path : QString{};
}

QByteArray runMediaTool(const QString &tool, const QStringList &arguments, qsizetype maximumOutput,
                        const DecodeCancelled &cancel, const QString &stdinFile, const QByteArray &stdinBytes)
{
    const QString program = bundledMediaTool(tool);
    if (program.isEmpty() || stopped(cancel))
        return {};
    static QSemaphore workers(3);
    while (!workers.tryAcquire(1, 40)) {
        if (stopped(cancel))
            return {};
    }
    const QSemaphoreReleaser release(workers);
    QProcess process;
    const QString toolDirectory = QFileInfo(program).absolutePath();
    process.setWorkingDirectory(toolDirectory);
    process.setStandardErrorFile(QProcess::nullDevice());
    if (stdinBytes.isEmpty())
        process.setStandardInputFile(stdinFile.isEmpty() ? QProcess::nullDevice() : stdinFile);
    if (tool == "magick") {
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("MAGICK_CONFIGURE_PATH", toolDirectory);
        process.setProcessEnvironment(env);
    }
    process.start(program, arguments, stdinBytes.isEmpty() ? QIODevice::ReadOnly : QIODevice::ReadWrite);
    if (!process.waitForStarted(3000))
        return {};
    if (!stdinBytes.isEmpty()) {
        process.write(stdinBytes);
        process.closeWriteChannel();
    }
    QElapsedTimer limit;
    limit.start();
    QByteArray output;
    do {
        process.waitForReadyRead(80);
        output += process.readAllStandardOutput();
        if (output.size() > maximumOutput || stopped(cancel) || limit.elapsed() > 30000) {
            process.kill();
            process.waitForFinished(3000);
            return {};
        }
    } while (process.state() != QProcess::NotRunning);
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0 ? output : QByteArray{};
}

MediaPicture readMediaPicture(const QString &path, unsigned edge, const DecodeCancelled &cancel)
{
    const QFileInfo file(path);
    const auto suffix = file.suffix().toLower();
    if (!file.isFile() || stopped(cancel))
        return {};
    if (rawSuffixes.contains(suffix)) {
        MediaPicture smallPreview;
        if (edge) {
            for (const auto &tag : {QStringLiteral("-JpgFromRaw"), QStringLiteral("-PreviewImage")}) {
                const auto embedded = runMediaTool("exiftool", {"-b", tag, file.absoluteFilePath()},
                                                   32 * 1024 * 1024, cancel);
                if (embedded.isEmpty())
                    continue;
                auto preview = readMediaPicture(embedded, "jpeg", edge, cancel);
                const int longest = std::max(preview.image.width(), preview.image.height());
                if (longest >= int(std::min(edge, 720u)))
                    return preview;
                if (preview.image.sizeInBytes() > smallPreview.image.sizeInBytes())
                    smallPreview = std::move(preview);
            }
        }
        auto developed = readExtendedImage(file.absoluteFilePath(), suffix, edge, cancel);
        return developed.image.isNull() ? smallPreview : developed;
    }
    QImageReader reader(file.absoluteFilePath());
    auto picture = readQtImage(reader, edge);
    return picture.image.isNull() ? readExtendedImage(file.absoluteFilePath(), suffix, edge, cancel) : picture;
}

MediaPicture readMediaPicture(const QByteArray &bytes, const QString &suffix, unsigned edge,
                              const DecodeCancelled &cancel)
{
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    auto picture = readQtImage(reader, edge);
    if (!picture.image.isNull() || stopped(cancel))
        return picture;
    return bytes.isEmpty() ? MediaPicture{} : readExtendedImage({}, suffix, edge, cancel, bytes);
}

QVariantMap readMediaMetadata(const QString &path, const DecodeCancelled &cancel)
{
    if (!QFileInfo(path).isFile())
        return {};
    const auto json = runMediaTool("exiftool",
                                   {"-j", "-G1", "-a", "-s", "-EXIF:all", "-IPTC:all", "-XMP:all",
                                    QFileInfo(path).absoluteFilePath()},
                                   8 * 1024 * 1024, cancel);
    const auto records = QJsonDocument::fromJson(json).array();
    if (records.isEmpty())
        return {};
    auto result = records.first().toObject().toVariantMap();
    result.remove("SourceFile");
    return result;
}

MotionPicture readMotionPicture(const QString &path, const DecodeCancelled &cancel)
{
    const QFileInfo original(path);
    const QString type = original.suffix().toLower();
    if (type != "heic" && type != "heif" && type != "jpg" && type != "jpeg" && type != "avif")
        return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || stopped(cancel))
        return {};
    const auto header = file.read(256 * 1024);
    const auto tailSize = std::min<qint64>(file.size(), 32 * 1024);
    file.seek(file.size() - tailSize);
    const auto tail = file.read(tailSize);
    const auto extract = [&](const QString &tag) {
        return runMediaTool("exiftool", {"-b", tag, path}, 96 * 1024 * 1024, cancel);
    };
    const bool container = type == "heic" || type == "heif" || type == "avif";
    if (container || header.contains("MotionPhoto") || header.contains("MicroVideo") ||
        tail.contains("SEFT") || tail.contains("MotionPhoto")) {
        for (const auto &tag : {QStringLiteral("-MotionPhotoVideo"), QStringLiteral("-EmbeddedVideoFile")}) {
            auto clip = extract(tag);
            if (clip.size() > 12 && clip.sliced(4, 4) == "ftyp")
                return {{}, std::move(clip)};
        }
        static const QRegularExpression legacy(QStringLiteral(R"rx(MicroVideoOffset\s*=\s*"(\d+)")rx"));
        const auto match = legacy.match(QString::fromLatin1(header));
        const qint64 length = match.captured(1).toLongLong();
        if (length > 12 && length <= 96 * 1024 * 1024 && length < file.size() && !stopped(cancel) &&
            file.seek(file.size() - length)) {
            auto clip = file.read(length);
            if (clip.size() == length && clip.sliced(4, 4) == "ftyp")
                return {{}, std::move(clip)};
        }
    }

    // A companion MOV is a Live Photo only if Apple wrote the same identifier to both files.
    for (const auto &extension : {QStringLiteral(".MOV"), QStringLiteral(".mov")}) {
        const auto sidecar = original.dir().absoluteFilePath(original.completeBaseName() + extension);
        if (!QFileInfo(sidecar).isFile())
            continue;
        const auto stillId = extract("-ContentIdentifier").trimmed();
        if (!stillId.isEmpty() && stillId == runMediaTool("exiftool", {"-b", "-ContentIdentifier", sidecar},
                                                         4096, cancel).trimmed())
            return {sidecar, {}};
        break;
    }
    return {};
}

} // namespace vetro
