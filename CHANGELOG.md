# Changelog

## 3.0.8 — 2026-12-10

- Released the Qt-based viewer as a stable version for Windows x64 and Ubuntu 24.04 x86-64.
- Restored Quick Look in Windows File Explorer. Press Space to preview a selected image, video, or image archive. The preview follows the Explorer selection and closes with Space or Escape.
- Restored the `--quicklook` and `--preview` command-line options on Windows and Linux. Open a file in the full viewer from the preview window.
- Added a Quick Look command in the sidebar settings and optional launch at Windows sign-in through the tray menu.

## 3.0.7 Beta — 2026-11-30

- Added BMP, TIFF, AVIF, JPEG XL, HEIC/HEIF, SVG, ICO, ICNS, PSD composites, TGA, DDS, OpenEXR and Radiance HDR to the Qt gallery and photo viewer.
- Added GIF and WebP animation, embedded Motion Photo playback, and Apple Live Photo pairs with matching content identifiers.
- Restored embedded JPEG previews and full RAW development for DNG, CR2, CR3, NEF, ARW, RAF, ORF and RW2.
- Applied EXIF orientation and embedded ICC profiles. Photo Info now reads EXIF, IPTC and XMP.
- Opened ZIP, RAR, 7z, CBZ and CBR from the file picker. The viewer reads individual images into memory.
- Added HDR10, HLG and Dolby Vision tone mapping for SDR playback. Verified representative files for all listed video containers, video and audio codecs, embedded ASS/SSA, SRT and PGS, and external SRT.
- Added wheel and arrow-key control to the speed, rotation and brush-size rulers while the pointer is over the control.

## 3.0.6 Alpha — 2026-11-29 (pre-release)

- Replaced the video speed buttons with the Vetro Collection audiobook ruler. It covers 0.5× to 3× in 0.05× steps, shows the current speed above the scale, and includes five presets.

## 3.0.5 Alpha — 2026-11-29 (pre-release)

- Ported the 2.4.1 two-row Tokyo Glass video dock with play and pause, skip controls, volume, separate audio and subtitle track menus, playback speed, full screen and compact picture in picture.
- Added local hover and scrub previews, a glass overlay for plain-text subtitles and direct HTTP(S) video addresses.
- Restored chapter jumps, frame stepping, delay controls, A–B loops, video zoom, frame snapshots, local resume and automatic advance within a folder.

## 3.0.4 Beta — 2026-11-29

- Replaced the system stroke-color dialog with an animated Tokyo Glass popover inside Draw and Select.
- Added quick swatches, a saturation and brightness field, a hue slider, a preview of the current ink and editable Hex input. Both annotation tools share the chosen color.
- Escape closes the popover while keeping the annotation tool open. A click on the photo dismisses the palette so drawing can continue.
- Published the beta as a regular GitHub release with Windows x64 and Ubuntu 24.04 x86-64 portable packages and SHA-256 checksums.
- Reworked the project README around the Qt/C++ migration, measured performance and the work remaining before stable Windows and Linux parity.

## 3.0.3 Alpha — 2026-11-29 (pre-release)

- Made the right-hand Edit panel morph into a compact glass dock for crop, rotate, draw and select. The filmstrip, zoom controls and other viewer controls fade away while a tool is active.
- Started the crop overlay at the photo edges and added selectable aspect ratios with apply and cancel controls.
- Added a snapping rotation ruler based on the Vetro Collection player and presets for 90° left, 180° and 90° right. Viewer and editor turns now pull back, rotate and ease into place.
- Added a 1–20 stroke-size ruler. The shape picker includes an ellipse, solid and dashed rectangles and an arrow. Shift constrains the ellipse or rectangle to a circle or square.
- Grouped annotations by tool session so Cancel can remove the current marks while keeping earlier edits.
- Kept the viewer filename white and the dimensions and zoom percentage light over the photo in both themes.

## 3.0.2 Alpha — 2026-11-29 (pre-release)

- Restored the file sidebar with the current path, subfolders, system locations and drives. Added a close button to expanded search.
- Restored the right-hand Edit panel with crop, rotation, annotation and full-resolution JPEG or PNG export to a copy.
- Localized the glass tooltips and sized the information popover to its contents. Restored clipboard copy, image information and persistent favorites.
- Changed the viewer's size toggle to fill the window at the smallest scale that removes the borders. Smoothed manual zoom, photo navigation and filmstrip movement, and skipped the slide animation on rapid navigation.
- Animated full-screen entry and exit. Kept MPEG transport streams visible while excluding TypeScript source files with the same extension.

## 3.0.1 Alpha — 2026-11-29 (pre-release)

- Animated photos from their gallery tiles into the viewer and back. Restored the current photo's tile after navigating, with a fade for zoomed or rotated photos.
- Added actual video covers in the gallery, folder previews and viewer filmstrip. A dedicated worker pool extracts and caches frames through libmpv.
- Adapted stacked folder covers and opening and closing paper transitions from VAP.
- Restricted cache cleanup to recognized thumbnail files and tightened package archive validation.

## 3.0.0 Alpha 2 — 2026-11-28 (pre-release)

- Restored the live Tokyo Glass material in the library dock, popovers, window controls,
  side menu and viewer. Selected controls retain the saturated orange accent.
- Added local video playback, pause and seeking through the shared libmpv engine.
  Windows renders through Direct3D 11 and requests RTX Video Super Resolution for
  eligible SDR clips. Linux uses software video output. Video output is SDR in this build.
- Added Ctrl+O to open a local image or video from the system file dialog.
- Enabled the same calibrated TinyNeXt Smart Gallery on Linux with ONNX Runtime.
- Published portable x64 packages for both Windows and Ubuntu 24.04.
- Fixed watcher-overflow recovery in the legacy Win32 source. Overflow repair is
  scoped to the affected volume and uses the NTFS journal where possible.

## 3.0.0 Alpha — 2026-11-28 (pre-release)

The first public build of the Qt Quick rewrite shipped as a portable Windows
package. Linux could be built from source. The initial scope covered still
photos and the library.

- Replaced the Win32 front end with Qt Quick and QML and extracted a portable C++ media engine. The initial photo pipeline handled JPEG, PNG and GIF.
- Added a virtualized image grid, asynchronous previews and adjacent-frame prefetching and caching.
- New library layout: the top keeps only a round menu button and the window controls; one dock at the bottom holds the Photos / Folders switch, a short search pill, and round Sort and Filter buttons.
- Solid colours across the interface: selected controls are filled with the accent and carry white type instead of a pale tint.
- Motion ported from Vetro Collection: the Photos / Folders pill uses the settings-switch spring with its mid-travel stretch; the search pill grows across the dock on the island spring and types with the Springy input (letters drop in, deleted ones float away, the caret glides); Sort and Filter menus grow out of their buttons on the menu spring.
- Sorting by name, date or size in both directions, and filters by type, file size, folder scope (this folder, with subfolders, everywhere) and Smart Gallery class.
- Smart search: every word must match the name, the folder path, the type, the year, the month (English or Russian) or the Smart Gallery class.
- Smart Gallery: the 2.4 TinyNeXt model and calibrated policy run inside the engine through Windows ML, on one background core, with decisions cached per file version. Only confident decisions hide anything.
- Folders view with four-photo covers, and a side menu with theme, language, library folder and Smart Gallery status.
- Thumbnail cache on disk; thumbnails decode on every core but one at low priority (400 photos of 12 MP: 2.9 s cold, 0.15 s from the cache).
- Resource use: an idle window renders nothing; a minimised one asks Windows for efficiency mode (EcoQoS), gives back its decoded frames and working set, and never overrides efficiency mode set by the user. The frame cache is sized from free memory and shrinks on low-memory notifications.
- Worked around a Qt 6.12 problem where the DXGI vblank thread could stall all animations on multi-monitor desktops.

## 2.4.1 — 2026-10-27

- Fixed the first-run language question closing before it could be answered. A click or key that arrives while the window is still settling (the tail of an installer's Finish click, an impatient second click on a shortcut) is now ignored. Mouse input also needs real pointer movement, or a few seconds of the window being left alone, before it counts.
- Added a Settings section at the foot of the library side menu with the theme, the language and the speech-recognition model download (download, cancel, remove).

## 2.4.0 — 2026-10-05

Changes since the last published release, 2.2:

- Added a mandatory first-run English/Russian language chooser. The question is in English; close, Alt+F4 and Escape cannot dismiss it before an explicit choice. The saved preference is honored on subsequent starts, including direct-file and background launches.
- Reworked the gallery and viewer around the Tokyo Glass palette, bold typography and rounded frosted surfaces; retained glass and restored image/video ambient reflection while preserving transparency for cutout images.
- Added the existing glass sidebar to library navigation: Recent, Favorites, pinned folders, system-location icons and a compact current-path stack.
- Added folder pin/unpin actions, Recycle Bin deletion, spring-loaded drag navigation and Current folder / Subfolders / Everywhere search scopes.
- Moved folder reads and searches to background workers and improved gallery initialization and thumbnail handling.
- Added local six-class Smart Gallery inference with a persistent model-bound cache, Show all/category controls and persistent manual Show/Hide overrides.
- Staged the first complete gallery review until the user applies it. Added progress, approximate remaining time, popup-to-toast animation, completion confirmation and a smooth gallery fade.
- Preserved staged labels after Later and offered application again on the next launch. After Yes, newly added files apply automatically.
- Retried files that change while queued using their latest metadata, and reset application consent when the model identity changes.
- Bundled the exact model/policy in EXE, MSI, MSIX and portable packaging. Published its validation limitation in the model card; the original scientific gate remains failed and is not presented as a pass.
- Preserved settings, favorites and gallery corrections in the legacy clean uninstaller.
- Updated README, release documentation and package scripts to work in both the development workspace and a standalone repository checkout.

## 2.2 вЂ” 2026-09-14

- Rebuilt Video Mode chrome as dense macOS-style frosted matte material: live backdrop blur, restrained vibrancy and contrast, neutral tint, micro-grain, inner highlight, bright hairline and soft shadow.
- Replaced the transport glyphs with a consistent Phosphor Icons family and removed the ornamental disc around the primary playback action.
- Split audio tracks and subtitles into independent animated popups whose height follows their content and whose rows have real hover feedback.
- Kept the transport's DirectComposition blur stable while popups, timeline previews and subtitle bubbles appear or disappear.
- Added a dedicated picture-in-picture control and fixed repeated PiP entry, maximized-window restoration and mode-exit state leakage.
- Made the player window follow the video's aspect ratio and use the real Windows maximized state, without compact-window corner artefacts.
- Added real video magnification through mpv, controlled by the wheel and the `+`, `-`, `0` and `1` keys.
- Activated Send, Save, Save As and Delete for video files, while removing image-only Print, power and Space-preview settings from Video Mode.
- Improved video information, loading-state handling, popup close animation and the compact title treatment.
- Added release-grade MSI, Inno Setup and portable ZIP packaging plus a standalone clean uninstaller for stale legacy installations and shell registrations.
- Fixed the build pipeline retaining a cached review output directory and silently packaging an older executable.

## 2.1 вЂ” 2026-09-13

- Added media routing: a file's kind is decided by extension and, where the name is misleading, by its container signature, so a film named `.jpg` opens as a film and a photograph named `.mp4` opens as a photograph.
- Added Video Mode as a second presentation mode of the same window, with its poster frame and media facts; playback itself arrives with the engine.
- Made folder navigation and the filmstrip walk images and video together, with poster-frame tiles for films.
- Made the toolbar follow what the current mode can do, so zoom, crop, rotate and fit are absent for video rather than inert.
- Added video playback: films play in the same window, composited underneath the interface rather than in a window of their own.
- Added transport controls in the viewer's own visual language: play and pause, elapsed and total time, and a timeline that can be dragged.
- Made Space play and pause, the arrow keys seek by ten seconds, and Ctrl with an arrow move to the neighbouring file.
- Made the window take the film's shape: a 16:9 film gets a 16:9 window, a phone recording gets a tall one, and dragging an edge keeps that shape.
- Added frosted glass over video: the transport, the file name, the toolbars and the filmstrip are backed by the film itself, blurred by the compositor.
- Rebuilt the transport controls around volume, skip, play, skip, expand and a timeline, in Apple Human Interface Guidelines proportions.
- Made the playback library load only when a film is opened, so opening a photograph costs nothing and a machine without the library remains a complete image viewer.
- Added frame pacing: films are shown on the display's own cadence where that is exact, and the viewer tells the playback engine the refresh rate, which it cannot discover for itself while compositing into our window.
- Added a resource governor that protects playback: when a machine runs short, background work, prefetch, library indexing and the cost of the glass give way before the picture does, and none of it flaps back and forth.
- Added a capability probe: the adapter, its hardware decode profiles, the exact refresh rate, HDR state and paper white are read once and drive what is attempted.
- Made the engine's memory queues follow the machine's free memory rather than a fixed default.
- Added battery and thermal behaviour: on battery nothing is interpolated, enhancement is not offered, and a hidden window stops indexing the library.
- Added HDR output for displays that have it, with the film's colour graded for the panel actually in front of the viewer.
- Added a Synchronization and a Power setting while a film is open, and a Diagnostics row that copies a sanitised report of what the machine, the display and playback are doing.
- Fixed Open with: the viewer published itself to Windows as an image viewer only, so a film handed to it through the shell was opened as a damaged picture. Video and audio formats are now registered as well, under their own document type.
- Made the default-viewer row show whether this build's registration is the one published, so a build that has learned to open more formats asks to publish them.
- Added timeline previews: hovering or dragging the timeline shows the frame you are heading for, decoded by a second, output-less decoder that never disturbs playback.
- Added frame stepping with the comma and full stop keys, or Shift with the arrows: one displayed frame at a time, in both directions, with the film pausing itself.
- Made the arrow keys' seek step a setting of five or ten seconds.
- Added subtitles in the viewer's own material: plain dialogue is drawn as a frosted bubble that morphs between lines and collapses into a point after a silence, instead of blinking on and off.
- Made authored subtitle typesetting stay authored: a positioned sign, a rotation or karaoke timing is left to the engine's own renderer, decided per cue rather than per file.
- Added automatic loading of subtitle files sitting beside a film, including language-suffixed ones and subs folders.
- Added resume: a film reopens where it was left off, unless it was barely started or watched to the end.
- Added chapters, subtitle and audio delay, frame screenshots, an A-B loop and picture in picture, each on a key and each remembered with the film where that makes sense.
- Made a finished film hand over to the next one in the folder.
- Added the Windows media controls: the film appears on the lock screen and in the volume overlay, with its own timeline, and the keyboard's media keys drive it.
- Added playback from an address: a direct link, an HLS or a DASH stream opens from the command line or from the clipboard.
- Made the playback engine's own warnings reach the session log when debugging, so a stream that will not open can say why.
- Added links to web pages: a page address is handed to a separate resolver process (yt-dlp, supplied by the user), bounded by a job object, a memory limit and a 45-second timeout, and killed with the viewer. The page's title names the window, and sites that split picture and sound play both.
- Added live streams: a live HLS or DASH source says LIVE instead of a length, its timeline is the window kept since joining, and End returns to the live edge.
- Added reconnecting: a stream whose connection drops is reopened with backoff вЂ” 1, 2, 4, 8, 16 seconds, then every 30 вЂ” at the position it had reached, or at the live edge for a broadcast, and says so while it tries and when it is back.
- Made a stream that cannot play say why in a sentence: the address is gone, access was refused, the certificate did not verify, the page needs an account, or the source is DRM-protected. The engine's own words stay in Diagnostics.
- Made DRM-only services recognised by their address, so they get a clear message at once instead of a retry loop.
- Fixed the session log going silent after its first non-English line.
- Added AI subtitles, generated on this computer: press A, or choose them in the stream card, and the film's speech is transcribed a few minutes ahead of where you are and shown in the same bubble as ordinary subtitles. Audio never leaves the device.
- Added a single AI subtitles download in the вЂ¦ menu: the speech runtime, the speech detector and the model (about 1.2 GB together) arrive in one step with a progress bar, each checked against its published checksum, and can be removed again. Nothing AI-related is part of the installers.
- Made generated subtitles careful: silent stretches are never sent to the model, and credits it learned from subtitle files, lines it gets stuck repeating and doubtful words over non-speech are dropped.
- Made transcripts persistent: a film transcribed once opens with its subtitles ready, and a different model or language makes a separate transcript rather than reusing the wrong one.
- Added Shift+A to save the generated subtitles beside the film as movie.<language>.ai.srt.
- Added Skip silence, Gentle or Aggressive, for lectures and recordings with long pauses. It is off by default and never jumps over audio it could not read.
- Made transcription give way to playback: it runs below normal priority, pauses between chunks once it is well ahead, and waits whenever the resource governor asks.
- Added RTX Video Super Resolution: on an NVIDIA RTX card, a film shown larger than its own resolution is upscaled by the driver's model, automatically on mains and never in a small picture-in-picture. A Video enhancement setting chooses Off, Auto or On.
- Made enhancement step aside for the rest of a film once the governor has had to take it away, instead of switching on and off.
- Added session restore: if Vetro Look ends unexpectedly while a film is open, the next plain start brings the film back where it was.
- Made picture in picture remember where it was put on each arrangement of screens, settle into a corner when let go near one, and pin or unpin with T.
- Fixed the transport losing its frosted glass whenever a subtitle was on screen: every glass surface now has its own blur, so the bubble no longer takes it from the panel.
- Fixed the player's controls leaving an empty pane of glass behind as they faded: the glass now fades with them, and the panel shrinks into its own base as it goes.
- Fixed the subtitle bubble going blank when the controls were hidden: subtitles are no longer drawn as part of the controls.
- Made messages such as "AI subtitles on" appear above the transport and the subtitles instead of on top of them, on the same frosted glass, growing in as they appear.

## 1.1.0 вЂ” 2026-09-09

- Improved screen-sized decode and scaling paths for JPEG, PNG, TIFF, static WebP, PSD and PSB.
- Added RAW embedded-preview selection by useful dimensions and richer decoder/performance verification.
- Kept the trusted AVIF decode path after rejecting a platform-codec shortcut that did not meet fidelity checks.
- Made all Windows distribution formats carry the Lensfun profile database, README and third-party notices.
- Updated release documentation and package verification information.

## 1.0.1

- Added silent installer support for WinGet.

## 1.0.0

- Initial public release.
