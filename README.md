<div align="center">

<img src="docs/assets/icon.png" width="96" height="96" alt="Vetro Look icon">

# Vetro Look

A local photo and video viewer for Windows and Linux, built around your folders.

**Vetro Look 3.0.4 Beta** · [Download](https://github.com/Phnem/VetroLook/releases/tag/v3.0.4-Beta) · [Changelog](CHANGELOG.md)

</div>

## Download and run

| Platform | Package | Start |
| --- | --- | --- |
| Windows x64 | Portable ZIP | Extract the entire archive and run `VetroLook.exe`. |
| Linux x86-64 | Portable tar.gz for Ubuntu 24.04 | Extract the archive, install the dependencies in its README, and run `./vetrolook`. Install `libmpv2` for video. |

Both packages and their SHA-256 checksums are on the [3.0.4 Beta release page](https://github.com/Phnem/VetroLook/releases/tag/v3.0.4-Beta). Choose a library from the sidebar, or press **Ctrl+O** to open an individual photo or video.

**This is a beta of the 3.x rewrite.** The Linux package is available for testing, and a stable Linux release is planned. For the mature Windows feature set and installers, see [Vetro Look 2.4.1](https://github.com/Phnem/VetroLook/releases/tag/v2.4.1).

## What changed since 2.4.1

| Area | Vetro Look 3.x |
| --- | --- |
| Architecture | The Win32 interface moved to Qt 6 and QML. A single portable C++ engine component shares the core media and decoding work across platforms. A Qt adapter connects the engine to the gallery and viewer. |
| Library | Background scanning starts from the folder you choose. The Photos and Folders views share a bottom dock with search, sorting and filters. The sidebar gives access to the current path, subfolders, system folders and drives. |
| Navigation | Photo tiles animate into the viewer. Folder covers fan out into their photos. Zoom, filmstrip navigation and full-screen transitions animate, with rapid stepping skipping the slide transition. |
| Editing | Crop, rotate, draw and mark up photos in place, then export a full-resolution copy. Each tool moves into a compact glass dock. Draw and Select share an in-view color palette with swatches, a color field, hue and Hex input. |
| Video | Local video plays beneath the same Tokyo Glass controls, with seeking and cached covers in the gallery, folder previews and filmstrip. Windows uses a shared Direct3D 11 target and can request RTX Video Super Resolution for eligible SDR clips on NVIDIA RTX hardware. The Linux beta uses an SDR software buffer. |
| Smart Gallery | The local TinyNeXt classifier runs in a background worker and reuses cached decisions. Windows uses Windows ML, and Linux uses the CPU ONNX Runtime. Smart Search can match paths, file types, dates and media classes. [Model card](models/MODEL_CARD.md) |

<div align="center">
<img src="docs/assets/screenshots/3.0.4-editor-palette.png" width="900" alt="The Tokyo Glass stroke color palette opened inside the photo editor">
</div>

## Speed and resource use

Vetro Look 3 scans the selected library in the background. Thumbnail decoding uses a low-priority worker pool and a persistent disk cache. The decoded-frame cache adapts to available memory. On Windows, minimizing or receiving a low-memory notification releases cached frames and graphics resources. The minimized app requests EcoQoS while preserving efficiency settings already applied by the user or the OS.

The migration also addresses the recurring CPU load observed in 2.4.1. A directory watcher overflow could repeatedly trigger whole-drive index rebuilds. The Qt library scans the selected folder tree on a background worker.

### Measured during the 3.0 migration

These figures come from Windows 11 on one PC with 12 logical CPU threads. The cold and warm rows measure caching within the 3.0 build. The frame-preparation rows compare the Qt-era engine with the 2.4.1 Win32 pipeline.

| Workload | Result |
| --- | --- |
| 400 thumbnails from 12 MP photos, 384 px long edge | 2.865 s cold, 0.149 s with the disk cache |
| Smart Gallery on 430 images | 18.2 s first pass, 0.2 s reusing cached decisions |
| Frame preparation, 45 JPEGs | 177 ms on 2.4.1, 113 ms on 3.0 |
| Frame preparation, two PNG batches | 96 → 81 ms for 6 files, 354 → 292 ms for 24 files |
| Photo navigation, key press to frame swap | About 7 ms at the median after frame caching |
| Windows idle and minimized | CPU rounded to 0.00 cores in both samples. The working set fell from about 147 MB during initial loading to 1 MB minimized, while private memory stayed around 174 MB. |

## Beta scope

- Photos use the portable JPEG, PNG and GIF pipeline. RAW, HEIC, AVIF, WebP, TIFF, PSD and other legacy decoders are still pending in the Qt build.
- Local video and core transport controls are available. HDR output and parts of the 2.4.1 playback toolset, including streaming, AI subtitles and picture-in-picture, are still pending.
- Windows installers, Explorer Space preview, file associations, and advanced photo tools such as the histogram and GPS panel are still pending.
- The Linux archive was built and tested on Ubuntu 24.04 in WSL2. Wider distribution and native hardware coverage are part of the path to the stable Linux release.

## Build from source

The Qt project lives under `qt/` and uses Qt 6.12.0 and CMake. On Windows, use Visual Studio 2022 with C++ support. On Linux, use GCC, CMake and Ninja.

```powershell
python qt/scripts/fetch_qt.py windows
powershell -ExecutionPolicy Bypass -File qt/scripts/build.ps1 -Test
```

```sh
python3 qt/scripts/fetch_qt.py linux
sh qt/scripts/build.sh test
```

The [Qt build notes](qt/README.md) cover libmpv, ONNX Runtime and desktop dependencies. The [migration plan](docs/QT_MIGRATION.md) describes the original engine and shell split. The [2.4.1 README](https://github.com/Phnem/VetroLook/blob/v2.4.1/README.md) documents the legacy Win32 build.

## License

Vetro Look is distributed under the [GNU General Public License v3.0](LICENSE). Qt, libmpv, Wuffs, libjpeg-turbo and other third-party components retain their own licenses.
