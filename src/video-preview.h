// Vetro Look, GPL-3.0-or-later.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct Image;

namespace vetro {

// Local playback without a window or event loop dependency. Access the player
// from its owner thread and attach/render/detach from the graphics thread.
class VideoPreview {
public:
    struct Track {
        int64_t id = 0;
        std::string label;
        bool selected = false;
    };
    struct State {
        double duration = 0;
        double position = 0;
        int width = 0;
        int height = 0;
        bool paused = false;
        bool d3d11Decode = false;
        bool hdr = false;
        bool mappedToSdr = false;
        bool loaded = false;
        bool ended = false;
        bool muted = false;
        bool seekable = false;
        double volume = 100;
        double speed = 1;
        double audioDelay = 0;
        double subtitleDelay = 0;
        int chapterCount = 0;
        double loopStart = -1;
        double loopEnd = -1;
        std::string subtitle;
        std::string error;
    };
    using Callback = void (*)(void *);
    using ResolveGl = void *(*)(void *, const char *);

    static std::shared_ptr<VideoPreview> create(const std::filesystem::path &directory, std::string &error);
    static std::shared_ptr<Image> cover(const std::filesystem::path &directory, const std::filesystem::path &path,
                                        unsigned edge, const std::function<bool()> &cancelled, double timestamp = -1);
    ~VideoPreview();
    bool open(const std::string &utf8Path);
    void setPaused(bool paused);
    void seek(double seconds);
    void setVolume(double percent);
    void toggleMute();
    void setSpeed(double rate);
    void adjustDelay(bool subtitles, double seconds);
    void stepFrame(int direction);
    void jumpChapter(int direction);
    void toggleLoop();
    void setZoom(double scale);
    bool screenshot(const std::string &utf8Path);
    std::vector<Track> tracks(bool subtitles) const;
    void selectTrack(bool subtitles, int64_t id);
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
                                                       bool cover, double timestamp = -1);
    explicit VideoPreview(std::unique_ptr<Data>);
    std::unique_ptr<Data> data_;
};

} // namespace vetro
