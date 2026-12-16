cmake_minimum_required(VERSION 3.20)
project(CGHW2 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)
find_package(OpenGL REQUIRED)

set(HW2_SOURCES main.cpp scene.cpp experiment.cpp)
add_executable(CGHW2
    ${HW2_SOURCES}
    third_party/glfw/deps/glad_gl.c
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_glfw.cpp
    third_party/imgui/backends/imgui_impl_opengl3.cpp
)
target_include_directories(CGHW2 SYSTEM PRIVATE
    include third_party/glfw/deps third_party/imgui third_party/imgui/backends
)
target_compile_definitions(CGHW2 PRIVATE GLFW_INCLUDE_NONE NOMINMAX)
target_link_libraries(CGHW2 PRIVATE glfw OpenGL::GL)
if(MSVC)
    target_compile_options(CGHW2 PRIVATE /utf-8)
    set_source_files_properties(${HW2_SOURCES} PROPERTIES COMPILE_OPTIONS /W4)
endif()
set_target_properties(CGHW2 PROPERTIES RUNTIME_OUTPUT_DIRECTORY bin)

enable_testing()
add_test(NAME shading_and_geometry COMMAND CGHW2 --self-check)
