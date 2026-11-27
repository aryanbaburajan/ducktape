# MIT License

# Copyright (c) 2021 - 2026 Aryan Baburajan

# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:

# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.

# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

cmake_minimum_required(VERSION 3.16)

file(GLOB_RECURSE dt_source_list CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/engine/*.cpp")
add_library(Ducktape ${dt_source_list})
set_target_properties(Ducktape PROPERTIES prefix "")
target_compile_features(Ducktape PUBLIC cxx_std_17)
target_include_directories(Ducktape PUBLIC
    "${PROJECT_SOURCE_DIR}/engine" "${PROJECT_SOURCE_DIR}/editor"
    "${PROJECT_SOURCE_DIR}/lib" "${PROJECT_SOURCE_DIR}/lib/glm"
    "${PROJECT_SOURCE_DIR}/lib/glfw/include" "${PROJECT_SOURCE_DIR}/lib/glad/include"
    "${PROJECT_SOURCE_DIR}/lib/json/include" "${PROJECT_SOURCE_DIR}/lib/fmt/include"
    "${PROJECT_SOURCE_DIR}/lib/entt/single_include" "${PROJECT_SOURCE_DIR}/lib/tracy/public")
target_include_directories(Ducktape BEFORE PUBLIC "${DT_IMGUI_UPSTREAM_PARENT}")
target_link_libraries(Ducktape PUBLIC assimp::assimp fmt glfw glad imgui OpenGL::GL Tracy::TracyClient ${CMAKE_DL_LIBS})
if(WIN32)
    target_link_libraries(Ducktape PRIVATE shell32)
endif()
target_precompile_headers(Ducktape PUBLIC "${PROJECT_SOURCE_DIR}/engine/dtpch.h")
