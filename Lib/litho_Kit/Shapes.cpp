#include "Shapes.h"

#include "Detail.h"
#include "MeshOps.h"

namespace Litho::Kit
{
using namespace Detail;

namespace
{
// One ring of a surface turned round Y, listed from the bottom up.
struct Ring
{
    float radius = 0.f;
    float y = 0.f;
    Vec2 normal;

    // Whether the band to the next ring is a flat disc textured from above.
    bool disc = false;
};

Vec2 outward(const Vec2& along)
{
    return normalize(Vec2 {along.y, -along.x});
}

struct Revolution
{
    void addBands(int first, int last)
    {
        auto disc = rings[first].disc;

        appendGrid(primitive,
                   segments,
                   last - first,
                   [&](int column, int row)
                   { return vertexAt(column, last - row, first, last, disc); });
    }

    Vertex vertexAt(int column, int index, int first, int last, bool disc) const
    {
        auto& ring = rings[index];
        auto turn = (float) (column % segments) / (float) segments * twoPi;
        auto sine = std::sin(turn);
        auto cosine = std::cos(turn);
        auto onAxis = ring.radius <= 0.f;

        auto vertex = Vertex {};
        vertex.position = {ring.radius * sine, ring.y, ring.radius * cosine};
        vertex.normal = {ring.normal.x * sine, ring.normal.y, ring.normal.x * cosine};

        if (disc)
        {
            auto scale = uvPerMetre > 0.f ? uvPerMetre : 0.5f / widest;
            auto centre = uvPerMetre > 0.f ? 0.f : 0.5f;
            auto down = ring.normal.y >= 0.f ? 1.f : -1.f;
            vertex.uv0 = {centre + vertex.position.x * scale,
                          centre + vertex.position.z * scale * down};
            return vertex;
        }

        // Each triangle at a pole gets the middle of its own slice.
        auto slice = (float) column;

        if (onAxis && index == last)
            slice += 0.5f;
        else if (onAxis && index == first)
            slice -= 0.5f;

        vertex.uv0 = {slice / (float) segments * repeats,
                      (total - distances[index]) * verticalScale};
        return vertex;
    }

    Primitive make()
    {
        auto weighted = 0.f;
        distances.add(0.f);

        for (auto i = 1; i < rings.size(); ++i)
        {
            auto step =
                std::hypot(rings[i].radius - rings[i - 1].radius, rings[i].y - rings[i - 1].y);

            if (!rings[i - 1].disc)
            {
                total += step;
                weighted += step * 0.5f * (rings[i].radius + rings[i - 1].radius);
            }

            distances.add(total);
            widest = std::max({widest, rings[i].radius, rings[i - 1].radius});
        }

        auto typical = total > 0.f ? weighted / total : widest;
        repeats = wholeRepeats(twoPi * typical, uvPerMetre);
        verticalScale = uvPerMetre > 0.f ? uvPerMetre : 1.f / std::max(total, 1.e-6f);

        auto first = 0;

        for (auto i = 1; i < rings.size(); ++i)
        {
            auto atEnd = i + 1 == rings.size();

            if (atEnd || rings[i].disc != rings[first].disc)
            {
                addBands(first, i);
                first = i;
            }
        }

        finish(primitive);
        return std::move(primitive);
    }

    Vector<Ring> rings;
    int segments = 48;
    float uvPerMetre = 1.f;

    Primitive primitive;
    Vector<float> distances;
    float total = 0.f;
    float widest = 1.e-6f;
    float repeats = 1.f;
    float verticalScale = 1.f;
};

Vec2 asVec(const ProfilePoint& point)
{
    return {std::max(point.radius, 0.f), point.y};
}

// The rings between two corners of a profile.
Vector<Ring> makeRun(const Vector<ProfilePoint>& points,
                     int first,
                     int last,
                     const Lathe& shape)
{
    auto run = Vector<Ring> {};

    if (last - first == 1)
    {
        auto a = asVec(points[first]);
        auto b = asVec(points[last]);
        auto normal = outward(b - a);
        auto disc = shape.planarDiscs && std::abs(normal.y) > 0.98f;
        run.add({a.x, a.y, normal, disc});
        run.add({b.x, b.y, normal, false});
        return run;
    }

    auto at = [&](int index)
    {
        // Mirrored past the axis, so domes are flat on top.
        auto beyond = [&](int end, int inner)
        {
            auto p = asVec(points[end]);
            auto q = asVec(points[inner]);
            return p.x <= 0.f ? Vec2 {-q.x, q.y} : p * 2.f - q;
        };

        if (index < first)
            return beyond(first, first + 1);

        return index > last ? beyond(last, last - 1) : asVec(points[index]);
    };

    auto steps = std::max(shape.curveSteps, 1);

    for (auto span = first; span < last; ++span)
    {
        auto position = [&](float t)
        {
            return catmullRom(
                at(span - 1), at(span), at(span + 1), at(span + 2), t);
        };

        auto count = span + 1 == last ? steps + 1 : steps;

        for (auto step = 0; step < count; ++step)
        {
            auto t = (float) step / (float) steps;
            auto p = step == 0       ? at(span)
                     : step == steps ? at(span + 1)
                                     : position(t);
            auto normal = outward((position(t + 0.01f) - position(t - 0.01f)) * 100.f);
            run.add({std::max(p.x, 0.f), p.y, normal, false});
        }
    }

    return run;
}

float lengthOf(const Vector<Ring>& run)
{
    auto sum = 0.f;

    for (auto i = 1; i < run.size(); ++i)
        sum += std::hypot(run[i].radius - run[i - 1].radius, run[i].y - run[i - 1].y);

    return sum;
}

Ring between(const Ring& a, const Ring& b, float amount)
{
    return {mixFloat(a.radius, b.radius, amount),
            mixFloat(a.y, b.y, amount),
            normalize(a.normal * (1.f - amount) + b.normal * amount),
            a.disc};
}

void trimEnd(Vector<Ring>& run, float distance)
{
    while (run.size() > 1)
    {
        auto last = run.back();
        auto& previous = run[run.size() - 2];
        auto step = std::hypot(last.radius - previous.radius, last.y - previous.y);

        if (step > distance)
        {
            auto end = between(last, previous, distance / step);
            end.disc = false;
            run.back() = end;
            return;
        }

        distance -= step;
        run.erase(run.end() - 1);
    }
}

void trimStart(Vector<Ring>& run, float distance)
{
    while (run.size() > 1)
    {
        auto& first = run[0];
        auto& next = run[1];
        auto step = std::hypot(next.radius - first.radius, next.y - first.y);

        if (step > distance)
        {
            run[0] = between(first, next, distance / step);
            return;
        }

        distance -= step;
        run.erase(run.begin());
    }
}

void addFillet(Vector<Ring>& rings, const Ring& a, const Vec2& corner, const Ring& b, int steps)
{
    auto turn = std::acos(std::clamp(dot(a.normal, b.normal), -1.f, 1.f));

    for (auto step = 1; step < steps; ++step)
    {
        auto t = (float) step / (float) steps;
        auto s = 1.f - t;
        auto p = Vec2 {a.radius, a.y} * (s * s) + corner * (2.f * s * t)
                 + Vec2 {b.radius, b.y} * (t * t);
        auto normal =
            turn < 1.e-3f
                ? a.normal
                : normalize(a.normal * std::sin(s * turn) + b.normal * std::sin(t * turn));
        rings.add({std::max(p.x, 0.f), p.y, normal, false});
    }
}

// The six sides of a cube: right, down and outward, the four walls first and
// in the order their textures join up.
struct CubeSide
{
    Vec3 right, down, out;
    Vec2 cell;
};

constexpr auto cubeSides = std::array {
    CubeSide {{1, 0, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0}},
    CubeSide {{0, 0, -1}, {0, -1, 0}, {1, 0, 0}, {1, 0}},
    CubeSide {{-1, 0, 0}, {0, -1, 0}, {0, 0, -1}, {2, 0}},
    CubeSide {{0, 0, 1}, {0, -1, 0}, {-1, 0, 0}, {3, 0}},
    CubeSide {{1, 0, 0}, {0, 0, 1}, {0, 1, 0}, {0, -1}},
    CubeSide {{1, 0, 0}, {0, 0, -1}, {0, -1, 0}, {0, 1}},
};

// A cube-sphere whose vertex in each unit direction is placed by the caller.
// strip and height are the texture's repeats across and down one side.
template <typename Place>
Primitive makeCubeSurface(int divisions, float strip, float height, Place&& place)
{
    auto primitive = Primitive {};
    divisions = std::max(divisions, 1);

    for (auto& side: cubeSides)
    {
        auto wall = side.out.y == 0.f;

        appendGrid(primitive,
                   divisions,
                   divisions,
                   [&](int column, int row)
                   {
                       auto s = (float) (2 * column - divisions) / (float) divisions;
                       auto t = (float) (2 * row - divisions) / (float) divisions;
                       auto even = [](float value)
                       {
                           return std::abs(value) == 1.f
                                      ? value
                                      : std::tan(value * 0.25f * pi);
                       };

                       auto toward = normalize(side.right * even(s)
                                               + side.down * even(t) + side.out);
                       auto vertex = Vertex {};
                       vertex.normal = toward;
                       vertex.position = place(toward);

                       auto v = side.cell.y + 0.5f + 0.5f * t;
                       auto cell = wall             ? v * height
                                   : side.out.y > 0 ? v * strip
                                                    : height + (v - 1.f) * strip;
                       vertex.uv0 = {(side.cell.x + 0.5f + 0.5f * s) * strip, cell};
                       return vertex;
                   });
    }

    return primitive;
}
} // namespace

Primitive makeRoundedBox(const RoundedBox& shape)
{
    auto half = shape.size * 0.5f;
    auto bevel = std::clamp(
        shape.bevel, 0.f, 0.49f * std::min({shape.size.x, shape.size.y, shape.size.z}));
    auto inner = Vec3 {half.x - bevel, half.y - bevel, half.z - bevel};
    auto rounded = bevel > 1.e-6f;
    auto arcSteps = rounded ? std::max(shape.bevelSegments, 1) : 0;
    auto flatSteps = std::max(shape.faceDivisions, 1);

    // Along a side: the angle round the bevel and the place on the flat.
    struct Step
    {
        float slope;
        float angle;
        float flat;
    };

    auto steps = Vector<Step> {};

    auto addArc = [&](int from, int to, float flat)
    {
        for (auto i = from; i <= to; ++i)
        {
            auto angle = 0.25f * pi * (float) i / (float) std::max(arcSteps, 1);
            auto slope = i == arcSteps    ? 1.f
                         : i == -arcSteps ? -1.f
                                          : std::tan(angle);
            steps.add({rounded ? slope : 0.f, rounded ? angle : 0.f, flat});
        }
    };

    addArc(-arcSteps, 0, -1.f);

    for (auto i = 1; i < flatSteps; ++i)
        steps.add({0.f, 0.f, 2.f * (float) i / (float) flatSteps - 1.f});

    addArc(0, arcSteps, 1.f);

    auto primitive = Primitive {};

    for (auto& side: cubeSides)
    {
        auto extent = [&](const Vec3& axis)
        {
            return std::abs(axis.x) * inner.x + std::abs(axis.y) * inner.y
                   + std::abs(axis.z) * inner.z;
        };

        auto width = extent(side.right);
        auto height = extent(side.down);
        auto arc = bevel * 0.25f * pi;

        appendGrid(
            primitive,
            steps.size() - 1,
            steps.size() - 1,
            [&](int column, int row)
            {
                auto& s = steps[column];
                auto& t = steps[row];
                auto vertex = Vertex {};
                vertex.normal =
                    normalize(side.right * s.slope + side.down * t.slope + side.out);
                vertex.position = side.right * (s.flat * width)
                                  + side.down * (t.flat * height)
                                  + side.out * extent(side.out) + vertex.normal * bevel;

                auto u = s.flat * width + s.angle * bevel;
                auto v = t.flat * height + t.angle * bevel;

                if (shape.uvPerMetre > 0.f)
                    vertex.uv0 = Vec2 {u, v} * shape.uvPerMetre;
                else
                    vertex.uv0 = {0.5f + 0.5f * u / (width + arc),
                                  0.5f + 0.5f * v / (height + arc)};

                return vertex;
            });
    }

    finish(primitive);
    return primitive;
}

Primitive makeSphere(const UvSphere& shape)
{
    auto revolution = Revolution {};
    auto rings = std::max(shape.rings, 2);

    for (auto i = 0; i <= rings; ++i)
    {
        auto angle = pi * (float) i / (float) rings;
        auto normal = i == 0       ? Vec2 {0, -1}
                      : i == rings ? Vec2 {0, 1}
                                   : Vec2 {std::sin(angle), -std::cos(angle)};
        revolution.rings.add(
            {shape.radius * normal.x, shape.radius * normal.y, normal, false});
    }

    revolution.segments = std::max(shape.segments, 3);
    revolution.uvPerMetre = shape.uvPerMetre;
    return revolution.make();
}

Primitive makeCubeSphere(const CubeSphere& shape)
{
    auto strip = wholeRepeats(twoPi * shape.radius, shape.uvPerMetre) / 4.f;

    if (shape.uvPerMetre <= 0.f)
        strip = 1.f;

    auto primitive = makeCubeSurface(shape.divisions,
                                     strip,
                                     strip,
                                     [&](const Vec3& toward)
                                     { return toward * shape.radius; });
    finish(primitive);
    return primitive;
}

Primitive makeCapsule(const Capsule& shape)
{
    auto revolution = Revolution {};
    auto straight = std::max(shape.height * 0.5f - shape.radius, 0.f);
    auto capRings = std::max(shape.capRings, 2);
    auto bodyRings = std::max(shape.bodyRings, 1);

    auto addCap = [&](float centre, float fromAngle)
    {
        for (auto i = 0; i <= capRings; ++i)
        {
            auto angle = fromAngle + halfPi * (float) i / (float) capRings;
            auto normal = Vec2 {std::cos(angle), std::sin(angle)};

            if (fromAngle < 0.f && i == 0)
                normal = {0, -1};
            else if (fromAngle >= 0.f && i == capRings)
                normal = {0, 1};

            revolution.rings.add({shape.radius * normal.x,
                                  centre + shape.radius * normal.y,
                                  normal,
                                  false});
        }
    };

    addCap(-straight, -halfPi);

    for (auto i = 1; i < bodyRings; ++i)
        revolution.rings.add({shape.radius,
                              straight * (2.f * (float) i / (float) bodyRings - 1.f),
                              {1, 0},
                              false});

    addCap(straight, 0.f);
    revolution.segments = std::max(shape.segments, 3);
    revolution.uvPerMetre = shape.uvPerMetre;
    return revolution.make();
}

Primitive makeCylinder(const Cylinder& shape)
{
    auto lathe = Lathe {.segments = shape.segments,
                        .curveSteps = 1,
                        .bevel = shape.bevel,
                        .bevelSegments = shape.bevelSegments,
                        .uvPerMetre = shape.uvPerMetre};
    auto half = shape.height * 0.5f;
    auto rings = std::max(shape.bodyRings, 1);

    if (shape.capped && shape.bottomRadius > 0.f)
        lathe.profile.add({0.f, -half, false});

    for (auto i = 0; i <= rings; ++i)
    {
        auto t = (float) i / (float) rings;
        lathe.profile.add({mixFloat(shape.bottomRadius, shape.topRadius, t),
                           mixFloat(-half, half, t),
                           i == 0 || i == rings});
    }

    if (shape.capped && shape.topRadius > 0.f)
        lathe.profile.add({0.f, half, false});

    return makeLathe(lathe);
}

Primitive makeTorus(const Torus& shape)
{
    auto primitive = Primitive {};
    auto segments = std::max(shape.segments, 3);
    auto sides = std::max(shape.sides, 3);
    auto across = wholeRepeats(twoPi * shape.radius, shape.uvPerMetre);
    auto around = wholeRepeats(twoPi * shape.tubeRadius, shape.uvPerMetre);

    appendGrid(primitive,
               segments,
               sides,
               [&](int column, int row)
               {
                   auto turn =
                       twoPi * (float) (column % segments) / (float) segments;
                   auto roll = -twoPi * (float) (row % sides) / (float) sides;
                   auto out = Vec3 {std::sin(turn), 0.f, std::cos(turn)};

                   auto vertex = Vertex {};
                   vertex.normal = out * std::cos(roll) + Vec3 {0, std::sin(roll), 0};
                   vertex.position = out * shape.radius + vertex.normal * shape.tubeRadius;
                   vertex.uv0 = {across * (float) column / (float) segments,
                                 around * (float) row / (float) sides};
                   return vertex;
               });

    finish(primitive);
    return primitive;
}

Primitive makeLathe(const Lathe& shape)
{
    auto revolution = Revolution {};
    auto& points = shape.profile;

    if (points.size() < 2)
        return {};

    auto runs = Vector<Vector<Ring>> {};
    auto corners = Vector<Vec2> {};
    auto first = 0;

    for (auto i = 1; i < points.size(); ++i)
    {
        if (!points[i].hard && i + 1 < points.size())
            continue;

        runs.add(makeRun(points, first, i, shape));
        corners.add(asVec(points[i]));
        first = i;
    }

    auto lengths = Vector<float> {};

    for (auto& run: runs)
        lengths.add(lengthOf(run));

    for (auto i = 0; i < runs.size(); ++i)
    {
        if (i > 0 && shape.bevel > 0.f)
        {
            auto cut = std::min(
                {shape.bevel, 0.45f * lengths[i - 1], 0.45f * lengths[i]});
            auto end = revolution.rings.back();
            trimStart(runs[i], cut);
            addFillet(revolution.rings,
                      end,
                      corners[i - 1],
                      runs[i][0],
                      std::max(shape.bevelSegments, 1));
        }

        if (i + 1 < runs.size() && shape.bevel > 0.f)
            trimEnd(runs[i],
                    std::min({shape.bevel, 0.45f * lengths[i], 0.45f * lengths[i + 1]}));

        for (auto& ring: runs[i])
            revolution.rings.add(ring);
    }

    revolution.segments = std::max(shape.segments, 3);
    revolution.uvPerMetre = shape.uvPerMetre;
    return revolution.make();
}

Primitive makeHeightGrid(const HeightGrid& shape)
{
    auto primitive = Primitive {};
    auto columns = std::max(shape.columns, 1);
    auto rows = std::max(shape.rows, 1);
    auto size = shape.maximum - shape.minimum;
    auto stepX = size.x / (float) columns;
    auto stepZ = size.y / (float) rows;

    appendGrid(primitive,
               columns,
               rows,
               [&](int column, int row)
               {
                   auto x = shape.minimum.x + stepX * (float) column;
                   auto z = shape.minimum.y + stepZ * (float) row;
                   auto dx = 0.5f * stepX;
                   auto dz = 0.5f * stepZ;

                   auto vertex = Vertex {};
                   vertex.position = {x, shape.height(x, z), z};
                   vertex.normal = normalize(Vec3 {
                       (shape.height(x - dx, z) - shape.height(x + dx, z)) / stepX,
                       1.f,
                       (shape.height(x, z - dz) - shape.height(x, z + dz)) / stepZ});
                   vertex.uv0 = shape.uvPerMetre > 0.f
                                    ? Vec2 {x, z} * shape.uvPerMetre
                                    : Vec2 {(float) column / (float) columns,
                                            (float) row / (float) rows};
                   return vertex;
               });

    computeTangents(primitive);
    updateBounds(primitive);
    return primitive;
}

Primitive makeRock(const Rock& shape)
{
    auto stream = Stream {shape.seed};
    auto offset = Vec3 {
        stream.range(-90, 90), stream.range(-90, 90), stream.range(-90, 90)};

    struct Cut
    {
        Vec3 toward;
        float distance;
    };

    auto cuts = Vector<Cut> {};

    for (auto i = 0; i < shape.cuts; ++i)
    {
        // Spread evenly, then jittered, so no side is left out.
        auto y = 1.f - 2.f * ((float) i + 0.5f) / (float) shape.cuts;
        auto ring = std::sqrt(std::max(0.f, 1.f - y * y));
        auto turn = 2.3999632f * (float) i;
        auto toward = Vec3 {ring * std::cos(turn), y, ring * std::sin(turn)};
        auto jitter =
            Vec3 {stream.range(-1, 1), stream.range(-1, 1), stream.range(-1, 1)};
        cuts.add({normalize(toward + jitter * 0.35f),
                  1.f - 2.f * shape.cutDepth * stream.range(0.35f, 1.f)});
    }

    auto power = 2.f / std::max(1.f - 0.85f * clamp01(shape.squareness), 0.1f);

    auto surface = [&](const Vec3& toward)
    {
        auto sum = std::pow(std::abs(toward.x), power)
                   + std::pow(std::abs(toward.y), power)
                   + std::pow(std::abs(toward.z), power);
        auto radius = std::pow(sum, -1.f / power);
        auto p = toward * shape.lumpFrequency + offset;

        // Pushing the noise around by itself breaks up its round blobs.
        auto pushed = p
                      + Vec3 {solidNoise(p * 1.7f, shape.seed + 11),
                              solidNoise(p * 1.7f, shape.seed + 12),
                              solidNoise(p * 1.7f, shape.seed + 13)}
                            * 0.35f;
        radius *= 1.f + 2.f * shape.lumps * solidFbm(pushed, shape.seed, 4);

        for (auto& cut: cuts)
        {
            auto facing = dot(toward, cut.toward);

            if (facing > 0.05f)
                radius = smoothMinimum(
                    radius, cut.distance / facing, 2.f * shape.edgeWear);
        }

        auto fine = toward * shape.grainFrequency + offset;
        auto ridges = 1.f - 2.f * std::abs(solidNoise(fine * 0.6f, shape.seed + 31));
        radius += 2.f * shape.grain
                  * (solidFbm(fine, shape.seed + 21, 3) + 0.35f * ridges);

        return toward * std::max(radius, 0.05f) * shape.size * 0.5f;
    };

    auto around = 0.5f * pi * (shape.size.x + shape.size.z) * 0.5f;
    auto strip = wholeRepeats(around * 2.f, shape.uvPerMetre) / 4.f;
    auto height = shape.uvPerMetre > 0.f
                      ? strip * 2.f * shape.size.y / (shape.size.x + shape.size.z)
                      : 1.f;

    if (shape.uvPerMetre <= 0.f)
        strip = 1.f;

    auto primitive = makeCubeSurface(shape.divisions, strip, height, surface);
    finish(primitive);
    recomputeNormals(primitive, shape.creaseDegrees);
    return primitive;
}
} // namespace Litho::Kit
