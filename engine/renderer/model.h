#pragma once

#include "renderer/mesh.h"

namespace dt {
struct model_part {
    std::shared_ptr<mesh_t> mesh;
    glm::mat4 transform{1.f};
    std::shared_ptr<material_t> material;
};

class model_t {
  public:
    std::vector<model_part> parts;
    bool has_missing_textures = false;
    static std::shared_ptr<model_t> load(const std::filesystem::path &path);
};
}
