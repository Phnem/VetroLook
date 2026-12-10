# Configure this directory directly for the Qt Quick shell. A complete
# integration checkout also offers a backend for real photos.
cmake_minimum_required(VERSION 3.25)
project(VetroLookQtShell VERSION 3.0.7 LANGUAGES CXX)

find_package(Qt6 6.12.0 EXACT REQUIRED
    COMPONENTS Core Gui Qml Quick QuickControls2 ShaderTools Test)
qt_standard_project_setup(REQUIRES 6.12)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SESSION_SOURCES
    src/mediaimage.cpp
    src/mediaimage.h
    src/session/gallerymodel.cpp
    src/session/gallerymodel.h
    src/session/mediabackend.h
    src/session/viewersession.cpp
    src/session/viewersession.h
)

qt_add_executable(VetroLookQtShell
    src/main.cpp
    src/resourcepolicy.cpp
    src/resourcepolicy.h
    src/librarycontrol.cpp
    src/librarycontrol.h
    src/smoke.cpp
    src/smoke.h
    src/demo/demobackend.cpp
    src/demo/demobackend.h
)
target_include_directories(VetroLookQtShell PRIVATE src src/session src/demo)
# A windowed program named VetroLook. Tests still read its output: a GUI
# program writes to the handles a parent such as ctest hands it.
set_target_properties(VetroLookQtShell PROPERTIES WIN32_EXECUTABLE TRUE)
if(WIN32)
    set_target_properties(VetroLookQtShell PROPERTIES OUTPUT_NAME VetroLook)
    target_sources(VetroLookQtShell PRIVATE resources/vetrolook.rc)
else()
    # "VetroLook" is taken by the QML module's directory in the build tree.
    set_target_properties(VetroLookQtShell PROPERTIES OUTPUT_NAME vetrolook)
endif()
target_link_libraries(VetroLookQtShell PRIVATE
    Qt6::Quick Qt6::QuickControls2 Qt6::Test)

set(engine_available OFF)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../src/image-files.h")
    set(engine_available ON)
endif()
option(VETRO_SHELL_WITH_ENGINE "Link the Qt-free Vetro media engine" ${engine_available})
if(VETRO_SHELL_WITH_ENGINE)
    set(VETRO_QT_MPV_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/mpv-0.42"
        CACHE PATH "libmpv 0.42+ SDK for the Windows Qt viewer")
    if(WIN32)
        set(video_include "${VETRO_QT_MPV_DIR}/include")
        if(NOT EXISTS "${video_include}/mpv/render_d3d11.h" OR
           NOT EXISTS "${VETRO_QT_MPV_DIR}/libmpv-2.dll")
            set(video_include "")
        endif()
    else()
        set(video_include "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/mpv/include")
        set(VETRO_ONNXRUNTIME_ROOT "" CACHE PATH "ONNX Runtime SDK for Smart Gallery on Linux")
        if(VETRO_ONNXRUNTIME_ROOT)
            find_path(onnx_include onnxruntime_cxx_api.h
                PATHS "${VETRO_ONNXRUNTIME_ROOT}/include" "${VETRO_ONNXRUNTIME_ROOT}/build/native/include"
                REQUIRED NO_DEFAULT_PATH)
            find_library(onnx_library onnxruntime
                PATHS "${VETRO_ONNXRUNTIME_ROOT}/lib" "${VETRO_ONNXRUNTIME_ROOT}/runtimes/linux-x64/native"
                REQUIRED NO_DEFAULT_PATH)
        endif()
    endif()
    function(add_vetro_engine)
        set(VETRO_ENGINE_ONLY ON)
        set(VETRO_ENGINE_VIDEO_INCLUDE "${video_include}")
        set(VETRO_ENGINE_ONNX_INCLUDE "${onnx_include}")
        set(VETRO_ENGINE_ONNX_LIBRARY "${onnx_library}")
        set(BUILD_TESTING OFF)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
        add_subdirectory(".." vetro-engine EXCLUDE_FROM_ALL)
    endfunction()
    add_vetro_engine()
    target_link_libraries(VetroLookQtShell PRIVATE vetro_engine)
    if(video_include)
        target_compile_definitions(VetroLookQtShell PRIVATE VETRO_QT_HAS_VIDEO)
        if(WIN32)
            find_package(Qt6GuiPrivate 6.12.0 EXACT REQUIRED)
            target_link_libraries(VetroLookQtShell PRIVATE Qt6::GuiPrivate)
            add_custom_command(TARGET VetroLookQtShell POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${VETRO_QT_MPV_DIR}/libmpv-2.dll" "$<TARGET_FILE_DIR:VetroLookQtShell>")
        endif()
    endif()
    target_sources(VetroLookQtShell PRIVATE
        src/quicklook.cpp src/quicklook.h
        src/engine/enginebackend.cpp src/engine/enginebackend.h
        src/engine/thumbcache.cpp src/engine/thumbcache.h
        src/engine/smartclassifier.cpp src/engine/smartclassifier.h
        src/engine/smartmodel.h)
    if(WIN32)
        # Smart Gallery runs the 2.4.1 TinyNeXt model through Windows ML.
        target_sources(VetroLookQtShell PRIVATE src/engine/smartmodel-win.cpp
            src/quicklook-win.cpp ../src/explorer.cpp ../src/explorer.h)
        target_link_libraries(VetroLookQtShell PRIVATE shell32 ole32 oleaut32 uuid user32)
        set_source_files_properties(src/engine/smartmodel-win.cpp PROPERTIES COMPILE_OPTIONS "/bigobj")
        target_link_libraries(VetroLookQtShell PRIVATE windowsapp)
        target_compile_definitions(VetroLookQtShell PRIVATE NOMINMAX)
    elseif(onnx_library)
        target_sources(VetroLookQtShell PRIVATE src/engine/smartmodel-linux.cpp)
        target_compile_definitions(VetroLookQtShell PRIVATE VETRO_QT_HAS_ONNX)
        set_target_properties(VetroLookQtShell PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
    endif()
    target_include_directories(VetroLookQtShell PRIVATE src/engine)
    target_compile_definitions(VetroLookQtShell PRIVATE VETRO_SHELL_WITH_ENGINE)
endif()

set(QML_FILES
    DockButton EditorPalette EditRuler FolderCard FolderMorph FolderPaper FrostBackdrop GlassHint GlassPanel Icon IconButton LabelButton LibraryView Main
    PhotoEditor PhotoMorph PhotoRotation PhotoViewer Popover QuickLook ResizeHandles RoundedImage SearchPill SegmentedSlider SideMenu
    Spring Theme VideoCaptions VideoTransport VSwitch WindowActions)
list(TRANSFORM QML_FILES PREPEND qml/)
list(TRANSFORM QML_FILES APPEND .qml)
foreach(file IN LISTS QML_FILES)
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(VetroLookQtShell
    URI VetroLook.Shell
    VERSION 1.0
    QML_FILES ${QML_FILES}
    SOURCES ${SESSION_SOURCES} src/frameview.cpp src/frameview.h src/photoedits.cpp src/photoedits.h
            src/videosurface.cpp src/videosurface.h src/windowmotion.cpp src/windowmotion.h
)
target_include_directories(VetroLookQtShell PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Optional, pre-staged portable media codecs and Qt image plugins for local
# builds. The Windows and Linux release bundles use the same directory layout.
set(VETRO_MEDIA_TOOLS_DIR "" CACHE PATH "Directory with portable media helpers")
set(VETRO_IMAGE_PLUGINS_DIR "" CACHE PATH "Directory with Qt imageformat plugins")
if(VETRO_MEDIA_TOOLS_DIR)
    add_custom_command(TARGET VetroLookQtShell POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${VETRO_MEDIA_TOOLS_DIR}" "$<TARGET_FILE_DIR:VetroLookQtShell>/media-tools"
        VERBATIM)
endif()
if(VETRO_IMAGE_PLUGINS_DIR)
    add_custom_command(TARGET VetroLookQtShell POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${VETRO_IMAGE_PLUGINS_DIR}" "$<TARGET_FILE_DIR:VetroLookQtShell>/imageformats"
        VERBATIM)
endif()


qt_add_shaders(VetroLookQtShell shell_shaders
    PREFIX "/shaders"
    FILES shaders/glass.frag shaders/rounded.frag
)

include(CTest)
if(BUILD_TESTING)
    qt_add_executable(tst_session tests/tst_session.cpp ${SESSION_SOURCES})
    set_target_properties(tst_session PROPERTIES WIN32_EXECUTABLE FALSE)
    target_include_directories(tst_session PRIVATE src src/session)
    target_link_libraries(tst_session PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test)
    add_test(NAME session-contract COMMAND tst_session)
    set_tests_properties(session-contract PROPERTIES TIMEOUT 60)

    add_test(NAME shell-smoke COMMAND VetroLookQtShell --smoke)
    set_tests_properties(shell-smoke PROPERTIES TIMEOUT 180)
    set(shell_tests session-contract shell-smoke)
    if(VETRO_SHELL_WITH_ENGINE)
        add_test(NAME engine-folder COMMAND VetroLookQtShell --engine-smoke
            --folder "${CMAKE_CURRENT_SOURCE_DIR}/../libjpeg-turbo/testimages")
        set_tests_properties(engine-folder PROPERTIES TIMEOUT 45)
        list(APPEND shell_tests engine-folder)
    endif()

    # Without a console Qt on Windows logs to the debugger; keep it in ctest.
    set_tests_properties(${shell_tests} PROPERTIES
        ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")

    if(WIN32)
        # Let ctest find the Qt DLLs of the SDK this tree was configured with.
        set_tests_properties(${shell_tests} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
endif()
