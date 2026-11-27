cmake_minimum_required(VERSION 3.25)
project(VetroLookQtPrototype VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Quick QuickControls2 ShaderTools Test)
qt_standard_project_setup(REQUIRES 6.12)

qt_add_executable(VetroLookQtPrototype main.cpp previewmodel.cpp previewmodel.h)
target_compile_features(VetroLookQtPrototype PRIVATE cxx_std_20)
target_link_libraries(VetroLookQtPrototype PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Test)

foreach(qml_file Main Gallery PhotoViewer FrostBackdrop GlassPanel Icon IconButton WindowActions)
    set_source_files_properties(qml/${qml_file}.qml PROPERTIES QT_RESOURCE_ALIAS ${qml_file}.qml)
endforeach()
qt_add_qml_module(VetroLookQtPrototype
    URI VetroLook.Preview
    QML_FILES
        qml/Main.qml qml/Gallery.qml qml/PhotoViewer.qml
        qml/FrostBackdrop.qml qml/GlassPanel.qml qml/Icon.qml
        qml/IconButton.qml qml/WindowActions.qml
)
qt_add_shaders(VetroLookQtPrototype frost_shaders
    PREFIX "/"
    FILES shaders/glass.frag
)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME shell-smoke COMMAND VetroLookQtPrototype --smoke)
    set_tests_properties(shell-smoke PROPERTIES TIMEOUT 30)
endif()
