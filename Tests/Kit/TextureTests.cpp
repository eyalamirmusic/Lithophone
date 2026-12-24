#include <litho_Kit/Kit.h>

#include <NanoTest/NanoTest.h>

#include <chrono>
#include <cstdio>

using namespace nano;
using namespace Litho::Kit;

namespace
{
// Whether stepping over the tile's edge changes values no more than the worst
// step inside it does.
bool tiles(const Field& field)
{
    auto last = field.size - 1;
    auto inside = 0.f;
    auto across = 0.f;

    for (auto i = 0; i < field.size; ++i)
    {
        for (auto k = 0; k < last; ++k)
        {
            inside = std::max(inside, std::abs(field.at(k, i) - field.at(k + 1, i)));
            inside = std::max(inside, std::abs(field.at(i, k) - field.at(i, k + 1)));
        }

        across = std::max(across, std::abs(field.at(last, i) - field.at(0, i)));
        across = std::max(across, std::abs(field.at(i, last) - field.at(i, 0)));
    }

    return inside > 0.f && across <= inside * 1.05f;
}

bool withinUnit(const Field& field)
{
    for (auto value: field.values)
        if (!(value >= 0.f && value <= 1.f))
            return false;

    return true;
}

template <typename Make>
double milliseconds(Make&& make)
{
    auto start = std::chrono::steady_clock::now();
    make();
    return std::chrono::duration<double, std::milli>(
               std::chrono::steady_clock::now() - start)
        .count();
}
} // namespace

auto tTiles = test("Texture/everythingTiles") = []
{
    auto size = 128;
    auto noise = fbm(size, {.cells = 4, .octaves = 3});
    check(tiles(noise) && withinUnit(noise));
    check(tiles(ridged(size, {.cells = 4, .octaves = 3})));

    auto cells = cellular(size, {.cells = 5});
    check(tiles(cells.nearest) && tiles(cells.second) && tiles(cells.borders()));
    check(tiles(warp(noise, 0.05f, {.cells = 3, .octaves = 2})));
    check(tiles(blur(noise, 0.05f)));
    check(tiles(fbm(size, {.cells = 3, .octaves = 2, .cellsDown = 9})));
    check(tiles(scatter(size, {.minimumRadius = 0.05f, .maximumRadius = 0.1f})));
    check(tiles(scratches(size, {.width = 0.05f})));
};

auto tSeeds = test("Texture/noiseRepeatsPerSeed") = []
{
    auto a = fbm(64, {.seed = 3});
    check(a.values == fbm(64, {.seed = 3}).values);
    check(a.values != fbm(64, {.seed = 4}).values);
    check(scatter(64, {.seed = 3}).values == scatter(64, {.seed = 3}).values);
};

auto tBlur = test("Texture/blurKeepsTheMean") = []
{
    auto noise = fbm(128);
    auto soft = blur(noise, 0.04f);
    auto sum = 0.0;
    auto softSum = 0.0;

    for (auto i = 0; i < noise.values.size(); ++i)
    {
        sum += (double) noise.values[i];
        softSum += (double) soft.values[i];
    }

    check(std::abs(sum - softSum) / noise.values.size() < 1.e-3);
};

auto tNormals = test("Texture/normalsFollowTheHeight") = []
{
    auto flat = normalImage(Field(16, 0.7f), 0.5f);

    for (auto i = 0; i < flat.rgba.size(); i += 4)
        check(flat.rgba[i] == 128 && flat.rgba[i + 1] == 128
              && flat.rgba[i + 2] == 255);

    // Rising to the right leans left; rising down the picture leans up it.
    auto right = normalImage(
        makeField(64, [](float u, float) { return u; }), 0.5f);
    auto down = normalImage(
        makeField(64, [](float, float v) { return v; }), 0.5f);
    auto middle = (32 * 64 + 32) * 4;
    check(right.rgba[middle] < 100 && right.rgba[middle + 1] == 128);
    check(down.rgba[middle + 1] > 156 && down.rgba[middle] == 128);
};

auto tColour = test("Texture/coloursSurviveTheTrip") = []
{
    auto image = albedoImage(ColourField(4, srgb(0x8a3f10)));
    check(image.rgba[0] == 0x8a && image.rgba[1] == 0x3f && image.rgba[2] == 0x10);
    check(image.rgba[3] == 255 && image.rgba.size() == 64);
};

auto tMaterials = test("Texture/materialsBakeAndAreTimed") = []
{
    // The first run also starts the threads.
    makeBrass({.size = 256});

    auto granite = MaterialSet {};
    auto painted = MaterialSet {};
    auto brass = MaterialSet {};
    std::printf("timing 1024: granite %.0f ms\n",
                milliseconds([&] { granite = makeGranite(); }));
    std::printf("timing 1024: painted metal %.0f ms\n",
                milliseconds([&] { painted = makePaintedMetal(); }));
    std::printf("timing 1024: brass %.0f ms\n",
                milliseconds([&] { brass = makeBrass(); }));
    std::printf("timing: rock of 64 divisions %.0f ms\n",
                milliseconds([] { makeRock({.divisions = 64, .cuts = 10}); }));

    auto rock = makeRock({.divisions = 64});
    std::printf("timing: its occlusion, 64 rays %.0f ms\n",
                milliseconds([&] { bakeOcclusion(rock); }));

    auto model = Model {};

    for (auto* set: {&granite, &painted, &brass})
    {
        check(set->albedo.width == 1024 && set->normal.rgba.size() == 4 << 20);
        auto index = addMaterial(model, *set);
        auto& material = model.materials[index];
        check(material.baseColourTexture.srgb && !material.normalTexture.srgb);
        check(material.occlusionTexture.textureIndex
              == material.metallicRoughnessTexture.textureIndex);
    }

    check(model.images.size() == 9 && model.textures.size() == 9);
};
