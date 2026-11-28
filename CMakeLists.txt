cmake_minimum_required(VERSION 3.25)
project(VetroLook VERSION 2.4.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
 set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
include(CTest)
get_filename_component(PARENT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libjpeg-turbo/CMakeLists.txt")
 set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
else()
 set(ROOT "${PARENT_ROOT}")
endif()
include(ExternalProject)

# ---------------------------------------------------------------- libjpeg ---
# SIMD is not a nicety here: it is most of the JPEG decode budget, and JPEG is
# the format the viewer opens most. It needs NASM, so the build looks for one
# rather than silently producing a scalar build nobody notices until they
# benchmark it. VETRO_JPEG_SIMD reports what actually happened.
find_program(VETRO_NASM NAMES nasm
 HINTS "${ROOT}/tools/nasm/nasm-2.16.03" "${ROOT}/tools/nasm" ENV NASM_PATH
 PATHS "$ENV{ProgramFiles}/NASM" "$ENV{LOCALAPPDATA}/bin/NASM")
if(VETRO_NASM)
 set(VETRO_JPEG_SIMD ON)
 message(STATUS "libjpeg-turbo SIMD: ON (nasm at ${VETRO_NASM})")
else()
 set(VETRO_JPEG_SIMD OFF)
 message(WARNING "libjpeg-turbo SIMD: OFF - no nasm found. JPEG decoding will be "
  "roughly two to three times slower. Run build.ps1, which fetches NASM, or set "
  "-DVETRO_NASM=<path to nasm.exe>.")
endif()
set(VETRO_JPEG_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/jpeg")
set(VETRO_JPEG_ARGS
 -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=ON
 -DWITH_TOOLS=OFF -DWITH_TESTS=OFF -DWITH_SIMD=${VETRO_JPEG_SIMD}
 "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}")
if(VETRO_NASM)
 list(APPEND VETRO_JPEG_ARGS "-DCMAKE_ASM_NASM_COMPILER=${VETRO_NASM}")
endif()
if(MSVC)
 set(VETRO_JPEG_ARCHIVE turbojpeg-static.lib)
 if(CMAKE_MSVC_RUNTIME_LIBRARY MATCHES "DLL$")
  list(APPEND VETRO_JPEG_ARGS -DWITH_CRT_DLL=ON)
 else()
  list(APPEND VETRO_JPEG_ARGS -DWITH_CRT_DLL=OFF)
 endif()
else()
 set(VETRO_JPEG_ARCHIVE "${CMAKE_STATIC_LIBRARY_PREFIX}turbojpeg${CMAKE_STATIC_LIBRARY_SUFFIX}")
endif()

add_library(turbojpeg-static STATIC IMPORTED)
get_property(VETRO_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(VETRO_MULTI_CONFIG)
 set(VETRO_JPEG_BUILD_CONFIG --config $<CONFIG>)
 foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
  string(TOUPPER "${config}" config_key)
  set_property(TARGET turbojpeg-static PROPERTY IMPORTED_LOCATION_${config_key}
   "${VETRO_JPEG_BINARY_DIR}/${config}/${VETRO_JPEG_ARCHIVE}")
 endforeach()
 set(VETRO_JPEG_BYPRODUCT "${VETRO_JPEG_BINARY_DIR}/$<CONFIG>/${VETRO_JPEG_ARCHIVE}")
else()
 set(VETRO_JPEG_BYPRODUCT "${VETRO_JPEG_BINARY_DIR}/${VETRO_JPEG_ARCHIVE}")
 set_property(TARGET turbojpeg-static PROPERTY IMPORTED_LOCATION "${VETRO_JPEG_BYPRODUCT}")
endif()

ExternalProject_Add(jpeg_build
 SOURCE_DIR "${ROOT}/libjpeg-turbo" BINARY_DIR "${VETRO_JPEG_BINARY_DIR}"
 CMAKE_ARGS ${VETRO_JPEG_ARGS}
 BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> ${VETRO_JPEG_BUILD_CONFIG} --target turbojpeg-static
 INSTALL_COMMAND "" BUILD_BYPRODUCTS "${VETRO_JPEG_BYPRODUCT}")
add_dependencies(turbojpeg-static jpeg_build)

add_library(vetro_engine STATIC src/media.cpp src/modes.cpp src/enhance.cpp
 src/image-frame.cpp src/image-files.cpp src/jpeg.cpp src/wuffs.cpp third_party/exif.cpp)
target_include_directories(vetro_engine PRIVATE
 "${ROOT}/libjpeg-turbo/src" "${VETRO_JPEG_BINARY_DIR}" "${ROOT}/wuffs/release/c" third_party)
target_link_libraries(vetro_engine PRIVATE turbojpeg-static)
target_include_directories(vetro_engine PUBLIC src)
target_compile_features(vetro_engine PUBLIC cxx_std_20)
target_sources(vetro_engine PRIVATE src/gallery-input.cpp src/gallery-input.h)
if(VETRO_ENGINE_ONNX_LIBRARY)
 target_sources(vetro_engine PRIVATE src/smart-onnx.cpp src/smart-onnx.h)
 target_include_directories(vetro_engine PRIVATE "${VETRO_ENGINE_ONNX_INCLUDE}")
 target_link_libraries(vetro_engine PRIVATE "${VETRO_ENGINE_ONNX_LIBRARY}")
endif()
if(VETRO_ENGINE_VIDEO_INCLUDE)
 target_sources(vetro_engine PRIVATE src/video-preview.cpp src/video-preview.h)
 target_include_directories(vetro_engine PRIVATE "${VETRO_ENGINE_VIDEO_INCLUDE}")
 target_link_libraries(vetro_engine PRIVATE ${CMAKE_DL_LIBS})
endif()
if(WIN32)
 target_sources(vetro_engine PRIVATE src/media-file-win.cpp)
 target_link_libraries(vetro_engine PRIVATE shlwapi)
 target_compile_definitions(vetro_engine PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
 target_sources(vetro_engine PRIVATE src/media-file-posix.cpp)
endif()
if(MSVC)
 target_compile_options(vetro_engine PRIVATE /utf-8 /W4)
endif()
if(BUILD_TESTING)
 add_executable(VetroEngineMediaTests tests/engine-media-test.cpp)
 target_link_libraries(VetroEngineMediaTests PRIVATE vetro_engine)
 add_test(NAME engine.media COMMAND VetroEngineMediaTests)
 set_tests_properties(engine.media PROPERTIES TIMEOUT 15)
 add_executable(VetroEnhanceTests tests/enhance-test.cpp)
 target_link_libraries(VetroEnhanceTests PRIVATE vetro_engine)
 add_test(NAME engine.enhancement COMMAND VetroEnhanceTests)
 add_executable(VetroEngineImageTests tests/engine-image-test.cpp)
 target_link_libraries(VetroEngineImageTests PRIVATE vetro_engine)
 add_test(NAME engine.image COMMAND VetroEngineImageTests
  "${ROOT}/libjpeg-turbo/testimages")
endif()

option(VETRO_ENGINE_ONLY "Build the Qt-free engine and its tests only" OFF)
if(VETRO_ENGINE_ONLY OR NOT WIN32)
 return()
endif()

foreach(opt ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO LIBWEBPMUX WEBPMUX EXTRAS)
 set(WEBP_BUILD_${opt} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory("${ROOT}/libwebp" webp EXCLUDE_FROM_ALL)
file(GLOB_RECURSE RAW_SOURCES CONFIGURE_DEPENDS "${ROOT}/LibRaw/src/*.cpp")
list(FILTER RAW_SOURCES EXCLUDE REGEX "_ph\\.cpp$")
add_library(vetro_raw STATIC ${RAW_SOURCES})
target_include_directories(vetro_raw PUBLIC "${ROOT}/LibRaw")
target_compile_definitions(vetro_raw PRIVATE LIBRAW_NODLL NOMINMAX _CRT_SECURE_NO_WARNINGS)
# ------------------------------------------------------------ metadata ---
# Exiv2 reads EXIF, IPTC, XMP and MakerNotes from one place, and vendors the
# Adobe XMP Toolkit (xmpsdk/) for the XMP half. That toolkit needs expat, so
# expat is built first. Both are static; see LICENSE_AUDIT.md for the licence
# reasoning and THIRD_PARTY_NOTICES.txt for the required notices.
set(VETRO_EXPAT_LIB "${CMAKE_BINARY_DIR}/expat/Release/libexpatMT.lib")
ExternalProject_Add(expat_build SOURCE_DIR "${ROOT}/libexpat/expat" BINARY_DIR "${CMAKE_BINARY_DIR}/expat"
 CMAKE_ARGS -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_EXAMPLES=OFF
            -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_DOCS=OFF -DEXPAT_BUILD_PKGCONFIG=OFF
            -DEXPAT_MSVC_STATIC_CRT=ON
 INSTALL_COMMAND "" BUILD_BYPRODUCTS "${VETRO_EXPAT_LIB}")
set(VETRO_EXIV2_LIB "${CMAKE_BINARY_DIR}/exiv2/lib/Release/exiv2.lib")
set(VETRO_EXIV2_XMP_LIB "${CMAKE_BINARY_DIR}/exiv2/xmpsdk/exiv2-xmp.dir/Release/exiv2-xmp.lib")
ExternalProject_Add(exiv2_build SOURCE_DIR "${ROOT}/exiv2" BINARY_DIR "${CMAKE_BINARY_DIR}/exiv2"
 DEPENDS expat_build
 CMAKE_ARGS -DBUILD_SHARED_LIBS=OFF -DEXIV2_ENABLE_DYNAMIC_RUNTIME=OFF -DEXIV2_ENABLE_XMP=ON
            -DEXIV2_ENABLE_PNG=OFF -DEXIV2_ENABLE_BMFF=OFF -DEXIV2_ENABLE_BROTLI=OFF
            -DEXIV2_ENABLE_VIDEO=OFF -DEXIV2_ENABLE_INIH=OFF -DEXIV2_ENABLE_NLS=OFF
            -DEXIV2_BUILD_SAMPLES=OFF -DEXIV2_BUILD_EXIV2_COMMAND=OFF -DEXIV2_BUILD_UNIT_TESTS=OFF
            -DEXIV2_ENABLE_WEBREADY=OFF -DEXIV2_ENABLE_CURL=OFF
            -DEXPAT_LIBRARY=${VETRO_EXPAT_LIB} -DEXPAT_INCLUDE_DIR=${ROOT}/libexpat/expat/lib
            -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
            # expat is static here, so its headers must not declare dllimport.
            "-DCMAKE_C_FLAGS=-DXML_STATIC" "-DCMAKE_CXX_FLAGS=-DXML_STATIC"
 INSTALL_COMMAND "" BUILD_BYPRODUCTS "${VETRO_EXIV2_LIB}" "${VETRO_EXIV2_XMP_LIB}")
add_library(vetro_expat STATIC IMPORTED)
set_target_properties(vetro_expat PROPERTIES IMPORTED_LOCATION "${VETRO_EXPAT_LIB}")
add_dependencies(vetro_expat expat_build)
add_library(vetro_exiv2_xmp STATIC IMPORTED)
set_target_properties(vetro_exiv2_xmp PROPERTIES IMPORTED_LOCATION "${VETRO_EXIV2_XMP_LIB}")
add_dependencies(vetro_exiv2_xmp exiv2_build)
add_library(vetro_exiv2 INTERFACE)
add_library(vetro_exiv2_core STATIC IMPORTED)
set_target_properties(vetro_exiv2_core PROPERTIES IMPORTED_LOCATION "${VETRO_EXIV2_LIB}")
add_dependencies(vetro_exiv2_core exiv2_build)
target_link_libraries(vetro_exiv2 INTERFACE vetro_exiv2_core vetro_exiv2_xmp vetro_expat)
target_include_directories(vetro_exiv2 INTERFACE "${ROOT}/exiv2/include" "${CMAKE_BINARY_DIR}/exiv2" "${ROOT}/libexpat/expat/lib")
target_compile_definitions(vetro_exiv2 INTERFACE exiv2lib_STATIC XML_STATIC)

add_library(vetro_exr STATIC "${ROOT}/tinyexr/tinyexr.cc" "${ROOT}/tinyexr/deps/miniz/miniz.c")
target_include_directories(vetro_exr PUBLIC "${ROOT}/tinyexr" PRIVATE "${ROOT}/tinyexr/deps/miniz")
target_compile_definitions(vetro_exr PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
add_library(dav1d::dav1d STATIC IMPORTED GLOBAL)
set_target_properties(dav1d::dav1d PROPERTIES IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/build-dav1d/src/libdav1d.a" INTERFACE_INCLUDE_DIRECTORIES "${ROOT}/dav1d/include")
set(AVIF_CODEC_DAV1D SYSTEM CACHE STRING "" FORCE)
set(AVIF_LIBYUV OFF CACHE STRING "" FORCE)
add_subdirectory("${ROOT}/libavif" avif EXCLUDE_FROM_ALL)
set(VETRO_MPV_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mpv" CACHE PATH "libmpv development package used by the viewer and probes")
add_executable(VetroLook WIN32 src/main.cpp src/browser.cpp src/smartgallery.cpp src/shellmedia.cpp src/videomode.cpp src/mpvengine.cpp src/preview.cpp src/subtitles.cpp src/mediastate.cpp src/streaming.cpp src/resolver.cpp src/transcript.cpp src/ai.cpp src/smtc.cpp src/capability.cpp src/pacing.cpp src/governor.cpp src/gfx.cpp src/pipeline.cpp src/theme.cpp src/meta.cpp src/metaread.cpp src/metacache.cpp src/favourites.cpp src/lensdb.cpp src/thumbs.cpp src/index.cpp src/usn.cpp src/dnd.cpp src/actions.cpp src/shellreg.cpp src/share.cpp src/decoders.cpp src/psd.cpp src/explorer.cpp src/integrations.cpp src/tc_ini.cpp resources/app.rc)
target_include_directories(VetroLook PRIVATE "${VETRO_MPV_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/third_party/whisper/include" "${ROOT}/libjpeg-turbo/src" "${CMAKE_BINARY_DIR}/jpeg" "${ROOT}/libwebp/src" "${ROOT}/tinyexr/deps/miniz" third_party)
target_compile_definitions(VetroLook PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX LIBRAW_NODLL _CRT_SECURE_NO_WARNINGS)
target_compile_options(VetroLook PRIVATE /W4 /utf-8 /O2 /Gy /Gw /MP)
target_link_options(VetroLook PRIVATE /OPT:REF /OPT:ICF /INCREMENTAL:NO)
target_link_libraries(VetroLook PRIVATE vetro_engine turbojpeg-static webpdecoder webpdemux vetro_raw vetro_exr vetro_exiv2 avif d2d1 d3d11 dxgi dxguid dcomp dwrite dwmapi windowscodecs shell32 shlwapi ole32 oleaut32 uuid comdlg32 advapi32 gdi32 psapi propsys powrprof runtimeobject windowsapp urlmon bcrypt)
set(VETRO_DEFAULT_OUTPUT_DIR "${ROOT}/dist")
set(VETRO_OUTPUT_DIR "${VETRO_DEFAULT_OUTPUT_DIR}" CACHE PATH "Application output directory")
set_target_properties(VetroLook PROPERTIES OUTPUT_NAME "VetroLook" RUNTIME_OUTPUT_DIRECTORY_RELEASE "${VETRO_OUTPUT_DIR}")
# The Lensfun database travels with the application: 5 MB of CC-BY-SA 3.0 XML,
# read at runtime by lensdb.cpp. See third_party/lensfun-db/COPYING.CC_BY-SA_3.0.
# The playback library travels beside the executable, and is loaded by name from
# there the first time a film is opened. A build without it is still a complete
# image viewer; it simply reports that video cannot be played.
if(EXISTS "${VETRO_MPV_DIR}/libmpv-2.dll")
 add_custom_command(TARGET VetroLook POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
   "${VETRO_MPV_DIR}/libmpv-2.dll" "$<TARGET_FILE_DIR:VetroLook>/libmpv-2.dll"
  COMMENT "Copying the playback library")
endif()
add_custom_command(TARGET VetroLook POST_BUILD
 COMMAND ${CMAKE_COMMAND} -E copy_if_different
  "${CMAKE_CURRENT_SOURCE_DIR}/README.txt" "$<TARGET_FILE_DIR:VetroLook>/README.txt"
 COMMAND ${CMAKE_COMMAND} -E copy_if_different
  "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.txt" "$<TARGET_FILE_DIR:VetroLook>/THIRD_PARTY_NOTICES.txt"
 COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_FILE_DIR:VetroLook>/lensfun-db"
 COMMAND ${CMAKE_COMMAND} -E copy_directory
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lensfun-db" "$<TARGET_FILE_DIR:VetroLook>/lensfun-db"
 COMMENT "Copying the Lensfun lens database")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/models/gallery-tinynext.onnx")
 add_custom_command(TARGET VetroLook POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
   "${CMAKE_CURRENT_SOURCE_DIR}/models" "$<TARGET_FILE_DIR:VetroLook>/models"
  COMMENT "Copying the Smart Gallery model and policy")
endif()

option(VETRO_REVIEW_MODE "Isolate this build from the installed application" OFF)
if(VETRO_REVIEW_MODE)
 target_compile_definitions(VetroLook PRIVATE VETRO_REVIEW_BUILD)
endif()


add_executable(VetroActionTests EXCLUDE_FROM_ALL tests/actions-test.cpp src/actions.cpp src/decoders.cpp src/pipeline.cpp src/psd.cpp)
add_executable(VetroIndexTests EXCLUDE_FROM_ALL tests/index-test.cpp src/index.cpp src/usn.cpp)
target_compile_definitions(VetroIndexTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroIndexTests PRIVATE /utf-8 /W4)
target_link_libraries(VetroIndexTests PRIVATE shell32 ole32 advapi32)
add_executable(VetroDndTests EXCLUDE_FROM_ALL tests/dnd-test.cpp src/dnd.cpp)
target_compile_definitions(VetroDndTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroDndTests PRIVATE /utf-8 /W4)
target_link_libraries(VetroDndTests PRIVATE shell32 ole32)
add_executable(VetroUsnDiagnostic EXCLUDE_FROM_ALL tests/usn-diagnostic.cpp src/usn.cpp)
add_executable(VetroTcIniTests EXCLUDE_FROM_ALL tests/tc-ini-test.cpp src/tc_ini.cpp)
target_compile_definitions(VetroTcIniTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroTcIniTests PRIVATE /utf-8 /W4)
add_executable(VetroOrientationTests EXCLUDE_FROM_ALL tests/orientation-test.cpp src/decoders.cpp src/pipeline.cpp src/psd.cpp)
add_executable(VetroPsdMemoryTests EXCLUDE_FROM_ALL tests/psd-memory-test.cpp tests/psd-baseline.cpp src/psd.cpp)
add_executable(VetroMetadataTests EXCLUDE_FROM_ALL tests/metadata-test.cpp src/metaread.cpp src/metacache.cpp src/favourites.cpp src/lensdb.cpp)
add_executable(VetroBench EXCLUDE_FROM_ALL tests/bench.cpp src/decoders.cpp src/pipeline.cpp src/psd.cpp)
add_executable(VetroDecodeProbe EXCLUDE_FROM_ALL tests/decode-probe.cpp src/decoders.cpp src/pipeline.cpp src/psd.cpp)
add_executable(VetroRawStressTests EXCLUDE_FROM_ALL src/shellmedia.cpp tests/raw-stress-test.cpp src/thumbs.cpp src/decoders.cpp src/pipeline.cpp src/psd.cpp)
add_executable(VetroFilmstripStressTests EXCLUDE_FROM_ALL src/shellmedia.cpp tests/filmstrip-stress-test.cpp src/thumbs.cpp src/decoders.cpp src/pipeline.cpp src/psd.cpp)
# Prototype B: the feasibility gate for Video Mode's presentation path. Builds
# only when the libmpv development package has been fetched into third_party.
# See docs/STAGES.md and tools/fetch-mpv.ps1.
if(EXISTS "${VETRO_MPV_DIR}/mpv.lib" AND EXISTS "${VETRO_MPV_DIR}/include/mpv/client.h")
 add_executable(VetroMpvProbe EXCLUDE_FROM_ALL tests/mpv-composition-probe.cpp)
 target_include_directories(VetroMpvProbe PRIVATE "${VETRO_MPV_DIR}/include")
 target_compile_definitions(VetroMpvProbe PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
 target_compile_options(VetroMpvProbe PRIVATE /utf-8 /W4)
 target_link_libraries(VetroMpvProbe PRIVATE "${VETRO_MPV_DIR}/mpv.lib" d3d11 dxgi dcomp user32)
 add_custom_command(TARGET VetroMpvProbe POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
   "${VETRO_MPV_DIR}/libmpv-2.dll" "$<TARGET_FILE_DIR:VetroMpvProbe>/libmpv-2.dll")
endif()

# Playback quality: frame pacing, the Resource Governor and the capability
# matrix. The decisions are pure functions of a sample struct, so they are tested
# without a film; the last section of the test probes this machine and prints it.
add_executable(VetroQualityTests EXCLUDE_FROM_ALL tests/quality-test.cpp src/pacing.cpp src/governor.cpp src/capability.cpp src/subtitles.cpp src/mediastate.cpp)
target_compile_definitions(VetroQualityTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroQualityTests PRIVATE /utf-8 /W4)
target_link_libraries(VetroQualityTests PRIVATE d3d11 dxgi dxguid user32 advapi32 psapi powrprof shell32 ole32)

# Stage 4's gate: a second, output-less decoder answering "what frame is here"
# from anywhere in a film, without the playback engine being involved. Built
# only where the libmpv development package has been fetched, like the
# composition probe.
if(EXISTS "${VETRO_MPV_DIR}/include/mpv/client.h")
 add_executable(VetroPreviewProbe EXCLUDE_FROM_ALL tests/preview-probe.cpp src/preview.cpp src/mpvengine.cpp)
 target_include_directories(VetroPreviewProbe PRIVATE "${VETRO_MPV_DIR}/include" src)
 target_compile_definitions(VetroPreviewProbe PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
 target_compile_options(VetroPreviewProbe PRIVATE /utf-8 /W4)
 target_link_libraries(VetroPreviewProbe PRIVATE ole32)
endif()

# The media router and the mode lifecycle: what decides which presentation mode
# a file gets. Pure logic, so it is tested against synthetic container headers.
add_executable(VetroMediaTests EXCLUDE_FROM_ALL tests/media-test.cpp src/streaming.cpp)
target_compile_definitions(VetroMediaTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroMediaTests PRIVATE /utf-8 /W4)
target_link_libraries(VetroMediaTests PRIVATE vetro_engine)
# A stand-in for yt-dlp with the same output contract, so the resolver path --
# job object, timeout, cancellation, parsing -- is tested without a site.
add_executable(VetroResolverStub EXCLUDE_FROM_ALL tests/resolver-stub.cpp)
target_compile_definitions(VetroResolverStub PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroResolverStub PRIVATE /utf-8 /W4)
set_target_properties(VetroResolverStub PROPERTIES OUTPUT_NAME yt-dlp)
# AI subtitles without a model: planning, settling, filters, export, cache, silence skip.
add_executable(VetroTranscriptTests EXCLUDE_FROM_ALL tests/transcript-test.cpp src/transcript.cpp)
target_compile_definitions(VetroTranscriptTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroTranscriptTests PRIVATE /utf-8 /W4)
add_executable(VetroGuiBench EXCLUDE_FROM_ALL tests/blackbox-harness.cpp)
target_compile_definitions(VetroGuiBench PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(VetroGuiBench PRIVATE /utf-8 /W4 /O2)
target_link_libraries(VetroGuiBench PRIVATE d3d11 dxgi psapi user32 gdi32 shell32)

# A keyboard-driven visual target used only to smoke-test the independent GUI
# benchmark harness on machines where no viewer is available yet.
add_executable(VetroGuiBenchTestWindow WIN32 EXCLUDE_FROM_ALL tests/blackbox-test-window.cpp)
target_compile_definitions(VetroGuiBenchTestWindow PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(VetroGuiBenchTestWindow PRIVATE /utf-8 /W4 /O2)
target_link_libraries(VetroGuiBenchTestWindow PRIVATE user32 gdi32)
target_compile_definitions(VetroUsnDiagnostic PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VetroUsnDiagnostic PRIVATE /utf-8 /W4)
target_link_libraries(VetroUsnDiagnostic PRIVATE advapi32)
get_target_property(VETRO_INCLUDES VetroLook INCLUDE_DIRECTORIES)
get_target_property(VETRO_DEFINITIONS VetroLook COMPILE_DEFINITIONS)
get_target_property(VETRO_LIBRARIES VetroLook LINK_LIBRARIES)
target_include_directories(VetroActionTests PRIVATE src ${VETRO_INCLUDES})
target_compile_definitions(VetroActionTests PRIVATE ${VETRO_DEFINITIONS})
target_compile_options(VetroActionTests PRIVATE /utf-8 /O2)
target_link_libraries(VetroActionTests PRIVATE ${VETRO_LIBRARIES})
target_include_directories(VetroDecodeProbe PRIVATE src ${VETRO_INCLUDES})
target_compile_definitions(VetroDecodeProbe PRIVATE ${VETRO_DEFINITIONS})
target_compile_options(VetroDecodeProbe PRIVATE /utf-8 /O2)
target_link_libraries(VetroDecodeProbe PRIVATE ${VETRO_LIBRARIES} psapi)
foreach(target VetroRawStressTests VetroFilmstripStressTests VetroBench VetroMetadataTests VetroPsdMemoryTests VetroOrientationTests)
 target_include_directories(${target} PRIVATE src ${VETRO_INCLUDES})
 target_compile_definitions(${target} PRIVATE ${VETRO_DEFINITIONS})
 target_compile_options(${target} PRIVATE /utf-8 /O2)
 target_link_libraries(${target} PRIVATE ${VETRO_LIBRARIES} psapi)
endforeach()
target_compile_definitions(VetroFilmstripStressTests PRIVATE VETRO_THUMB_TESTS)
target_compile_definitions(VetroRawStressTests PRIVATE VETRO_THUMB_TESTS)
