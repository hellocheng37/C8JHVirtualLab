cmake_minimum_required(VERSION 3.24)
project(C8JHVirtualLab VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(c8jh_core
    src/core/logic.cpp
    src/core/microcode.cpp
    src/core/machine.cpp
    src/core/experiments.cpp
)
target_include_directories(c8jh_core PUBLIC src)
include(CTest)
if(BUILD_TESTING)
    add_executable(c8jh_tests tests/core_tests.cpp)
    target_link_libraries(c8jh_tests PRIVATE c8jh_core)
    add_test(NAME c8jh_core_regression COMMAND c8jh_tests)
endif()

option(C8JH_BUILD_GUI "Build the Qt desktop application" ON)
if(C8JH_BUILD_GUI)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Concurrent)
    qt_standard_project_setup()
    qt_add_executable(C8JHVirtualLab WIN32 MACOSX_BUNDLE
        src/ui/main.cpp
        src/ui/board.cpp
        src/ui/panel_art.cpp
        src/ui/probes.cpp
        src/ui/instruments.cpp
        src/ui/workbench.cpp
        src/ui/guide_view.cpp
        src/ui/help_window.cpp
        src/ui/toolbar_ui.cpp
    )
    target_link_libraries(C8JHVirtualLab PRIVATE c8jh_core Qt6::Widgets Qt6::Concurrent)
    set(help_dir "${CMAKE_CURRENT_SOURCE_DIR}/assets/help")
    file(GLOB help_pdfs CONFIGURE_DEPENDS "${help_dir}/*.pdf")
    qt_add_resources(C8JHVirtualLab "help_library"
        PREFIX "/help" BASE "${help_dir}"
        FILES "${help_dir}/library.json" "${help_dir}/guide.html" ${help_pdfs})
    if(WIN32)
        target_sources(C8JHVirtualLab PRIVATE assets/windows/App.rc)
        target_link_libraries(C8JHVirtualLab PRIVATE windowsapp)
    elseif(APPLE)
        target_link_libraries(C8JHVirtualLab PRIVATE "-framework CoreGraphics")
    else()
        find_package(Qt6 6.5 REQUIRED COMPONENTS Pdf)
        target_link_libraries(C8JHVirtualLab PRIVATE Qt6::Pdf)
    endif()
    if(APPLE)
        set(manual references/manuals/C8JH_Experiment_Manual.pdf)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/App.icns")
            target_sources(C8JHVirtualLab PRIVATE assets/App.icns)
            set_source_files_properties(assets/App.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
            set_target_properties(C8JHVirtualLab PROPERTIES MACOSX_BUNDLE_ICON_FILE App.icns)
        endif()
        target_sources(C8JHVirtualLab PRIVATE "${manual}")
        set_source_files_properties("${manual}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    endif()
    set_target_properties(C8JHVirtualLab PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.c8jh.virtuallab"
        MACOSX_BUNDLE_BUNDLE_NAME "C8JH Virtual Lab"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    )
    install(TARGETS C8JHVirtualLab BUNDLE DESTINATION . RUNTIME DESTINATION .)
endif()
