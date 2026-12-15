cmake_minimum_required(VERSION 3.20)
project(implot_polar VERSION 0.3.0 LANGUAGES CXX)

# Demo is built only when this project is configured standalone. When you
# include implot_polar from another project (add_subdirectory / FetchContent),
# your own executable links implot_polar::implot_polar and the demo stays off.
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(IMPLOT_POLAR_BUILD_DEMO_DEFAULT ON)
else()
    set(IMPLOT_POLAR_BUILD_DEMO_DEFAULT OFF)
endif()
option(IMPLOT_POLAR_BUILD_DEMO "Build the GLFW/OpenGL demo" ${IMPLOT_POLAR_BUILD_DEMO_DEFAULT})

# Dependency versions. These are the tested combination (ImGui v1.90.4 +
# ImPlot v0.16). If the including project already provides `imgui` and
# `implot` targets, those are reused and nothing is fetched.
set(IMPLOT_POLAR_IMGUI_TAG  "v1.90.4" CACHE STRING "Dear ImGui git tag (only used if no `imgui` target exists)")
set(IMPLOT_POLAR_IMPLOT_TAG "v0.16"   CACHE STRING "ImPlot git tag (only used if no `implot` target exists)")
set(IMPLOT_POLAR_GLFW_TAG   "3.4"     CACHE STRING "GLFW git tag (demo only)")

include(FetchContent)
include(GNUInstallDirs)

# --- Dear ImGui ---------------------------------------------------------------
# If the parent project already fetched/defined imgui, reuse it.
if(NOT TARGET imgui)
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        ${IMPLOT_POLAR_IMGUI_TAG}
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(imgui)

    add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    )
    target_include_directories(imgui PUBLIC
        $<BUILD_INTERFACE:${imgui_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_compile_features(imgui PUBLIC cxx_std_17)
endif()

# --- ImPlot -------------------------------------------------------------------
if(NOT TARGET implot)
    FetchContent_Declare(
        implot
        GIT_REPOSITORY https://github.com/epezent/implot.git
        GIT_TAG        ${IMPLOT_POLAR_IMPLOT_TAG}
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(implot)

    add_library(implot STATIC
        ${implot_SOURCE_DIR}/implot.cpp
        ${implot_SOURCE_DIR}/implot_items.cpp
        ${implot_SOURCE_DIR}/implot_demo.cpp
    )
    target_include_directories(implot PUBLIC
        $<BUILD_INTERFACE:${implot_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_link_libraries(implot PUBLIC imgui)
endif()

# --- implot_polar --------------------------------------------------------------
add_library(implot_polar STATIC src/implot_polar.cpp)
add_library(implot_polar::implot_polar ALIAS implot_polar)
target_include_directories(implot_polar PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(implot_polar PUBLIC implot)
target_compile_features(implot_polar PUBLIC cxx_std_17)

# --- Install rules -------------------------------------------------------------
# Primary consumption is via FetchContent/add_subdirectory from GitHub (see
# README). These rules additionally allow `cmake --install` when configuring
# this repo standalone (then imgui/implot are our own targets and get
# exported alongside).
if(PROJECT_IS_TOP_LEVEL)
    install(TARGETS implot_polar imgui implot EXPORT implot_polarTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(EXPORT implot_polarTargets
        FILE implot_polarTargets.cmake
        NAMESPACE implot_polar::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/implot_polar
    )
endif()

# --- Demo ----------------------------------------------------------------------
if(IMPLOT_POLAR_BUILD_DEMO)
    if(NOT DEFINED imgui_SOURCE_DIR)
        message(FATAL_ERROR "IMPLOT_POLAR_BUILD_DEMO needs imgui sources (imgui_SOURCE_DIR); "
                            "either let implot_polar fetch imgui, or turn the demo off when "
                            "reusing a parent project's imgui target.")
    endif()
    find_package(OpenGL REQUIRED)

    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
    if(NOT TARGET glfw)
        FetchContent_Declare(
            glfw
            GIT_REPOSITORY https://github.com/glfw/glfw.git
            GIT_TAG        ${IMPLOT_POLAR_GLFW_TAG}
            GIT_SHALLOW    TRUE
        )
        FetchContent_MakeAvailable(glfw)
    endif()

    add_executable(polar_demo
        examples/polar_demo/main.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(polar_demo PRIVATE ${imgui_SOURCE_DIR}/backends)
    target_link_libraries(polar_demo PRIVATE implot_polar glfw OpenGL::GL ${CMAKE_DL_LIBS})
endif()
