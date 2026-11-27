# Standalone Qt Quick shell for Vetro Look. Nothing here depends on the root
# project; configure this directory directly.
cmake_minimum_required(VERSION 3.25)
project(VetroLookQtShell VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 6.12.0 EXACT REQUIRED
    COMPONENTS Core Gui Qml Quick QuickControls2 ShaderTools Test)
qt_standard_project_setup(REQUIRES 6.12)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SESSION_SOURCES
    src/session/gallerymodel.cpp
    src/session/gallerymodel.h
    src/session/mediabackend.h
    src/session/viewersession.cpp
    src/session/viewersession.h
)

qt_add_executable(VetroLookQtShell
    src/main.cpp
    src/smoke.cpp
    src/smoke.h
    src/demo/demobackend.cpp
    src/demo/demobackend.h
)
target_include_directories(VetroLookQtShell PRIVATE src src/session src/demo)
# A console program: the smoke test reports on stdout.
set_target_properties(VetroLookQtShell PROPERTIES WIN32_EXECUTABLE FALSE)
target_link_libraries(VetroLookQtShell PRIVATE
    Qt6::Quick Qt6::QuickControls2 Qt6::Test)

set(QML_FILES
    FrostBackdrop GlassPanel Icon IconButton LabelButton LibraryView Main
    PhotoViewer ResizeHandles RoundedImage Theme WindowActions)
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
    SOURCES ${SESSION_SOURCES} src/frameview.cpp src/frameview.h
)
target_include_directories(VetroLookQtShell PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

qt_add_shaders(VetroLookQtShell shell_shaders
    PREFIX "/shaders"
    FILES shaders/glass.frag shaders/rounded.frag
)

include(CTest)
if(BUILD_TESTING)
    qt_add_executable(tst_session tests/tst_session.cpp ${SESSION_SOURCES})
    set_target_properties(tst_session PROPERTIES WIN32_EXECUTABLE FALSE)
    target_include_directories(tst_session PRIVATE src/session)
    target_link_libraries(tst_session PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test)
    add_test(NAME session-contract COMMAND tst_session)
    set_tests_properties(session-contract PROPERTIES TIMEOUT 60)

    add_test(NAME shell-smoke COMMAND VetroLookQtShell --smoke)
    set_tests_properties(shell-smoke PROPERTIES TIMEOUT 180)

    # Without a console Qt on Windows logs to the debugger; keep it in ctest.
    set_tests_properties(session-contract shell-smoke PROPERTIES
        ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")

    if(WIN32)
        # Let ctest find the Qt DLLs of the SDK this tree was configured with.
        set_tests_properties(session-contract shell-smoke PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
endif()
