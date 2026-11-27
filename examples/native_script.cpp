#include "core/native_script.h"
#include "scene/scene_manager.h"
#include "components/tag.h"
#include "components/transform.h"
#include <glm/gtc/quaternion.hpp>

DT_SCRIPT_EXPORT void ducktape_script_tick(dt::context_t *ctx, float delta) {
    auto &scene = ctx->scene_manager->scene;
    for (auto [entity, tag, transform] : scene.view<dt::tag_component, dt::transform_component>().each()) {
        if (tag.name == "Scripted object")
            transform.rotation = glm::normalize(glm::angleAxis(delta, glm::vec3(0, 1, 0)) * transform.rotation);
    }
}
