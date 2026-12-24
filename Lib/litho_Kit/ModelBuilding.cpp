#include "ModelBuilding.h"

namespace Litho::Kit
{
namespace
{
template <typename Item>
int addTo(Vector<Item>& items, Item item)
{
    items.add(std::move(item));
    return items.size() - 1;
}

void shift(int& index, int offset)
{
    if (index >= 0)
        index += offset;
}

template <typename Visit>
void visitSlots(Material& material, Visit&& visit)
{
    visit(material.baseColourTexture);
    visit(material.metallicRoughnessTexture);
    visit(material.normalTexture);
    visit(material.occlusionTexture);
    visit(material.emissiveTexture);
}

template <typename Visit>
void visitLayerSlots(Material& material, Visit&& visit)
{
    if (material.specular)
    {
        visit(material.specular->texture);
        visit(material.specular->colourTexture);
    }

    if (material.clearcoat)
    {
        visit(material.clearcoat->texture);
        visit(material.clearcoat->roughnessTexture);
        visit(material.clearcoat->normalTexture);
    }

    if (material.transmission)
        visit(material.transmission->texture);

    if (material.volume)
        visit(material.volume->thicknessTexture);

    if (material.sheen)
    {
        visit(material.sheen->colourTexture);
        visit(material.sheen->roughnessTexture);
    }

    if (material.anisotropy)
        visit(material.anisotropy->texture);

    if (material.iridescence)
    {
        visit(material.iridescence->texture);
        visit(material.iridescence->thicknessTexture);
    }

    if (material.diffuseTransmission)
    {
        visit(material.diffuseTransmission->texture);
        visit(material.diffuseTransmission->colourTexture);
    }

    if (material.height)
        visit(material.height->texture);
}

void addRoot(Model& model, int node)
{
    if (model.defaultScene >= 0 && model.defaultScene < model.scenes.size())
        model.scenes[model.defaultScene].roots.add(node);
}
} // namespace

int addImage(Model& model, ImageData image)
{
    return addTo(model.images, std::move(image));
}

int addTexture(Model& model, int imageIndex, int samplerIndex)
{
    return addTo(model.textures,
                 {.imageIndex = imageIndex, .samplerIndex = samplerIndex});
}

int addMaterial(Model& model, const Material& material)
{
    return addTo(model.materials, material);
}

int addMaterial(Model& model, MaterialSet set)
{
    auto add = [&](ImageData& image)
    {
        if (image.rgba.empty())
            return -1;

        return addTexture(model, addImage(model, std::move(image)));
    };

    auto albedo = add(set.albedo);
    auto normal = add(set.normal);
    auto packed = add(set.packed);
    auto emissive = add(set.emissive);

    setTextures(set.material, albedo, normal, packed);

    if (emissive >= 0)
    {
        set.material.emissiveTexture.textureIndex = emissive;
        set.material.emissiveTexture.srgb = true;
    }

    return addMaterial(model, set.material);
}

int addMaterial(Model& model,
                const std::string& name,
                const Vec3& colour,
                float roughness,
                float metallic)
{
    auto material = Material {};
    material.name = name;
    material.baseColourFactor = {colour.x, colour.y, colour.z, 1.f};
    material.roughnessFactor = roughness;
    material.metallicFactor = metallic;
    return addMaterial(model, material);
}

void setTextures(Material& material, int albedo, int normal, int packed)
{
    if (albedo >= 0)
    {
        material.baseColourTexture.textureIndex = albedo;
        material.baseColourTexture.srgb = true;
    }

    if (normal >= 0)
        material.normalTexture.textureIndex = normal;

    if (packed >= 0)
    {
        material.metallicRoughnessTexture.textureIndex = packed;
        material.occlusionTexture.textureIndex = packed;
    }
}

void setTextureScale(Material& material, float scale)
{
    visitSlots(material,
               [scale](EACPModels::TextureSlot& slot)
               { slot.transform.scale = {scale, scale}; });
}

int addMesh(Model& model, const std::string& name, Primitive primitive)
{
    auto primitives = Vector<Primitive> {};
    primitives.add(std::move(primitive));
    return addMesh(model, name, std::move(primitives));
}

int addMesh(Model& model, const std::string& name, Vector<Primitive> primitives)
{
    auto mesh = Mesh {};
    mesh.name = name;

    for (auto& primitive: primitives)
        mesh.bounds.include(primitive.bounds);

    mesh.primitives = std::move(primitives);
    return addTo(model.meshes, std::move(mesh));
}

int addNode(Model& model,
            const std::string& name,
            const TRS& local,
            int parent,
            int meshIndex)
{
    auto node = Node {};
    node.name = name;
    node.local = local;
    node.parent = parent;
    node.meshIndex = meshIndex;
    auto index = addTo(model.nodes, std::move(node));

    if (parent >= 0)
        model.nodes[parent].children.add(index);
    else
        addRoot(model, index);

    return index;
}

int addObject(Model& model,
              const std::string& name,
              Primitive primitive,
              int materialIndex,
              const TRS& local,
              int parent)
{
    primitive.materialIndex = materialIndex;
    auto mesh = addMesh(model, name, std::move(primitive));
    return addNode(model, name, local, parent, mesh);
}

Appended appendModel(Model& into, const Model& part, int parentNode)
{
    auto offsets = Appended {.nodes = into.nodes.size(),
                             .meshes = into.meshes.size(),
                             .materials = into.materials.size(),
                             .textures = into.textures.size(),
                             .images = into.images.size(),
                             .skins = into.skins.size(),
                             .lights = into.lights.size(),
                             .cameras = into.cameras.size()};
    auto samplers = into.samplers.size();

    // A copy first, so a model can be appended to itself.
    auto copy = part;

    for (auto& image: copy.images)
        into.images.add(std::move(image));

    for (auto& sampler: copy.samplers)
        into.samplers.add(sampler);

    for (auto& texture: copy.textures)
    {
        shift(texture.imageIndex, offsets.images);
        shift(texture.samplerIndex, samplers);
        into.textures.add(texture);
    }

    for (auto& material: copy.materials)
    {
        auto move = [&](EACPModels::TextureSlot& slot)
        { shift(slot.textureIndex, offsets.textures); };
        visitSlots(material, move);
        visitLayerSlots(material, move);
        into.materials.add(std::move(material));
    }

    for (auto& mesh: copy.meshes)
    {
        for (auto& primitive: mesh.primitives)
            shift(primitive.materialIndex, offsets.materials);

        into.meshes.add(std::move(mesh));
    }

    for (auto& skin: copy.skins)
    {
        for (auto& joint: skin.joints)
            shift(joint, offsets.nodes);

        shift(skin.skeletonRoot, offsets.nodes);
        into.skins.add(std::move(skin));
    }

    for (auto& light: copy.lights)
        into.lights.add(light);

    for (auto& camera: copy.cameras)
        into.cameras.add(camera);

    for (auto& animation: copy.animations)
    {
        for (auto& channel: animation.channels)
            shift(channel.nodeIndex, offsets.nodes);

        into.animations.add(std::move(animation));
    }

    for (auto& chain: copy.levelOfDetailChains)
    {
        shift(chain.nodeIndex, offsets.nodes);

        for (auto& level: chain.levels)
        {
            shift(level.nodeIndex, offsets.nodes);
            shift(level.meshIndex, offsets.meshes);
        }

        into.levelOfDetailChains.add(std::move(chain));
    }

    for (auto& volume: copy.collisionVolumes)
    {
        shift(volume.nodeIndex, offsets.nodes);
        into.collisionVolumes.add(std::move(volume));
    }

    for (auto& warning: copy.warnings)
        into.warnings.add(warning);

    for (auto& node: copy.nodes)
    {
        auto index = into.nodes.size();
        auto isRoot = node.parent < 0;

        shift(node.parent, offsets.nodes);
        shift(node.meshIndex, offsets.meshes);
        shift(node.skinIndex, offsets.skins);
        shift(node.cameraIndex, offsets.cameras);
        shift(node.lightIndex, offsets.lights);

        for (auto& child: node.children)
            shift(child, offsets.nodes);

        if (isRoot)
            node.parent = parentNode;

        into.nodes.add(std::move(node));

        if (isRoot && parentNode >= 0)
            into.nodes[parentNode].children.add(index);
        else if (isRoot)
            addRoot(into, index);
    }

    into.bounds = EACPModels::sceneBounds(into);
    return offsets;
}

Vector<int> findNodesWithPrefix(const Model& model, std::string_view prefix)
{
    auto found = Vector<int> {};

    for (auto i = 0; i < model.nodes.size(); ++i)
        if (model.nodes[i].name.starts_with(prefix))
            found.add(i);

    return found;
}

int findMaterial(const Model& model, std::string_view name)
{
    for (auto i = 0; i < model.materials.size(); ++i)
        if (model.materials[i].name == name)
            return i;

    return -1;
}
} // namespace Litho::Kit
