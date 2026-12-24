#include "Tree.h"

#include "Strands.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Terrain.h>
#include <litho_Kit/Detail.h>

#include <algorithm>
#include <array>

namespace Litho::Flora
{
namespace
{
using Kit::PathEnds;
using Kit::PathPoint;
using Kit::srgb;

using Limb = Vector<PathPoint>;

constexpr auto barkPerMetre = 1.1f;
constexpr auto trunkRadius = 0.3f;

// Everything here is measured from the tree's foot.
Vec3 towardPool()
{
    return normalize(Layout::chimeTreePosition() * -1.f
                     + up * Layout::chimeTreePosition().y);
}

// Level, leaning in over the meadow and round to the player's start.
Vec3 chimeBranchDirection()
{
    auto inward = towardPool();
    auto across = cross(up, inward);
    auto start = Layout::playerStart() - Layout::chimeTreePosition();

    if (dot(across, start) < 0.f)
        across = across * -1.f;

    return normalize(inward * 0.62f + across * 0.78f);
}

Limb refined(const Limb& limb, int steps)
{
    auto result = Limb {};
    auto last = limb.size() - 1;

    for (auto span = 0; span < last; ++span)
    {
        auto& a = limb[std::max(span - 1, 0)];
        auto& b = limb[span];
        auto& c = limb[span + 1];
        auto& d = limb[std::min(span + 2, last)];
        auto before = span == 0 ? b.position * 2.f - c.position : a.position;
        auto after = span + 1 == last ? c.position * 2.f - b.position : d.position;

        for (auto step = 0; step < steps; ++step)
        {
            auto t = (float) step / (float) steps;
            result.add(PathPoint {
                Kit::Detail::catmullRom(before, b.position, c.position, after, t),
                lerp(b.radius, c.radius, t * t * (3.f - 2.f * t) * 0.5f + t * 0.5f),
                lerp(b.twist, c.twist, t)});
        }
    }

    result.add(limb.back());
    return result;
}

PathPoint pointAlong(const Limb& limb, float distanceAlong)
{
    for (auto i = 1; i < limb.size(); ++i)
    {
        auto step = distance(limb[i - 1].position, limb[i].position);

        if (distanceAlong <= step || i + 1 == limb.size())
        {
            auto t = saturate(distanceAlong / std::max(step, 1.e-5f));
            return {lerp(limb[i - 1].position, limb[i].position, t),
                    lerp(limb[i - 1].radius, limb[i].radius, t)};
        }

        distanceAlong -= step;
    }

    return limb.back();
}

float lengthOf(const Limb& limb)
{
    auto total = 0.f;

    for (auto i = 1; i < limb.size(); ++i)
        total += distance(limb[i - 1].position, limb[i].position);

    return total;
}

Vec3 directionAlong(const Limb& limb, float distanceAlong)
{
    return normalize(pointAlong(limb, distanceAlong + 0.03f).position
                     - pointAlong(limb, distanceAlong - 0.03f).position);
}

// Knots and lumps under the bark, less where the wood is thin.
void appendLimb(Primitive& wood,
                const Limb& limb,
                int sides,
                std::uint32_t seed,
                PathEnds ends = PathEnds::Round)
{
    auto part = Kit::makeSweep({.path = limb,
                                .sides = sides,
                                .stepsPerSpan = 1,
                                .ends = ends,
                                .uvPerMetre = barkPerMetre});
    auto radiusBy = [&](const Vec3& place)
    {
        auto nearest = 0;

        for (auto i = 1; i < limb.size(); ++i)
            if (distance(limb[i].position, place)
                < distance(limb[nearest].position, place))
                nearest = i;

        return limb[nearest].radius;
    };

    Kit::displace(part,
                  [&](const Vertex& vertex)
                  {
                      auto depth = std::min(radiusBy(vertex.position) * 0.3f, 0.03f);
                      auto lumps = noise3(vertex.position * 5.5f, seed);
                      auto knots = noise3(vertex.position * 14.f, seed + 1);
                      return depth * (0.65f * lumps + 0.35f * knots);
                  });

    // A snapped end is a crown of splinters.
    if (ends == PathEnds::Flat)
    {
        auto tip = limb.back().position;
        auto along = normalize(tip - limb[limb.size() - 2].position);
        Kit::deform(
            part,
            [&](const Vertex& vertex)
            {
                auto past = dot(vertex.position - tip, along);
                auto torn = smoothstep(-0.05f, 0.f, past);
                auto jag = std::max(noise3(vertex.position * 34.f, seed + 2), -0.3f);
                return vertex.position + along * (torn * (jag * 0.13f));
            },
            40.f);
    }

    Kit::append(wood, part);
}

const Limb& trunkAxis()
{
    static const auto axis = refined({{{0.f, -0.28f, 0.f}, 0.4f, 0.f},
                                      {{0.f, 0.f, 0.f}, 0.375f, 0.1f},
                                      {{0.03f, 0.3f, 0.01f}, 0.29f, 0.4f},
                                      {{0.1f, 0.85f, 0.05f}, 0.24f, 1.f},
                                      {{0.05f, 1.4f, -0.05f}, 0.222f, 1.6f},
                                      {{-0.09f, 1.95f, -0.04f}, 0.208f, 2.2f},
                                      {{-0.07f, 2.45f, 0.06f}, 0.17f, 2.7f},
                                      {{0.f, 2.72f, 0.1f}, 0.1f, 2.9f}},
                                     9);
    return axis;
}

Vec3 trunkCentreAt(float height)
{
    auto& axis = trunkAxis();

    for (auto i = 1; i < axis.size(); ++i)
        if (axis[i].position.y >= height)
            return lerp(axis[i - 1].position,
                        axis[i].position,
                        saturate(remap(height,
                                       axis[i - 1].position.y,
                                       axis[i].position.y,
                                       0.f,
                                       1.f)));

    return axis.back().position;
}

Vec3 hollowPlace()
{
    auto facing = normalize(towardPool() * 0.9f - chimeBranchDirection() * 0.35f);
    return trunkCentreAt(1.32f) + facing * 0.23f;
}

float hollowness(const Vec3& position)
{
    auto away = position - hollowPlace();
    away.y *= 0.62f;
    return length(away);
}

// Fluted and wrung: ropes of wood wind round it and flare into the roots.
void appendTrunk(Primitive& wood, std::uint32_t seed)
{
    auto trunk = Kit::makeSweep({.path = trunkAxis(),
                                 .sides = 72,
                                 .stepsPerSpan = 1,
                                 .uvPerMetre = barkPerMetre});
    Kit::displace(
        trunk,
        [&](const Vertex& vertex)
        {
            auto& place = vertex.position;
            auto centre = trunkCentreAt(place.y);
            auto angle = std::atan2(place.z - centre.z, place.x - centre.x);
            auto wound = angle + 1.25f * place.y;
            auto flare = 1.f - smoothstep(-0.1f, 0.75f, place.y);
            auto thin = 1.f - smoothstep(2.1f, 2.7f, place.y);

            auto ropes = std::cos(4.f * wound + 1.6f * noise2({place.y * 1.3f, 0.f}, seed))
                         + 0.55f * std::cos(7.f * wound + 1.9f);
            auto around = Vec3 {std::cos(wound) * 2.9f, place.y * 0.8f, std::sin(wound) * 2.9f};
            auto furrows = ridged3(around, seed + 1, {.count = 4, .gain = 0.55f});
            auto lumps = noise3(place * 3.1f, seed + 2);

            auto far = hollowness(place);
            auto hollow = -0.13f * (1.f - smoothstep(0.02f, 0.1f, far))
                          + 0.026f * smoothstep(0.07f, 0.11f, far)
                                * (1.f - smoothstep(0.11f, 0.19f, far));

            return thin
                       * (ropes * (0.021f + 0.045f * flare) + 0.06f * (furrows - 0.45f)
                          + 0.03f * lumps)
                   + hollow;
        });
    Kit::append(wood, trunk);
}

void appendRoots(Primitive& wood, Random& random, std::uint32_t seed)
{
    constexpr auto count = 8;

    for (auto i = 0; i < count; ++i)
    {
        auto yaw = twoPi * ((float) i + random.spread(0.28f)) / (float) count;
        auto bend = random.spread(0.5f);
        auto reach = random.range(0.85f, 1.35f);
        auto thick = random.range(0.8f, 1.2f);
        auto root = refined(
            {{level(yaw) * 0.12f + up * 0.52f, 0.105f * thick},
             {level(yaw) * 0.29f + up * 0.24f, 0.11f * thick},
             {level(yaw + bend * 0.2f) * (0.27f + reach * 0.24f) + up * 0.055f,
              0.088f * thick},
             {level(yaw + bend * 0.6f) * (0.25f + reach * 0.55f)
                  + up * random.range(-0.01f, 0.035f),
              0.06f * thick},
             {level(yaw + bend) * (0.2f + reach * 0.85f) - up * 0.05f, 0.036f * thick},
             {level(yaw + bend * 1.3f) * (0.2f + reach) - up * 0.16f, 0.018f}},
            6);
        appendLimb(wood, root, 16, seed + 10U * (std::uint32_t) i);
    }
}

// Shoots off a limb: crooked, tapering, some snapped short.
void appendTwigs(Primitive& wood, const Limb& limb, int count, Random& random)
{
    auto total = lengthOf(limb);

    for (auto i = 0; i < count; ++i)
    {
        auto along = total * lerp(0.38f, 0.94f, ((float) i + random.unit()) / (float) count);
        auto from = pointAlong(limb, along);
        auto main = directionAlong(limb, along);
        auto out = normalize(cross(main, random.onSphere()));
        auto direction = normalize(main * random.range(0.3f, 0.9f) + out
                                   + up * random.range(0.f, 0.7f));
        auto snapped = random.chance(0.35f);
        auto radius = std::max(from.radius * random.range(0.35f, 0.55f), 0.007f);
        auto reach = snapped ? random.range(0.08f, 0.2f)
                             : random.range(0.28f, 0.62f) * saturate(from.radius * 18.f);

        auto twig = Limb {{from.position, radius}};
        auto place = from.position;
        auto steps = snapped ? 2 : 4;

        for (auto step = 1; step <= steps; ++step)
        {
            auto share = (float) step / (float) steps;
            direction = normalize(direction + random.onSphere() * 0.42f + up * 0.12f);
            place = place + direction * (reach / (float) steps);
            twig.add(PathPoint {place,
                                snapped ? radius * lerp(1.f, 0.8f, share)
                                        : lerp(radius, 0.0025f, share)});
        }

        appendLimb(wood,
                   refined(twig, snapped ? 3 : 3),
                   snapped ? 8 : 6,
                   random.next(),
                   snapped ? PathEnds::Flat : PathEnds::Round);
    }
}

Limb chimeBranch()
{
    auto d = chimeBranchDirection();
    auto s = cross(up, d);
    return refined({{trunkCentreAt(1.95f), 0.12f},
                    {d * 0.26f + up * 2.2f, 0.105f},
                    {d * 0.6f + up * 2.42f + s * 0.05f, 0.078f},
                    {d * 1.f + up * 2.4f - s * 0.02f, 0.058f},
                    {d * 1.42f + up * 2.31f + s * 0.03f, 0.043f},
                    {d * 1.78f + up * 2.42f - s * 0.05f, 0.029f},
                    {d * 2.05f + up * 2.68f + s * 0.02f, 0.016f},
                    {d * 2.18f + up * 2.92f + s * 0.1f, 0.006f}},
                   8);
}

Vector<Limb> crown()
{
    auto d = chimeBranchDirection();
    auto s = cross(up, d);
    auto fork = trunkCentreAt(2.35f);
    auto limbs = Vector<Limb> {};

    limbs.add(refined({{fork, 0.15f},
                       {fork + up * 0.35f - d * 0.12f, 0.132f},
                       {fork + up * 0.85f - d * 0.36f + s * 0.1f, 0.1f},
                       {fork + up * 1.3f - d * 0.32f + s * 0.34f, 0.07f},
                       {fork + up * 1.72f - d * 0.58f + s * 0.3f, 0.043f},
                       {fork + up * 1.98f - d * 0.5f + s * 0.48f, 0.022f},
                       {fork + up * 2.15f - d * 0.62f + s * 0.52f, 0.006f}},
                      8));
    limbs.add(refined({{fork - up * 0.15f, 0.12f},
                       {fork + up * 0.2f + d * 0.2f - s * 0.14f, 0.1f},
                       {fork + up * 0.62f + d * 0.38f - s * 0.44f, 0.075f},
                       {fork + up * 0.86f + d * 0.8f - s * 0.62f, 0.053f},
                       {fork + up * 1.26f + d * 0.98f - s * 0.92f, 0.032f},
                       {fork + up * 1.38f + d * 1.32f - s * 1.08f, 0.014f},
                       {fork + up * 1.6f + d * 1.5f - s * 1.1f, 0.005f}},
                      8));
    limbs.add(refined({{trunkCentreAt(1.75f), 0.115f},
                       {up * 1.98f - d * 0.3f - s * 0.16f, 0.09f},
                       {up * 2.12f - d * 0.74f - s * 0.2f, 0.066f},
                       {up * 2.44f - d * 1.04f - s * 0.44f, 0.045f},
                       {up * 2.5f - d * 1.42f - s * 0.42f, 0.026f},
                       {up * 2.78f - d * 1.66f - s * 0.62f, 0.006f}},
                      8));
    return limbs;
}

void appendStubs(Primitive& wood, std::uint32_t seed)
{
    auto d = chimeBranchDirection();
    auto s = cross(up, d);

    auto stub = [&](float height, const Vec3& toward, float radius, float reach)
    {
        auto centre = trunkCentreAt(height);
        auto out = normalize(toward);
        appendLimb(wood,
                   refined({{centre, radius * 1.25f},
                            {centre + out * 0.21f, radius},
                            {centre + out * (0.21f + reach), radius * 0.86f}},
                           6),
                   18,
                   seed++,
                   PathEnds::Flat);
    };

    stub(1.02f, s * -1.f - d * 0.5f + up * 0.5f, 0.055f, 0.13f);
    stub(1.6f, s + d * 0.3f + up * 0.55f, 0.062f, 0.2f);
    stub(2.2f, s * -1.f + up * 0.9f, 0.05f, 0.16f);
}

// Thin grey-green tangles over a branch, fringed below.
void appendMoss(Primitive& moss, const Limb& limb, float along, float drop, Random& random)
{
    auto middle = pointAlong(limb, along);
    auto main = directionAlong(limb, along);
    auto phase = random.unit();

    for (auto i = 0; i < 26; ++i)
    {
        auto offset = random.spread(1.f);
        auto from = pointAlong(limb, along + offset * 0.09f);
        auto around = level(random.angle());
        auto fall = drop * random.range(0.35f, 1.f) * (1.f - 0.6f * offset * offset);

        auto strand = Blade {};
        strand.root = from.position + around * (middle.radius * 0.55f)
                      - up * (middle.radius * 0.45f);
        strand.outward = normalize(around + main * random.spread(0.6f));
        strand.height = -fall;
        strand.reach = random.range(0.f, 0.05f);
        strand.width = random.range(0.007f, 0.015f);
        strand.turn = random.angle();
        strand.droop = 0.f;
        strand.segments = 5;
        strand.shade = Shade {srgb(0x4d5a3c), srgb(0x9aa77c)} * random.range(0.7f, 1.15f);
        strand.rootDarkness = 0.3f;
        strand.sway = fall * 0.9f;
        strand.phase = phase;
        strand.upward = 0.25f;
        appendBlade(moss, strand);

        // Wisps off the strand.
        for (auto wisp = 0; wisp < 4; ++wisp)
        {
            auto t = random.range(0.2f, 0.9f);
            auto side = level(random.angle());
            auto leaf = Leaf {};
            leaf.base = strand.root + strand.outward * (strand.reach * t * t)
                        - up * (fall * t);
            leaf.direction = side - up * 1.3f;
            leaf.facing = side + up * 0.4f;
            leaf.length = random.range(0.025f, 0.06f);
            leaf.width = 0.006f;
            leaf.shade = strand.shade;
            leaf.swayAtBase = strand.sway * smoothRise(t);
            leaf.swayAtTip = leaf.swayAtBase;
            leaf.phase = phase;
            appendLeaf(moss, leaf);
        }
    }
}

// Moss and grime low down and on what faces up, the hollow black inside.
void tintWood(Primitive& wood, std::uint32_t seed)
{
    Kit::bakeOcclusion(
        wood,
        {.rays = 20, .distance = 0.4f, .strength = 0.9f, .darkest = 0.2f, .ground = true});
    Kit::multiplyColour(
        wood,
        [&](const Vertex& vertex)
        {
            auto& place = vertex.position;
            auto patch = 0.5f + 0.5f * fbm3(place * 2.6f, seed);
            auto low = 1.f - smoothstep(0.1f, 1.f, place.y);
            auto top = smoothstep(0.2f, 0.9f, vertex.normal.y);
            auto green = smoothstep(0.42f, 0.62f, patch * 0.7f + 0.3f * low + 0.22f * top);
            auto colour = lerp(Vec3 {1.f, 1.f, 1.f}, Vec3 {0.52f, 0.68f, 0.3f}, 0.8f * green);
            auto inside = 1.f - smoothstep(0.05f, 0.125f, hollowness(place));
            colour = colour * lerp(1.f, 0.1f, inside);
            return Vec4 {colour.x, colour.y, colour.z, 1.f};
        });
}

struct Hanging
{
    Vec3 anchor;
    Vec3 centre;
    Vec3 along;
    float branchRadius = 0.f;
};

// The cords' loops over the branch, two turns each.
void appendLoops(Primitive& cord, const Hanging& at)
{
    for (auto side: {-1.f, 1.f})
    {
        auto loop = Kit::makeTorus({.radius = at.branchRadius + 0.004f,
                                    .tubeRadius = 0.0032f,
                                    .segments = 26,
                                    .sides = 6,
                                    .uvPerMetre = 0.f});
        auto tilt = Quat::fromAxisAngle({1.f, 0.f, 0.f}, side * 0.08f);
        Kit::append(cord,
                    Kit::transformed(std::move(loop),
                                     {.translation = at.centre + at.along * (side * 0.0036f),
                                      .rotation = fromUp(at.along) * tilt}));
    }
}

Primitive makeTube(const ChimeDesc& chime)
{
    auto r = chime.tubeRadius;
    auto top = -chime.cordLength;
    auto bottom = top - chime.tubeLength;
    auto wall = 0.0022f;
    auto profile = Vector<Kit::ProfilePoint> {{r - wall, top - 0.004f, true},
                                              {r - wall, bottom, true},
                                              {r, bottom, true}};

    // Turned rings near both ends.
    auto ring = [&](float y)
    {
        profile.add({r, y - 0.005f, true});
        profile.add({r + 0.0016f, y - 0.0025f, true});
        profile.add({r + 0.0016f, y + 0.0025f, true});
        profile.add({r, y + 0.005f, true});
    };

    ring(bottom + 0.028f);
    ring(bottom + 0.045f);
    ring(top - 0.04f);
    profile.add({r, top, true});
    profile.add({r - wall, top, true});

    return Kit::makeLathe({.profile = profile,
                           .segments = 28,
                           .bevel = 0.0005f,
                           .bevelSegments = 1,
                           .uvPerMetre = 4.f});
}

void addChimes(Content& content,
               const Limb& branch,
               Primitive& loops,
               std::uint32_t seed)
{
    constexpr auto tubeLengths = std::array {0.75f, 0.65f, 0.55f, 0.45f, 0.35f};
    constexpr auto cordLengths = std::array {0.86f, 0.835f, 0.87f, 0.825f, 0.85f};
    constexpr auto firstAlong = 1.22f;
    constexpr auto apart = 0.072f;

    auto& model = content.model;
    auto foot = Layout::chimeTreePosition();

    auto brass =
        Kit::makeBrass({.size = 512, .tarnish = 0.3f, .verdigris = 0.3f, .seed = seed});
    brass.material.name = "chime.brass";
    auto brassIndex = Kit::addMaterial(model, std::move(brass));
    auto cordIndex = Kit::addMaterial(model, "chime.cord", srgb(0x9c8157), 0.92f);
    auto woodIndex = Kit::addMaterial(model, "chime.wood", srgb(0x6e4526), 0.58f);

    for (auto i = 0; i < Layout::chimeCount; ++i)
    {
        auto along = firstAlong + apart * (float) i;
        auto on = pointAlong(branch, along);
        auto hanging = Hanging {.anchor = on.position - up * (on.radius * 0.9f),
                                .centre = on.position,
                                .along = directionAlong(branch, along),
                                .branchRadius = on.radius};
        appendLoops(loops, hanging);

        auto chime = ChimeDesc {};
        chime.node = "chime." + std::to_string(i);
        chime.anchor = foot + hanging.anchor;
        chime.cordLength = cordLengths[(std::size_t) i];
        chime.tubeLength = tubeLengths[(std::size_t) i];
        chime.tubeRadius = 0.02f;
        chime.mass = 0.05f + 2.03f * chime.tubeLength;
        chime.pitch = (float) i / (float) (Layout::chimeCount - 1);

        auto tube = makeTube(chime);
        tube.materialIndex = brassIndex;

        auto knot = -chime.cordLength + 0.03f;
        auto cord = Primitive {};
        auto white = Vec3 {1.f, 1.f, 1.f};
        appendTurned(cord,
                     {{0.0026f, knot - 0.006f, white},
                      {0.0065f, knot - 0.001f, white * 0.8f},
                      {0.007f, knot + 0.004f, white},
                      {0.0026f, knot + 0.011f, white * 0.6f},
                      {0.0024f, -chime.cordLength * 0.5f, white},
                      {0.0024f, -0.014f, white},
                      {0.0062f, -0.006f, white * 0.8f},
                      {0.0062f, 0.f, white},
                      {0.0022f, 0.007f, white * 0.6f}},
                     8,
                     {},
                     up);
        finish(cord);
        cord.materialIndex = cordIndex;

        auto top = -chime.cordLength;
        auto cap = Kit::makeLathe({.profile = {{0.f, top - 0.012f},
                                               {0.0172f, top - 0.012f, true},
                                               {0.0172f, top + 0.001f, true},
                                               {0.0245f, top + 0.001f, true},
                                               {0.0265f, top + 0.007f},
                                               {0.0225f, top + 0.018f},
                                               {0.011f, top + 0.0245f},
                                               {0.f, top + 0.0255f}},
                                   .segments = 32,
                                   .curveSteps = 4,
                                   .bevel = 0.0008f,
                                   .bevelSegments = 2});
        Kit::multiplyColour(cap,
                            [&](const Vertex& vertex)
                            {
                                auto grain = noise3({vertex.position.x * 420.f,
                                                     vertex.position.y * 40.f,
                                                     vertex.position.z * 90.f},
                                                    seed);
                                auto tone = 1.f + 0.35f * grain;
                                return Vec4 {tone, tone, tone, 1.f};
                            });
        cap.materialIndex = woodIndex;

        auto parts = Vector<Primitive> {std::move(tube), std::move(cord), std::move(cap)};
        auto mesh = Kit::addMesh(model, chime.node, std::move(parts));
        Kit::addNode(model, chime.node, {.translation = chime.anchor}, -1, mesh);
        content.chimes.push_back(chime);
    }
}
} // namespace

void addChimeTree(Content& content, const Settings& settings)
{
    auto random = Random {settings.seed, 9};
    auto seed = settings.seed * 97U + 13U;
    auto wood = Primitive {};
    appendTrunk(wood, seed);
    appendRoots(wood, random, seed + 100);
    appendStubs(wood, seed + 300);

    auto branch = chimeBranch();
    appendLimb(wood, branch, 20, seed + 400);

    auto limbs = crown();
    auto moss = Primitive {};

    for (auto i = 0; i < limbs.size(); ++i)
    {
        appendLimb(wood, limbs[i], 18,seed + 410U + (std::uint32_t) i);
        appendTwigs(wood, limbs[i], 11, random);
        appendMoss(moss, limbs[i], lengthOf(limbs[i]) * 0.52f, 0.55f, random);
    }

    appendMoss(moss, limbs[1], lengthOf(limbs[1]) * 0.7f, 0.4f, random);
    appendTwigs(wood, branch, 5, random);
    appendMoss(moss, branch, 1.86f, 0.42f, random);
    tintWood(wood, seed + 500);
    finish(moss);

    auto& model = content.model;
    wood.materialIndex =
        Kit::addMaterial(model, makeBark(settings.barkTextureSize, seed + 600));

    auto mossColour = averageColour({moss});
    divideColour(moss, mossColour);
    auto mossMaterial = plantMaterial("moss.sway", 0.9f, 0.4f, srgb(0x8c9a66));
    mossMaterial.baseColourFactor = {mossColour.x, mossColour.y, mossColour.z, 1.f};
    moss.materialIndex = Kit::addMaterial(model, mossMaterial);

    auto loops = Primitive {};
    addChimes(content, branch, loops, settings.seed);
    loops.materialIndex = Kit::findMaterial(model, "chime.cord");

    auto foot = Layout::chimeTreePosition();
    auto mesh = Kit::addMesh(
        model,
        "chimeTree",
        Vector<Primitive> {std::move(wood), std::move(moss), std::move(loops)});
    Kit::addNode(model, "chimeTree", {.translation = foot}, -1, mesh);
    content.tree = {
        .base = foot, .trunkRadius = trunkRadius, .height = Layout::chimeTreeHeight};
}
} // namespace Litho::Flora
