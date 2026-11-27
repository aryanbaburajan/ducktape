
if(WIN32)
    add_subdirectory("${PROJECT_SOURCE_DIR}/lib/assimp")
endif()

add_subdirectory("${PROJECT_SOURCE_DIR}/lib/fmt")
add_subdirectory("${PROJECT_SOURCE_DIR}/lib/glad")

if(WIN32)
add_subdirectory("${PROJECT_SOURCE_DIR}/lib/glfw")
endif(WIN32)

# Use the checked-out upstream release directly, including docking support.
set(DT_IMGUI_SOURCE "${PROJECT_SOURCE_DIR}/lib/imgui")
set(DT_IMGUIZMO_SOURCE "${PROJECT_SOURCE_DIR}/lib/imguizmo/src")

add_library(imgui
    "${DT_IMGUI_SOURCE}/imgui.cpp"
    "${DT_IMGUI_SOURCE}/imgui_demo.cpp"
    "${DT_IMGUI_SOURCE}/imgui_draw.cpp"
    "${DT_IMGUI_SOURCE}/imgui_tables.cpp"
    "${DT_IMGUI_SOURCE}/imgui_widgets.cpp"
    "${DT_IMGUI_SOURCE}/backends/imgui_impl_glfw.cpp"
    "${DT_IMGUI_SOURCE}/backends/imgui_impl_opengl3.cpp"
    "${DT_IMGUI_SOURCE}/misc/cpp/imgui_stdlib.cpp"
    "${DT_IMGUIZMO_SOURCE}/GraphEditor.cpp"
    "${DT_IMGUIZMO_SOURCE}/ImCurveEdit.cpp"
    "${DT_IMGUIZMO_SOURCE}/ImGradient.cpp"
    "${DT_IMGUIZMO_SOURCE}/ImGuizmo.cpp"
    "${DT_IMGUIZMO_SOURCE}/ImSequencer.cpp"
)

target_include_directories(imgui BEFORE PUBLIC "${DT_IMGUI_SOURCE}")
target_include_directories(imgui PUBLIC "${PROJECT_SOURCE_DIR}/lib" "${DT_IMGUIZMO_SOURCE}")
target_compile_definitions(imgui PUBLIC DT_IMGUI_UPSTREAM)
target_link_libraries(imgui PUBLIC glfw)

option(TRACY_ENABLE "" ON)
option(TRACY_ON_DEMAND "" ON)
set(LEGACY ON)

add_subdirectory("${PROJECT_SOURCE_DIR}/lib/tracy")
if(DT_BUILD_PROFILER)
    find_package(TBB REQUIRED COMPONENTS tbb)
    add_subdirectory("${PROJECT_SOURCE_DIR}/lib/tracy/profiler")
    target_link_libraries(tracy-profiler PRIVATE tbb)
endif()
