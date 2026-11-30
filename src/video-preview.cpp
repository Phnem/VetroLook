// Vetro Look, GPL-3.0-or-later.
#include "video-preview.h"
#include <cmath>
#include "image-frame.h"

#include <mpv/client.h>
#include <mpv/render_gl.h>
#ifdef _WIN32
#include <mpv/render_d3d11.h>
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>
#include <utility>

namespace vetro {
namespace {

struct Api {
#ifdef _WIN32
    using Module = HMODULE;
#else
    using Module = void *;
#endif
    Module module = nullptr;
    decltype(&mpv_create) create = nullptr;
    decltype(&mpv_initialize) initialize = nullptr;
    decltype(&mpv_terminate_destroy) destroy = nullptr;
    decltype(&mpv_set_option_string) option = nullptr;
    decltype(&mpv_command) command = nullptr;
    decltype(&mpv_set_property) set = nullptr;
    decltype(&mpv_get_property) get = nullptr;
    decltype(&mpv_wait_event) wait = nullptr;
    decltype(&mpv_error_string) error = nullptr;
    decltype(&mpv_client_api_version) version = nullptr;
    decltype(&mpv_get_property_string) string = nullptr;
    decltype(&mpv_free) free = nullptr;
    decltype(&mpv_render_context_create) attach = nullptr;
    decltype(&mpv_render_context_set_update_callback) notify = nullptr;
    decltype(&mpv_render_context_update) update = nullptr;
    decltype(&mpv_render_context_get_info) renderInfo = nullptr;
    decltype(&mpv_render_context_render) render = nullptr;
    decltype(&mpv_render_context_free) detach = nullptr;

    explicit Api(const std::filesystem::path &directory)
    {
#ifdef _WIN32
        module = LoadLibraryExW((directory / L"libmpv-2.dll").c_str(), nullptr,
                                LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
#else
        module = dlopen((directory / "libmpv.so.2").c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!module)
            module = dlopen("libmpv.so.2", RTLD_NOW | RTLD_LOCAL);
#endif
    }

    ~Api()
    {
        if (module) {
#ifdef _WIN32
            FreeLibrary(module);
#else
            dlclose(module);
#endif
        }
    }

    template <typename Function>
    bool bind(Function &function, const char *name)
    {
#ifdef _WIN32
        function = reinterpret_cast<Function>(GetProcAddress(module, name));
#else
        function = reinterpret_cast<Function>(dlsym(module, name));
#endif
        return function != nullptr;
    }

    bool load()
    {
        return module && bind(create, "mpv_create") && bind(initialize, "mpv_initialize") &&
               bind(destroy, "mpv_terminate_destroy") && bind(option, "mpv_set_option_string") &&
               bind(command, "mpv_command") && bind(set, "mpv_set_property") && bind(get, "mpv_get_property") &&
               bind(wait, "mpv_wait_event") && bind(error, "mpv_error_string") &&
               bind(version, "mpv_client_api_version") && bind(string, "mpv_get_property_string") &&
               bind(free, "mpv_free") && bind(attach, "mpv_render_context_create") &&
               bind(notify, "mpv_render_context_set_update_callback") &&
               bind(update, "mpv_render_context_update") && bind(renderInfo, "mpv_render_context_get_info") &&
               bind(render, "mpv_render_context_render") && bind(detach, "mpv_render_context_free");
    }
};

bool darkCover(const Image &frame)
{
    unsigned bright = 0;
    unsigned sampled = 0;
    for (size_t i = 0; i + 3 < frame.pixels.size(); i += 4 * 19) {
        const auto *pixel = frame.pixels.data() + i;
        bright += std::max({pixel[0], pixel[1], pixel[2]}) > 24;
        ++sampled;
    }
    return sampled > 0 && bright * 100 < sampled * 3;
}

} // namespace

struct VideoPreview::Data {
    explicit Data(const std::filesystem::path &directory) : api(directory) {}
    Api api;
    mpv_handle *player = nullptr;
    mpv_render_context *renderer = nullptr;
    State state;
    bool thumbnail = false;
    bool glassSubtitles = false;
    bool softwareOutput = false;
    bool toneMappingRequested = false;
    std::string subtitleCodec;

    ~Data()
    {
        if (renderer)
            api.detach(renderer);
        if (player)
            api.destroy(player);
    }

    std::string property(const char *name)
    {
        char *value = api.string(player, name);
        if (!value)
            return {};
        std::string result(value);
        api.free(value);
        return result;
    }

    template<class T> T property(const char *name, mpv_format format, T fallback = {})
    {
        T value = fallback;
        return api.get(player, name, format, &value) >= 0 ? value : fallback;
    }
    template<class T> void set(const char *name, mpv_format format, T value)
    {
        api.set(player, name, format, &value);
    }
};

VideoPreview::VideoPreview(std::unique_ptr<Data> data) : data_(std::move(data)) {}
VideoPreview::~VideoPreview() = default;

std::shared_ptr<VideoPreview> VideoPreview::create(const std::filesystem::path &directory, std::string &error)
{
    return createPlayer(directory, error, false);
}

std::shared_ptr<VideoPreview> VideoPreview::createPlayer(const std::filesystem::path &directory,
                                                         std::string &error, bool cover, double timestamp)
{
    auto data = std::make_unique<Data>(directory);
    data->thumbnail = cover;
    if (!data->api.load()) {
        error = "The libmpv runtime could not be loaded.";
        return {};
    }
#ifdef _WIN32
    if (data->api.version() < ((2UL << 16) | 6)) {
        error = "Video on Windows requires libmpv client API 2.6 or newer.";
        return {};
    }
#endif
    data->player = data->api.create();
    if (!data->player) {
        error = "The video player could not be created.";
        return {};
    }
    const char *options[][2] = {
        {"vo", "libmpv"}, {"config", "no"}, {"terminal", "no"}, {"osc", "no"},
        {"idle", "yes"}, {"keep-open", "yes"}, {"input-default-bindings", "no"},
        {"input-media-keys", "no"}, {"ytdl", "no"}, {"sub-auto", "fuzzy"}, {"sub-file-paths", "subs"},
        {"target-prim", "bt.709"}, {"target-trc", "srgb"}, {"tone-mapping", "mobius"},
#ifdef _WIN32
        {"hwdec", "d3d11va"},
#else
        {"hwdec", "no"},
#endif
    };
    for (const auto &option : options)
        data->api.option(data->player, option[0], option[1]);
    if (cover) {
        const char *coverOptions[][2] = {
            {"pause", "yes"}, {"aid", "no"}, {"sid", "no"}, {"hwdec", "no"},
            {"audio-file-auto", "no"}, {"sub-auto", "no"}, {"autoload-files", "no"},
            {"vd-lavc-threads", "2"},
        };
        for (const auto &option : coverOptions)
            data->api.option(data->player, option[0], option[1]);
        if (timestamp >= 0) {
            const auto start = std::to_string(timestamp);
            data->api.option(data->player, "start", start.c_str());
        }
    }
    const int result = data->api.initialize(data->player);
    if (result < 0) {
        error = data->api.error(result);
        return {};
    }
    return std::shared_ptr<VideoPreview>(new VideoPreview(std::move(data)));
}

std::shared_ptr<Image> VideoPreview::cover(const std::filesystem::path &directory, const std::filesystem::path &path,
                                          unsigned edge, const std::function<bool()> &cancelled, double timestamp)
{
    using namespace std::chrono_literals;
    std::error_code fileError;
    if (!edge || cancelled() || !std::filesystem::is_regular_file(path, fileError))
        return {};
    std::string error;
    auto player = createPlayer(directory, error, true, timestamp);
    const auto utf8 = path.u8string();
    if (!player || !player->attachSoftware() || !player->open(std::string(utf8.begin(), utf8.end())))
        return {};

    auto &d = *player->data_;
    auto deadline = std::chrono::steady_clock::now() + 2500ms;
    std::shared_ptr<Image> firstFrame;
    bool waitedForHdr = false;
    while (!cancelled() && std::chrono::steady_clock::now() < deadline) {
        const auto state = player->poll();
        if (!state.error.empty())
            break;
        if (state.hdr && d.toneMappingRequested && !state.mappedToSdr) {
            if (!waitedForHdr) {
                waitedForHdr = true;
                deadline = std::chrono::steady_clock::now() + 10000ms;
                player->seek(timestamp >= 0 ? timestamp : 0.);
                player->setPaused(false);
            }
            // Let the renderer consume frames while the selected filter is
            // starting, without using an unmapped frame as a cached cover.
            if (d.api.update(d.renderer) & MPV_RENDER_UPDATE_FRAME) {
                alignas(64) uint8_t scratch[64 * 4]{};
                player->renderSoftware(scratch, 4, 4, 64);
            }
            std::this_thread::sleep_for(10ms);
            continue;
        }
        if (d.api.update(d.renderer) & MPV_RENDER_UPDATE_FRAME) {
            mpv_render_frame_info info{};
            d.api.renderInfo(d.renderer, {MPV_RENDER_PARAM_NEXT_FRAME_INFO, &info});
            if (info.flags & MPV_RENDER_FRAME_INFO_PRESENT) {
                int64_t width = 0, height = 0;
                d.api.get(d.player, "dwidth", MPV_FORMAT_INT64, &width);
                d.api.get(d.player, "dheight", MPV_FORMAT_INT64, &height);
                if (width > 0 && height > 0) {
                    auto frame = std::make_shared<Image>();
                    const auto longest = std::max(width, height);
                    const auto scaled = std::min<int64_t>(edge, longest);
                    frame->sourceW = unsigned(width);
                    frame->sourceH = unsigned(height);
                    frame->w = unsigned(std::max<int64_t>(1, width * scaled / longest));
                    frame->h = unsigned(std::max<int64_t>(1, height * scaled / longest));
                    frame->tier = TierThumbRes;
                    frame->pixels.resize(size_t(frame->w) * frame->h * 4);
                    if (player->renderSoftware(frame->pixels.data(), int(frame->w), int(frame->h), size_t(frame->w) * 4)
                        && (state.mappedToSdr || !(info.flags & MPV_RENDER_FRAME_INFO_REDRAW))) {
                        for (size_t i = 3; i < frame->pixels.size(); i += 4)
                            frame->pixels[i] = 255;
                        // Some clips open on black. Try once inside the clip
                        // and keep its first decoded frame if seeking fails.
                        if (timestamp < 0 && !firstFrame && state.duration > .5 && darkCover(*frame)) {
                            firstFrame = std::move(frame);
                            player->seek(std::min(1.5, state.duration * .35));
                            continue;
                        }
                        return frame;
                    }
                }
            }
        }
        std::this_thread::sleep_for(10ms);
    }
    return cancelled() ? nullptr : firstFrame;
}

bool VideoPreview::open(const std::string &path)
{
    const char *args[] = {"loadfile", path.c_str(), "replace", nullptr};
    return data_->api.command(data_->player, args) >= 0;
}

void VideoPreview::setPaused(bool paused)
{
    int flag = paused;
    data_->api.set(data_->player, "pause", MPV_FORMAT_FLAG, &flag);
}

void VideoPreview::seek(double seconds)
{
    data_->api.set(data_->player, "time-pos", MPV_FORMAT_DOUBLE, &seconds);
}

void VideoPreview::setVolume(double percent)
{
    data_->set("volume", MPV_FORMAT_DOUBLE, std::clamp(percent, 0., 100.));
    data_->set("mute", MPV_FORMAT_FLAG, 0);
}

void VideoPreview::toggleMute()
{
    const char *args[] = {"cycle", "mute", nullptr};
    data_->api.command(data_->player, args);
}

void VideoPreview::setSpeed(double rate)
{
    data_->set("speed", MPV_FORMAT_DOUBLE, std::clamp(rate, .25, 4.));
}

void VideoPreview::adjustDelay(bool subtitles, double seconds)
{
    const char *name = subtitles ? "sub-delay" : "audio-delay";
    const auto current = data_->property<double>(name, MPV_FORMAT_DOUBLE);
    data_->set(name, MPV_FORMAT_DOUBLE, std::round((current + seconds) * 100) / 100);
}

void VideoPreview::stepFrame(int direction)
{
    const char *args[] = {direction > 0 ? "frame-step" : "frame-back-step", nullptr};
    data_->api.command(data_->player, args);
}

void VideoPreview::jumpChapter(int direction)
{
    const char *args[] = {"add", "chapter", direction > 0 ? "1" : "-1", nullptr};
    data_->api.command(data_->player, args);
}

void VideoPreview::toggleLoop()
{
    const char *args[] = {"ab-loop", nullptr};
    data_->api.command(data_->player, args);
}

void VideoPreview::setZoom(double scale)
{
    data_->set("video-zoom", MPV_FORMAT_DOUBLE, std::log2(std::clamp(scale, 1., 8.)));
}

bool VideoPreview::screenshot(const std::string &utf8Path)
{
    const char *args[] = {"screenshot-to-file", utf8Path.c_str(), "video", nullptr};
    return data_->api.command(data_->player, args) >= 0;
}

std::vector<VideoPreview::Track> VideoPreview::tracks(bool subtitles) const
{
    auto &d = *data_;
    std::vector<Track> result;
    const auto count = d.property<int64_t>("track-list/count", MPV_FORMAT_INT64);
    for (int64_t i = 0; i < count; ++i) {
        const auto path = "track-list/" + std::to_string(i) + "/";
        if (d.property((path + "type").c_str()) != (subtitles ? "sub" : "audio"))
            continue;
        Track track;
        track.id = d.property<int64_t>((path + "id").c_str(), MPV_FORMAT_INT64);
        track.selected = d.property<int>((path + "selected").c_str(), MPV_FORMAT_FLAG) != 0;
        track.label = d.property((path + "title").c_str());
        if (track.label.empty())
            track.label = d.property((path + "lang").c_str());
        if (track.label.empty())
            track.label = d.property((path + "codec").c_str());
        result.push_back(std::move(track));
    }
    return result;
}

void VideoPreview::selectTrack(bool subtitles, int64_t id)
{
    const char *args[] = {"set", subtitles ? "sid" : "aid", nullptr, nullptr};
    const auto value = id > 0 ? std::to_string(id) : std::string("no");
    args[2] = value.c_str();
    data_->api.command(data_->player, args);
}

VideoPreview::State VideoPreview::poll()
{
    auto &d = *data_;
    auto &s = d.state;
    for (const mpv_event *event; (event = d.api.wait(d.player, 0))->event_id != MPV_EVENT_NONE;) {
        if (event->event_id == MPV_EVENT_FILE_LOADED)
            s.loaded = true;
        if (event->event_id == MPV_EVENT_END_FILE && event->data) {
            const auto *end = static_cast<const mpv_event_end_file *>(event->data);
            if (end->reason == MPV_END_FILE_REASON_ERROR)
                s.error = d.api.error(end->error);
        }
    }
    int paused = 0;
    int64_t width = 0, height = 0;
    d.api.get(d.player, "pause", MPV_FORMAT_FLAG, &paused);
    d.api.get(d.player, "time-pos", MPV_FORMAT_DOUBLE, &s.position);
    d.api.get(d.player, "duration", MPV_FORMAT_DOUBLE, &s.duration);
    d.api.get(d.player, "video-params/w", MPV_FORMAT_INT64, &width);
    d.api.get(d.player, "video-params/h", MPV_FORMAT_INT64, &height);
    s.paused = paused;
    s.width = int(width);
    s.height = int(height);
    if (s.loaded && !d.thumbnail) {
        s.ended = !!d.property<int>("eof-reached", MPV_FORMAT_FLAG);
        s.seekable = !!d.property<int>("seekable", MPV_FORMAT_FLAG);
        s.muted = !!d.property<int>("mute", MPV_FORMAT_FLAG);
        s.volume = d.property<double>("volume", MPV_FORMAT_DOUBLE, 100);
        s.speed = d.property<double>("speed", MPV_FORMAT_DOUBLE, 1);
        s.audioDelay = d.property<double>("audio-delay", MPV_FORMAT_DOUBLE);
        s.subtitleDelay = d.property<double>("sub-delay", MPV_FORMAT_DOUBLE);
        s.chapterCount = int(d.property<int64_t>("chapters", MPV_FORMAT_INT64));
        s.loopStart = d.property<double>("ab-loop-a", MPV_FORMAT_DOUBLE, -1);
        s.loopEnd = d.property<double>("ab-loop-b", MPV_FORMAT_DOUBLE, -1);
        const auto codec = d.property("current-tracks/sub/codec");
        if (codec != d.subtitleCodec) {
            d.subtitleCodec = codec;
            d.glassSubtitles = codec == "subrip" || codec == "srt" || codec == "webvtt"
                            || codec == "text" || codec == "mov_text";
            d.set("sub-visibility", MPV_FORMAT_FLAG, int(!d.glassSubtitles));
        }
        s.subtitle = d.glassSubtitles ? d.property("sub-text") : std::string{};
    }
#ifdef _WIN32
    s.d3d11Decode = d.property("hwdec-current") == "d3d11va";
#endif
    const auto gamma = d.property("video-params/gamma");
    const bool dolby = d.property<int64_t>("current-tracks/video/dolby-vision-profile", MPV_FORMAT_INT64) > 0
                    || d.property("video-params/colormatrix") == "dolbyvision";
    s.hdr = dolby || gamma == "pq" || gamma == "hlg";
    if (s.width > 0 && s.hdr && !d.toneMappingRequested) {
        // The software render API uses swscale. Convert to linear light, map
        // highlights and convert to Rec.709 before the SDR texture is populated.
        if (dolby) {
            // Profile 5 has no compatible base-layer colours. FFmpeg/libplacebo
            // consumes the per-frame mapping metadata from the software decoder.
            const char *hwdec[] = {"set", "hwdec", "no", nullptr};
            d.api.command(d.player, hwdec);
            const char *filter[] = {"vf", "add",
                "@vetro-sdr:lavfi=[libplacebo=colorspace=bt709:color_primaries=bt709:"
                "color_trc=bt709:range=tv:tonemapping=bt.2390:apply_dolbyvision=1]", nullptr};
            d.toneMappingRequested = d.api.command(d.player, filter) >= 0;
        } else if (d.softwareOutput) {
            const char *filter[] = {"vf", "add",
                "@vetro-sdr:lavfi=[zscale=t=linear:npl=100,format=gbrpf32le,zscale=p=bt709,"
                "tonemap=tonemap=mobius:param=0.3:desat=2,zscale=t=bt709:m=bt709:r=limited,format=yuv420p]",
                nullptr};
            d.toneMappingRequested = d.api.command(d.player, filter) >= 0;
        }
    }
    s.mappedToSdr = d.toneMappingRequested && d.property("video-out-params/colormatrix") == "bt.709"
                    && d.property("video-out-params/gamma") == "bt.1886"
                    && (!dolby || d.property("video-out-params/colorlevels") == "limited");
    return s;
}

bool VideoPreview::setSuperResolution(double scale)
{
    char filter[64];
    // Scale comes from the original quarter-step enhancement policy.
    const auto steps = int(scale * 4);
    std::snprintf(filter, sizeof(filter), "@vetro-vsr:d3d11vpp=scaling-mode=nvidia:scale=%d.%02d",
                  steps / 4, steps % 4 * 25);
    const char *enable[] = {"vf", "add", filter, nullptr};
    const char *disable[] = {"vf", "remove", "@vetro-vsr", nullptr};
    return data_->api.command(data_->player, scale > 1 ? enable : disable) >= 0;
}

bool VideoPreview::attachD3D11(void *device)
{
#ifdef _WIN32
    mpv_d3d11_init_params init{device};
    mpv_render_param params[] = {{MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_D3D11)},
                                {MPV_RENDER_PARAM_D3D11_INIT_PARAMS, &init}, {}};
    return data_->api.attach(&data_->renderer, data_->player, params) >= 0;
#else
    (void)device;
    return false;
#endif
}

bool VideoPreview::attachOpenGL(ResolveGl resolve, void *context, void *display, bool wayland)
{
    mpv_opengl_init_params init{resolve, context};
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &init},
        display ? mpv_render_param{wayland ? MPV_RENDER_PARAM_WL_DISPLAY : MPV_RENDER_PARAM_X11_DISPLAY, display}
                : mpv_render_param{}, {}};
    return data_->api.attach(&data_->renderer, data_->player, params) >= 0;
}

void VideoPreview::setUpdateCallback(Callback callback, void *context)
{
    data_->api.notify(data_->renderer, callback, context);
}

bool VideoPreview::attachSoftware()
{
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_SW)}, {}};
    data_->softwareOutput = data_->api.attach(&data_->renderer, data_->player, params) >= 0;
    return data_->softwareOutput;
}

bool VideoPreview::renderD3D11(void *texture)
{
#ifdef _WIN32
    int noWait = 0;
    mpv_d3d11_fbo fbo{texture};
    mpv_render_param params[] = {{MPV_RENDER_PARAM_D3D11_FBO, &fbo},
                                {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &noWait}, {}};
    return data_->api.render(data_->renderer, params) >= 0;
#else
    (void)texture;
    return false;
#endif
}

bool VideoPreview::renderOpenGL(int fbo, int width, int height)
{
    int noWait = 0, flipY = 1;
    mpv_opengl_fbo target{fbo, width, height, 0};
    mpv_render_param params[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &target},
                                {MPV_RENDER_PARAM_FLIP_Y, &flipY},
                                {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &noWait}, {}};
    return data_->api.render(data_->renderer, params) >= 0;
}

bool VideoPreview::renderSoftware(void *pixels, int width, int height, size_t stride)
{
    int noWait = 0;
    int size[] = {width, height};
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_SW_SIZE, size}, {MPV_RENDER_PARAM_SW_FORMAT, const_cast<char *>("bgr0")},
        {MPV_RENDER_PARAM_SW_STRIDE, &stride}, {MPV_RENDER_PARAM_SW_POINTER, pixels},
        {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &noWait}, {}};
    return data_->api.render(data_->renderer, params) >= 0;
}

void VideoPreview::detachRenderer()
{
    if (data_->renderer) {
        setUpdateCallback(nullptr, nullptr);
        data_->api.detach(std::exchange(data_->renderer, nullptr));
    }
}

} // namespace vetro
