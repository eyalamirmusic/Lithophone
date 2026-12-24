#pragma once

#include "Types.h"

#include <string_view>

// Each add returns the index of what it added.
namespace Litho::Kit
{
using EACPModels::findNode;

// A material and the images it reads; an image without pixels is not used.
struct MaterialSet
{
    Material material;
    ImageData albedo;
    ImageData normal;
    ImageData packed;
    ImageData emissive;
};

int addImage(Model& model, ImageData image);

// Repeats both ways, linear, with mipmaps, unless a sampler is given.
int addTexture(Model& model, int imageIndex, int samplerIndex = -1);
int addMaterial(Model& model, const Material& material);
int addMaterial(Model& model, MaterialSet set);

// Flat colour, linear.
int addMaterial(Model& model,
                const std::string& name,
                const Vec3& colour,
                float roughness,
                float metallic = 0.f);

// Texture indices; -1 leaves a slot alone. The packed one fills both the
// occlusion and the metallic-roughness slot.
void setTextures(Material& material, int albedo, int normal = -1, int packed = -1);

// Repeats all five basic textures this much more often than uv0 does.
void setTextureScale(Material& material, float scale);

int addMesh(Model& model, const std::string& name, Primitive primitive);
int addMesh(Model& model, const std::string& name, Vector<Primitive> primitives);

// Joins the parent's children; without a parent, the default scene's roots
// when there is a default scene.
int addNode(Model& model,
            const std::string& name,
            const TRS& local = {},
            int parent = -1,
            int meshIndex = -1);

// The mesh and its node, both called `name`.
int addObject(Model& model,
              const std::string& name,
              Primitive primitive,
              int materialIndex,
              const TRS& local = {},
              int parent = -1);

struct Appended
{
    // Add these to part's indices to find the same things in the whole.
    int nodes = 0;
    int meshes = 0;
    int materials = 0;
    int textures = 0;
    int images = 0;
    int skins = 0;
    int lights = 0;
    int cameras = 0;
};

// Copies everything in part but its scenes, its parentless nodes going under
// parentNode, or staying roots for -1.
Appended appendModel(Model& into, const Model& part, int parentNode = -1);

Vector<int> findNodesWithPrefix(const Model& model, std::string_view prefix);

// The first with this name, or -1.
int findMaterial(const Model& model, std::string_view name);
} // namespace Litho::Kit
