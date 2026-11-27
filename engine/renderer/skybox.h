#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace dt {
class camera_component;
class shader_t;

// Owns a small cache of cubemaps; configuration belongs to each camera.
class skybox_renderer {
  public:
    skybox_renderer();
    ~skybox_renderer();
    skybox_renderer(const skybox_renderer &) = delete;
    skybox_renderer &operator=(const skybox_renderer &) = delete;
    bool draw(camera_component &camera);

  private:
    struct cached_cubemap {
        std::array<std::string, 6> paths;
        std::array<std::filesystem::file_time_type, 6> modified;
        unsigned int texture = 0;
        unsigned long long last_used = 0;
        std::string error;
    };
    std::vector<cached_cubemap> cache;
    std::unique_ptr<shader_t> shader;
    unsigned int vao = 0;
    unsigned long long usage = 0;
};
}
