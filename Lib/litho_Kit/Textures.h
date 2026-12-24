#pragma once

#include "Field.h"
#include "ModelBuilding.h"

namespace Litho::Kit
{
// sRGB, opaque or with the alpha given.
ImageData albedoImage(const ColourField& colour, const std::string& name = "albedo");
ImageData albedoImage(const ColourField& colour,
                      const Field& alpha,
                      const std::string& name = "albedo");

// Tangent-space normals (glTF: green up the picture). Heights of 0 to 1 are
// `relief` tiles deep: at one tile per metre, 0.01 is a centimetre.
ImageData normalImage(const Field& height,
                      float relief,
                      const std::string& name = "normal");

// Red occlusion, green roughness, blue metallic.
ImageData packedImage(const Field& occlusion,
                      const Field& roughness,
                      const Field& metallic,
                      const std::string& name = "packed");

// One channel as grey, linear.
ImageData greyImage(const Field& field, const std::string& name = "grey");

// A whole surface as fields of one size. Left empty: height is flat, occlusion
// 1, metallic 0, emissive none.
struct Surface
{
    std::string name = "surface";
    ColourField albedo;
    Field height;
    float relief = 0.01f;
    Field occlusion;
    Field roughness;
    Field metallic;
    ColourField emissive;
};

// Images and a material with every factor at 1. Edit `material` freely before
// Kit::addMaterial.
MaterialSet bake(const Surface& surface);
} // namespace Litho::Kit
