#include "renderer/model.h"
#include "core/log.h"
#include "utils/stb_image.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

namespace dt {
namespace {
glm::mat4 matrix(const aiMatrix4x4 &m) {
    glm::mat4 result;
    result[0] = {m.a1, m.b1, m.c1, m.d1};
    result[1] = {m.a2, m.b2, m.c2, m.d2};
    result[2] = {m.a3, m.b3, m.c3, m.d3};
    result[3] = {m.a4, m.b4, m.c4, m.d4};
    return result;
}
std::shared_ptr<texture_t> embedded_texture(const aiTexture *image) {
    if (image->mHeight == 0) {
        int width, height, channels;
        stbi_set_flip_vertically_on_load(true);
        auto *data = stbi_load_from_memory(reinterpret_cast<const stbi_uc *>(image->pcData), static_cast<int>(image->mWidth), &width, &height, &channels, 0);
        if (!data) return nullptr;
        auto texture = std::make_shared<texture_t>(data, width, height, channels);
        stbi_image_free(data);
        return texture;
    }
    std::vector<unsigned char> pixels(image->mWidth * image->mHeight * 4);
    for (unsigned y = 0; y < image->mHeight; ++y)
        for (unsigned x = 0; x < image->mWidth; ++x) {
            const auto &pixel = image->pcData[(image->mHeight - 1 - y) * image->mWidth + x];
            auto i = (y * image->mWidth + x) * 4;
            pixels[i] = pixel.r; pixels[i + 1] = pixel.g; pixels[i + 2] = pixel.b; pixels[i + 3] = pixel.a;
        }
    return std::make_shared<texture_t>(pixels.data(), image->mWidth, image->mHeight, 4);
}
}
std::shared_ptr<model_t> model_t::load(const std::filesystem::path &path) {
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(path.string(), aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices | aiProcess_SortByPType);
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        ERROR("failed to import model {}: {}", path.string(), importer.GetErrorString());
        return nullptr;
    }
    auto model = std::make_shared<model_t>();
    unsigned char white[] = {255, 255, 255, 255};
    auto fallback = std::make_shared<texture_t>(white, 1, 1, 4);
    std::vector<std::shared_ptr<material_t>> materials;
    for (unsigned i = 0; i < scene->mNumMaterials; ++i) {
        auto material = material_t::load({});
        aiColor4D color(1.f, 1.f, 1.f, 1.f);
        if (scene->mMaterials[i]->Get(AI_MATKEY_BASE_COLOR, color) != AI_SUCCESS)
            scene->mMaterials[i]->Get(AI_MATKEY_COLOR_DIFFUSE, color);
        material->uniforms["color"] = glm::vec3(color.r, color.g, color.b);
        material->uniforms["opacity"] = color.a;
        material->diffuse_texture = fallback;
        aiString texture_path;
        if (scene->mMaterials[i]->GetTexture(aiTextureType_BASE_COLOR, 0, &texture_path) == AI_SUCCESS ||
            scene->mMaterials[i]->GetTexture(aiTextureType_DIFFUSE, 0, &texture_path) == AI_SUCCESS) {
            std::shared_ptr<texture_t> texture;
            if (const auto *embedded = scene->GetEmbeddedTexture(texture_path.C_Str()))
                texture = embedded_texture(embedded);
            else {
                std::string name = texture_path.C_Str();
                std::replace(name.begin(), name.end(), '\\', '/');
                auto resolved = path.parent_path() / name;
                if (std::filesystem::is_regular_file(resolved)) texture = texture_t::load(resolved);
            }
            if (texture) material->diffuse_texture = texture;
            else {
                model->has_missing_textures = true;
                ERROR("failed to load model texture {} in {}", texture_path.C_Str(), path.string());
            }
        }
        materials.push_back(material);
    }
    std::vector<std::shared_ptr<mesh_t>> meshes(scene->mNumMeshes);
    for (unsigned i = 0; i < scene->mNumMeshes; ++i) {
        const aiMesh *mesh = scene->mMeshes[i];
        std::vector<vertex> vertices(mesh->mNumVertices);
        std::vector<unsigned> indices;
        for (unsigned j = 0; j < mesh->mNumVertices; ++j) {
            auto &v = vertices[j];
            v.position = {mesh->mVertices[j].x, mesh->mVertices[j].y, mesh->mVertices[j].z};
            if (mesh->HasNormals()) v.normal = {mesh->mNormals[j].x, mesh->mNormals[j].y, mesh->mNormals[j].z};
            if (mesh->HasTextureCoords(0)) v.tex_coords = {mesh->mTextureCoords[0][j].x, mesh->mTextureCoords[0][j].y};
        }
        for (unsigned j = 0; j < mesh->mNumFaces; ++j)
            if (mesh->mFaces[j].mNumIndices == 3)
                for (unsigned k = 0; k < 3; ++k) indices.push_back(mesh->mFaces[j].mIndices[k]);
        if (!vertices.empty() && !indices.empty()) meshes[i] = std::make_shared<mesh_t>(std::move(vertices), std::move(indices));
    }
    std::function<void(const aiNode *, glm::mat4)> visit = [&](const aiNode *node, glm::mat4 parent) {
        auto transform = parent * matrix(node->mTransformation);
        for (unsigned i = 0; i < node->mNumMeshes; ++i) {
            unsigned index = node->mMeshes[i];
            unsigned mat = scene->mMeshes[index]->mMaterialIndex;
            if (meshes[index] && mat < materials.size()) model->parts.push_back({meshes[index], transform, materials[mat]});
        }
        for (unsigned i = 0; i < node->mNumChildren; ++i) visit(node->mChildren[i], transform);
    };
    visit(scene->mRootNode, glm::mat4(1.f));
    if (model->parts.empty()) { ERROR("model has no triangle meshes: {}", path.string()); return nullptr; }
    return model;
}
}
