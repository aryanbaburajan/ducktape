#pragma once
#include "core/asset.h"
#include "renderer/model.h"

namespace dt {
class camera_component;
class context_t;
class model_renderer_component {
  public:
    bool set_model(const std::string &path);
    const std::string &model_path() const { return path; }
    const model_t *get_model() const { return model.get(); }
  private:
    std::string path;
    std::shared_ptr<model_t> model;
    friend class model_renderer_system_t;
};
class model_renderer_system_t {
  public:
    void render(context_t *ctx, float dt, const camera_component *camera);
    void inspector(context_t *ctx, float dt, entt::entity entity);
};
}
