#pragma once

#include <EACPModels/EACPModels.h>

#include <cstdint>
#include <string_view>

// Pip's visible model, built to litho_Anim's rig: one node per joint, named and
// placed by RigSpec.h, plus the skinned mesh node `pip.scarf` under pip.root.
// Write Animator::localPose() to the joints' nodes to pose him.
namespace Litho::Character
{
struct Settings
{
    // Square, for the two enamel sets and the brass; the rest are half of it.
    int textureSize = 1024;
    std::uint32_t seed = 7;
};

struct Content
{
    EACPModels::Model model;
};

Content build(const Settings& settings = {});

inline constexpr auto scarfNodeName = std::string_view {"pip.scarf"};

// Materials whose emissiveStrength the app drives. The model's own strengths are
// what looks right at normal brightness.
inline constexpr auto lanternMaterialName = std::string_view {"pip.lantern"};
inline constexpr auto eyesMaterialName = std::string_view {"pip.eyes"};
inline constexpr auto bulbMaterialName = std::string_view {"pip.antennaBulb"};
} // namespace Litho::Character
