#include "renderer/skybox.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <glm/gtc/type_ptr.hpp>
#include "components/camera.h"
#include "renderer/shader.h"
#include "utils/stb_image.h"

namespace dt {
namespace {
constexpr const char *vertex_shader = R"(#version 440 core
out vec2 ndc;
void main() {
    const vec2 vertices[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    ndc = vertices[gl_VertexID];
    gl_Position = vec4(ndc, 1.0, 1.0);
})";
constexpr const char *fragment_shader = R"(#version 440 core
in vec2 ndc;
out vec4 color;
uniform samplerCube cubemap;
uniform mat4 inverse_projection;
uniform mat4 inverse_view;
uniform bool orthographic;
void main() {
    vec4 point = inverse_projection * vec4(ndc, 1.0, 1.0);
    vec3 view_direction = point.xyz / point.w;
    if (orthographic) view_direction = vec3(0.0, 0.0, 1.0);
    vec3 world_direction = mat3(inverse_view) * view_direction;
    color = texture(cubemap, normalize(world_direction));
})";
const char *face_names[] = {"Right (+X)", "Left (-X)", "Top (+Y)", "Bottom (-Y)", "Front (+Z)", "Back (-Z)"};
}

skybox_renderer::skybox_renderer() = default;

skybox_renderer::~skybox_renderer() {
    for (auto &entry : cache) if (entry.texture) glDeleteTextures(1, &entry.texture);
    if (vao) glDeleteVertexArrays(1, &vao);
}

bool skybox_renderer::draw(camera_component &camera) {
    if (!camera.skybox_enabled) { camera.skybox_error.clear(); return false; }
    std::array<std::filesystem::path, 6> paths;
    std::array<std::filesystem::file_time_type, 6> modified;
    for (size_t i = 0; i < paths.size(); ++i) {
        if (camera.skybox_faces[i].empty()) {
            camera.skybox_error = "Skybox requires all six faces.";
            return false;
        }
        const std::filesystem::path relative(camera.skybox_faces[i]);
        auto normalized = relative.lexically_normal();
        if (relative.is_absolute() || (!normalized.empty() && *normalized.begin() == "..")) {
            camera.skybox_error = std::string(face_names[i]) + ": path must be relative to assets.";
            return false;
        }
        paths[i] = std::filesystem::current_path() / "assets" / normalized;
        std::error_code ec;
        if (!std::filesystem::is_regular_file(paths[i], ec)) {
            camera.skybox_error = std::string(face_names[i]) + ": file not found or unreadable.";
            return false;
        }
        modified[i] = std::filesystem::last_write_time(paths[i], ec);
        if (ec) {
            camera.skybox_error = std::string(face_names[i]) + ": " + ec.message();
            return false;
        }
    }
    auto it = std::find_if(cache.begin(), cache.end(), [&](const cached_cubemap &entry) { return entry.paths == camera.skybox_faces; });
    if (it != cache.end() && it->modified != modified) {
        if (it->texture) glDeleteTextures(1, &it->texture);
        it = cache.erase(it);
    }
    if (it != cache.end() && !it->texture) {
        it->last_used = ++usage;
        camera.skybox_error = it->error;
        return false;
    }
    if (it == cache.end()) {
        std::array<unsigned char *, 6> pixels{};
        int face_width = 0, face_height = 0;
        bool success = true;
        stbi_set_flip_vertically_on_load(false);
        for (size_t i = 0; i < paths.size(); ++i) {
            int width = 0, height = 0, channels = 0;
            pixels[i] = stbi_load(paths[i].string().c_str(), &width, &height, &channels, 4);
            if (!pixels[i]) {
                camera.skybox_error = std::string(face_names[i]) + ": could not decode image.";
                success = false; break;
            }
            if (i == 0) { face_width = width; face_height = height; }
            if (width <= 0 || width != height || width != face_width || height != face_height) {
                camera.skybox_error = "Skybox faces must be square and have matching dimensions.";
                success = false; break;
            }
        }
        stbi_set_flip_vertically_on_load(true);
        unsigned int texture = 0;
        GLint max_size = 0;
        glGetIntegerv(GL_MAX_CUBE_MAP_TEXTURE_SIZE, &max_size);
        if (success && face_width > max_size) {
            camera.skybox_error = "Skybox faces exceed the maximum supported texture size.";
            success = false;
        }
        if (success) {
            GLint previous_texture = 0, previous_alignment = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP, &previous_texture);
            glGetIntegerv(GL_UNPACK_ALIGNMENT, &previous_alignment);
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_CUBE_MAP, texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            for (size_t i = 0; i < pixels.size(); ++i)
                glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(i), 0, GL_RGBA8, face_width, face_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels[i]);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT, previous_alignment);
            glBindTexture(GL_TEXTURE_CUBE_MAP, previous_texture);
        }
        for (auto *data : pixels) stbi_image_free(data);
        if (cache.size() >= 8) {
            auto oldest = std::min_element(cache.begin(), cache.end(), [](const auto &a, const auto &b) { return a.last_used < b.last_used; });
            if (oldest->texture) glDeleteTextures(1, &oldest->texture);
            cache.erase(oldest);
        }
        cache.push_back({camera.skybox_faces, modified, texture, ++usage, success ? "" : camera.skybox_error});
        if (!success) return false;
        it = std::prev(cache.end());
    }
    it->last_used = ++usage;
    if (!shader) {
        shader = std::make_unique<shader_t>(std::unordered_map<GLenum, std::string>{{GL_VERTEX_SHADER, vertex_shader}, {GL_FRAGMENT_SHADER, fragment_shader}});
        if (!shader->compilation_status) { shader.reset(); camera.skybox_error = "Skybox shader failed to compile."; return false; }
    }
    if (!vao) glGenVertexArrays(1, &vao);
    GLint old_program = 0, old_vao = 0, old_active = 0, old_cubemap = 0;
    GLboolean old_depth_mask = GL_TRUE;
    glGetIntegerv(GL_CURRENT_PROGRAM, &old_program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old_vao);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &old_active);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &old_depth_mask);
    const GLboolean depth = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP, &old_cubemap);
    glBindTexture(GL_TEXTURE_CUBE_MAP, it->texture);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDepthMask(GL_FALSE);
    shader->use();
    shader->set_int("cubemap", 0);
    shader->set_mat4("inverse_projection", glm::inverse(camera.projection));
    shader->set_mat4("inverse_view", glm::inverse(camera.view));
    shader->set_bool("orthographic", camera.is_orthographic);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(old_vao);
    glUseProgram(old_program);
    glDepthMask(old_depth_mask);
    if (depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    glBindTexture(GL_TEXTURE_CUBE_MAP, old_cubemap);
    glActiveTexture(old_active);
    camera.skybox_error.clear();
    return true;
}
}
