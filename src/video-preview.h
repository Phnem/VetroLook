// Vetro Look, GPL-3.0-or-later.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

struct Image;

namespace vetro {

// Local playback without a window or event loop dependency. Access the player
// from its owner thread and attach/render/detach from the graphics thread.
class VideoPreview {
public:
    struct State {
        double duration = 0;
        double position = 0;
        int width = 0;
        int height = 0;
        bool paused = false;
        bool d3d11Decode = false;
        bool hdr = false;
        bool loaded = false;
        std::string error;
    };
    using Callback = void (*)(void *);
    using ResolveGl = void *(*)(void *, const char *);

    static std::shared_ptr<VideoPreview> create(const std::filesystem::path &directory, std::string &error);
    static std::shared_ptr<Image> cover(const std::filesystem::path &directory, const std::filesystem::path &path,
                                        unsigned edge, const std::function<bool()> &cancelled);
    ~VideoPreview();
    bool open(const std::string &utf8Path);
    void setPaused(bool paused);
    void seek(double seconds);
    State poll();
    bool setSuperResolution(double scale);

    bool attachD3D11(void *device);
    bool attachOpenGL(ResolveGl resolve, void *context, void *display, bool wayland);
    bool attachSoftware();
    void setUpdateCallback(Callback callback, void *context);
    bool renderD3D11(void *texture);
    bool renderOpenGL(int fbo, int width, int height);
    bool renderSoftware(void *pixels, int width, int height, size_t stride);
    void detachRenderer();

private:
    struct Data;
    static std::shared_ptr<VideoPreview> createPlayer(const std::filesystem::path &directory, std::string &error,
                                                       bool cover);
    explicit VideoPreview(std::unique_ptr<Data>);
    std::unique_ptr<Data> data_;
};

} // namespace vetro
