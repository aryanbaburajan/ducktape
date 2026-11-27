
if(WIN32)
    add_subdirectory("${PROJECT_SOURCE_DIR}/lib/assimp")
endif()

add_subdirectory("${PROJECT_SOURCE_DIR}/lib/fmt")
add_subdirectory("${PROJECT_SOURCE_DIR}/lib/glad")

if(WIN32)
add_subdirectory("${PROJECT_SOURCE_DIR}/lib/glfw")
endif(WIN32)

set(DT_IMGUI_UPSTREAM_COMMIT "5c7c293a66d7a659d4e6a1abdf18291ce004c07e")
set(DT_IMGUI_UPSTREAM_PARENT "${CMAKE_BINARY_DIR}/imgui-upstream-${DT_IMGUI_UPSTREAM_COMMIT}")
set(DT_IMGUI_UPSTREAM_PARENT "${DT_IMGUI_UPSTREAM_PARENT}" PARENT_SCOPE)
set(DT_IMGUI_SOURCE "${DT_IMGUI_UPSTREAM_PARENT}/imgui")
if(NOT EXISTS "${DT_IMGUI_SOURCE}/.ducktape-export-complete")
    find_package(Git REQUIRED)
    file(MAKE_DIRECTORY "${DT_IMGUI_SOURCE}")
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}/lib/imgui" cat-file -e "${DT_IMGUI_UPSTREAM_COMMIT}^{commit}"
        RESULT_VARIABLE imgui_commit_found ERROR_QUIET)
    if(NOT imgui_commit_found EQUAL 0)
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}/lib/imgui" fetch https://github.com/ocornut/imgui.git "${DT_IMGUI_UPSTREAM_COMMIT}"
            RESULT_VARIABLE imgui_fetch_result ERROR_VARIABLE imgui_fetch_error)
        if(NOT imgui_fetch_result EQUAL 0)
            message(FATAL_ERROR "Cannot fetch pinned upstream ImGui commit: ${imgui_fetch_error}")
        endif()
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}/lib/imgui" archive --format=tar "${DT_IMGUI_UPSTREAM_COMMIT}"
        OUTPUT_FILE "${DT_IMGUI_UPSTREAM_PARENT}/upstream.tar" RESULT_VARIABLE imgui_archive_result ERROR_VARIABLE imgui_archive_error)
    if(NOT imgui_archive_result EQUAL 0)
        message(FATAL_ERROR "Cannot export pinned upstream ImGui docking commit: ${imgui_archive_error}")
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${DT_IMGUI_UPSTREAM_PARENT}/upstream.tar"
        WORKING_DIRECTORY "${DT_IMGUI_SOURCE}" RESULT_VARIABLE imgui_extract_result ERROR_VARIABLE imgui_extract_error)
    if(NOT imgui_extract_result EQUAL 0)
        message(FATAL_ERROR "Cannot extract upstream ImGui docking snapshot: ${imgui_extract_error}")
    endif()
    file(WRITE "${DT_IMGUI_SOURCE}/.ducktape-export-complete" "${DT_IMGUI_UPSTREAM_COMMIT}\n")
endif()
message(STATUS "Using official ImGui docking ${DT_IMGUI_UPSTREAM_COMMIT}")

add_library(imgui
    "${DT_IMGUI_SOURCE}/imgui.cpp"
    "${DT_IMGUI_SOURCE}/imgui_demo.cpp"
    "${DT_IMGUI_SOURCE}/imgui_draw.cpp"
    "${DT_IMGUI_SOURCE}/imgui_tables.cpp"
    "${DT_IMGUI_SOURCE}/imgui_widgets.cpp"
    "${DT_IMGUI_SOURCE}/backends/imgui_impl_glfw.cpp"
    "${DT_IMGUI_SOURCE}/backends/imgui_impl_opengl3.cpp"
    "${DT_IMGUI_SOURCE}/misc/cpp/imgui_stdlib.cpp"
    "${PROJECT_SOURCE_DIR}/lib/imguizmo/GraphEditor.cpp"
    "${PROJECT_SOURCE_DIR}/lib/imguizmo/ImCurveEdit.cpp"
    "${PROJECT_SOURCE_DIR}/lib/imguizmo/ImGradient.cpp"
    "${PROJECT_SOURCE_DIR}/lib/imguizmo/ImGuizmo.cpp"
    "${PROJECT_SOURCE_DIR}/lib/imguizmo/ImSequencer.cpp"
)

target_include_directories(imgui BEFORE PUBLIC "${DT_IMGUI_SOURCE}")
target_include_directories(imgui BEFORE PUBLIC "${DT_IMGUI_UPSTREAM_PARENT}")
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
