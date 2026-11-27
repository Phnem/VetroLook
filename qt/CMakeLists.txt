# Standalone Qt Quick shell for Vetro Look. Nothing here depends on the root
# project; configure this directory directly.
cmake_minimum_required(VERSION 3.25)
project(VetroLookQtShell VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core Gui Qml Test)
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

include(CTest)
if(BUILD_TESTING)
    qt_add_executable(tst_session tests/tst_session.cpp ${SESSION_SOURCES})
    set_target_properties(tst_session PROPERTIES WIN32_EXECUTABLE FALSE)
    target_include_directories(tst_session PRIVATE src/session)
    target_link_libraries(tst_session PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test)
    add_test(NAME session-contract COMMAND tst_session)
    set_tests_properties(session-contract PROPERTIES TIMEOUT 60)
    # Without a console Qt on Windows logs to the debugger; keep it in ctest.
    set_tests_properties(session-contract PROPERTIES ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    if(WIN32)
        # Let ctest find the Qt DLLs of the SDK this tree was configured with.
        set_tests_properties(session-contract PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
endif()
