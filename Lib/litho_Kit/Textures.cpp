#include "Textures.h"

#include "Detail.h"

#include <array>

namespace Litho::Kit
{
using namespace Detail;

namespace
{
std::uint8_t toByte(float value)
{
    return (std::uint8_t) (clamp01(value) * 255.f + 0.5f);
}

std::uint8_t toSrgbByte(float value)
{
    constexpr auto entries = 8192;

    static const auto table = []
    {
        auto bytes = std::array<std::uint8_t, entries + 1> {};

        for (auto i = 0; i <= entries; ++i)
        {
            auto linear = (float) i / (float) entries;
            bytes[(std::size_t) i] =
                toByte(linear <= 0.0031308f
                           ? linear * 12.92f
                           : 1.055f * std::pow(linear, 1.f / 2.4f) - 0.055f);
        }

        return bytes;
    }();

    return table[(std::size_t) (clamp01(value) * (float) entries + 0.5f)];
}

// texel(x, y) gives four bytes.
template <typename Texel>
ImageData makeImage(int size, const std::string& name, const Texel& texel)
{
    auto image = ImageData {};
    image.name = name;
    image.width = size;
    image.height = size;
    image.rgba.resize(size * size * 4);

    parallelRanges(
        size,
        [&](int begin, int end)
        {
            for (auto y = begin; y < end; ++y)
            {
                for (auto x = 0; x < size; ++x)
                {
                    auto bytes = texel(x, y);
                    auto* out = &image.rgba[(y * size + x) * 4];
                    std::copy(bytes.begin(), bytes.end(), out);
                }
            }
        },
        8);

    return image;
}

using Texel = std::array<std::uint8_t, 4>;
} // namespace

ImageData albedoImage(const ColourField& colour, const std::string& name)
{
    return makeImage(colour.size,
                     name,
                     [&](int x, int y)
                     {
                         auto& value = colour.at(x, y);
                         return Texel {toSrgbByte(value.x),
                                       toSrgbByte(value.y),
                                       toSrgbByte(value.z),
                                       255};
                     });
}

ImageData albedoImage(const ColourField& colour,
                      const Field& alpha,
                      const std::string& name)
{
    return makeImage(colour.size,
                     name,
                     [&](int x, int y)
                     {
                         auto& value = colour.at(x, y);
                         return Texel {toSrgbByte(value.x),
                                       toSrgbByte(value.y),
                                       toSrgbByte(value.z),
                                       toByte(alpha.at(x, y))};
                     });
}

ImageData normalImage(const Field& height, float relief, const std::string& name)
{
    auto scale = relief * (float) height.size / 8.f;

    return makeImage(
        height.size,
        name,
        [&](int x, int y)
        {
            auto left = height.wrap(x - 1);
            auto right = height.wrap(x + 1);
            auto up = height.wrap(y - 1);
            auto down = height.wrap(y + 1);

            auto acrossRow = [&](int row)
            { return height.at(right, row) - height.at(left, row); };
            auto downColumn = [&](int column)
            { return height.at(column, down) - height.at(column, up); };

            auto across = acrossRow(up) + 2.f * acrossRow(y) + acrossRow(down);
            auto along = downColumn(left) + 2.f * downColumn(x) + downColumn(right);
            auto normal = normalize(Vec3 {-across * scale, along * scale, 1.f});

            return Texel {toByte(normal.x * 0.5f + 0.5f),
                          toByte(normal.y * 0.5f + 0.5f),
                          toByte(normal.z * 0.5f + 0.5f),
                          255};
        });
}

ImageData packedImage(const Field& occlusion,
                      const Field& roughness,
                      const Field& metallic,
                      const std::string& name)
{
    return makeImage(roughness.size,
                     name,
                     [&](int x, int y)
                     {
                         return Texel {toByte(occlusion.at(x, y)),
                                       toByte(roughness.at(x, y)),
                                       toByte(metallic.at(x, y)),
                                       255};
                     });
}

ImageData greyImage(const Field& field, const std::string& name)
{
    return packedImage(field, field, field, name);
}

MaterialSet bake(const Surface& surface)
{
    auto size = surface.albedo.size;
    auto orFlat = [size](const Field& field, float value)
    { return field.size > 0 ? field : Field(size, value); };

    auto set = MaterialSet {};
    set.material.name = surface.name;
    set.albedo = albedoImage(surface.albedo, surface.name + ".albedo");
    set.normal = normalImage(
        orFlat(surface.height, 0.f), surface.relief, surface.name + ".normal");
    set.packed = packedImage(orFlat(surface.occlusion, 1.f),
                             orFlat(surface.roughness, 0.8f),
                             orFlat(surface.metallic, 0.f),
                             surface.name + ".packed");

    if (surface.emissive.size > 0)
    {
        set.emissive = albedoImage(surface.emissive, surface.name + ".emissive");
        set.material.emissiveFactor = {1.f, 1.f, 1.f};
    }

    return set;
}
} // namespace Litho::Kit
