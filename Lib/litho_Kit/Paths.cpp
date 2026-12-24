#include "Detail.h"
#include "MeshOps.h"
#include "Shapes.h"

namespace Litho::Kit
{
using namespace Detail;

namespace
{
constexpr auto hardSectionDegrees = 40.f;

// A cross-section corner; hard corners appear twice, once per side.
struct SectionPoint
{
    Vec2 place;
    Vec2 normal;
    float share = 0.f;
};

struct Hoop
{
    Vec3 centre, right, up, along;
    float radius = 0.f;

    // The normal's parts away from and along the path.
    float outward = 1.f;
    float forward = 0.f;
    float distance = 0.f;
};

// Counter-clockwise, closed by a copy of the first point.
Vector<SectionPoint> outlinePoints(const Vector<Vec2>& outline, float smoothDegrees)
{
    auto points = Vector<SectionPoint> {};
    auto count = outline.size();
    auto cosine = std::cos(eacp::Maths::radians(smoothDegrees));
    auto distance = 0.f;

    auto edgeNormal = [&](int edge)
    {
        auto along = outline[wrapped(edge + 1, count)] - outline[wrapped(edge, count)];
        auto size = std::max(length(along), 1.e-12f);
        return Vec2 {along.y / size, -along.x / size};
    };

    auto cornerNormal = [&](int corner, int edge)
    {
        auto before = edgeNormal(corner - 1);
        auto after = edgeNormal(corner);
        return dot(before, after) >= cosine ? normalize(before + after)
                                            : edgeNormal(edge);
    };

    for (auto edge = 0; edge < count; ++edge)
    {
        auto next = wrapped(edge + 1, count);
        points.add({outline[edge], cornerNormal(edge, edge), distance});
        distance += length(outline[next] - outline[edge]);
        points.add({outline[next], cornerNormal(edge + 1, edge), distance});
    }

    return points;
}

float finishShares(Vector<SectionPoint>& points)
{
    auto total = points.back().share;

    for (auto& point: points)
        point.share /= std::max(total, 1.e-12f);

    return total;
}

Vector<SectionPoint> sectionOf(const Sweep& shape, float& perimeter)
{
    if (!shape.section.empty())
    {
        auto points = outlinePoints(shape.section, hardSectionDegrees);
        perimeter = finishShares(points);
        return points;
    }

    auto points = Vector<SectionPoint> {};
    auto sides = std::max(shape.sides, 3);

    for (auto i = 0; i <= sides; ++i)
    {
        auto turn = twoPi * (float) (i % sides) / (float) sides;
        auto out = Vec2 {std::cos(turn), std::sin(turn)};
        points.add({out, out, (float) i / (float) sides});
    }

    perimeter = twoPi;
    return points;
}

float curve(float a, float b, float c, float d, float t)
{
    auto slope0 = 0.5f * (c - a);
    auto slope1 = 0.5f * (d - b);
    auto s = 1.f - t;
    return s * s * ((1.f + 2.f * t) * b + t * slope0)
           + t * t * ((3.f - 2.f * t) * c - s * slope1);
}

Vector<Hoop> hoopsAlong(const Sweep& shape)
{
    auto& path = shape.path;
    auto count = path.size();
    auto spans = shape.closed ? count : count - 1;
    auto steps = std::max(shape.stepsPerSpan, 1);

    auto at = [&](int index) -> PathPoint
    {
        if (shape.closed)
            return path[wrapped(index, count)];

        auto point = path[std::clamp(index, 0, count - 1)];

        if (index < 0)
            point.position = path[0].position * 2.f - path[1].position;
        else if (index >= count)
            point.position =
                path[count - 1].position * 2.f - path[count - 2].position;

        return point;
    };

    auto hoops = Vector<Hoop> {};
    auto twists = Vector<float> {};

    for (auto i = 0; i <= spans * steps; ++i)
    {
        auto span = std::min(i / steps, spans - 1);
        auto t = (float) (i - span * steps) / (float) steps;
        auto a = at(span - 1);
        auto b = at(span);
        auto c = at(span + 1);
        auto d = at(span + 2);

        auto position = [&](float s)
        {
            return catmullRom(a.position, b.position, c.position, d.position, s);
        };

        auto hoop = Hoop {};
        hoop.centre = t == 0.f   ? b.position
                      : t == 1.f ? c.position
                                 : position(t);
        hoop.along = normalize((position(t + 0.01f) - position(t - 0.01f)) * 1000.f);
        hoop.radius =
            std::max(curve(a.radius, b.radius, c.radius, d.radius, t), 0.f);
        twists.add(curve(a.twist, b.twist, c.twist, d.twist, t));

        if (i > 0)
            hoop.distance =
                hoops.back().distance + length(hoop.centre - hoops.back().centre);

        hoops.add(hoop);
    }

    auto last = hoops.size() - 1;
    auto start = shape.up - hoops[0].along * dot(shape.up, hoops[0].along);
    hoops[0].right = length(start) > 1.e-4f ? normalize(start)
                                            : anyPerpendicular(hoops[0].along);

    // Rotation-minimising frames by double reflection.
    for (auto i = 1; i <= last; ++i)
    {
        auto& from = hoops[i - 1];
        auto& to = hoops[i];
        auto chord = normalize((to.centre - from.centre) * 1000.f);
        auto right = from.right - chord * (2.f * dot(chord, from.right));
        auto along = from.along - chord * (2.f * dot(chord, from.along));
        auto turn = to.along - along;

        if (length(turn) > 1.e-5f)
        {
            turn = normalize(turn * 1000.f);
            right = right - turn * (2.f * dot(turn, right));
        }

        to.right = normalize(right - to.along * dot(right, to.along));
    }

    auto correction = 0.f;

    if (shape.closed)
    {
        auto& first = hoops[0];
        auto up = cross(first.along, first.right);
        correction = -std::atan2(dot(hoops[last].right, up),
                                 dot(hoops[last].right, first.right));
    }

    for (auto i = 0; i <= last; ++i)
    {
        auto& hoop = hoops[i];
        auto twist = twists[i] + correction * (float) i / (float) last;
        auto up = cross(hoop.along, hoop.right);
        hoop.right = hoop.right * std::cos(twist) + up * std::sin(twist);
        hoop.up = cross(hoop.along, hoop.right);

        auto before = shape.closed && i == 0 ? last - 1 : std::max(i - 1, 0);
        auto after = shape.closed && i == last ? 1 : std::min(i + 1, last);
        auto run = length(hoop.centre - hoops[before].centre)
                   + length(hoops[after].centre - hoop.centre);
        auto rise = hoops[after].radius - hoops[before].radius;
        auto normal = normalize(Vec2 {run, -rise} * (1.f / std::max(run, 1.e-9f)));
        hoop.outward = normal.x;
        hoop.forward = normal.y;
    }

    if (shape.closed)
    {
        auto distance = hoops[last].distance;
        hoops[last] = hoops[0];
        hoops[last].distance = distance;
    }

    return hoops;
}

void addRoundEnds(Vector<Hoop>& hoops, int steps)
{
    auto dome = [&](const Hoop& end, float side)
    {
        auto rings = Vector<Hoop> {};

        for (auto i = 1; i <= steps; ++i)
        {
            auto angle = halfPi * (float) i / (float) steps;
            auto ring = end;
            ring.outward = i == steps ? 0.f : std::cos(angle);
            ring.forward = side * std::sin(angle);
            ring.radius = end.radius * ring.outward;
            ring.centre = end.centre + end.along * (end.radius * ring.forward);
            ring.distance = end.distance + side * angle * end.radius;
            rings.add(ring);
        }

        return rings;
    };

    auto start = dome(hoops.front(), -1.f);
    auto finishRings = dome(hoops.back(), 1.f);
    auto all = Vector<Hoop> {};

    for (auto i = start.size() - 1; i >= 0; --i)
        all.add(start[i]);

    for (auto& hoop: hoops)
        all.add(hoop);

    for (auto& hoop: finishRings)
        all.add(hoop);

    hoops = std::move(all);
}

float turnOf(const Vec2& a, const Vec2& b, const Vec2& c)
{
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}
} // namespace

Primitive makeSweep(const Sweep& shape)
{
    if (shape.path.size() < (shape.closed ? 3 : 2))
        return {};

    auto perimeter = 0.f;
    auto section = sectionOf(shape, perimeter);
    auto hoops = hoopsAlong(shape);
    auto first = hoops.front();
    auto last = hoops.back();
    auto averageRadius = 0.f;

    for (auto& hoop: hoops)
        averageRadius += hoop.radius / (float) hoops.size();

    if (!shape.closed && shape.ends == PathEnds::Round)
        addRoundEnds(hoops, std::max(section.size() / 4, 3));

    auto around = wholeRepeats(perimeter * averageRadius, shape.uvPerMetre);
    auto lengthwise = shape.uvPerMetre > 0.f ? shape.uvPerMetre
                                             : 1.f / std::max(last.distance, 1.e-6f);

    if (shape.closed)
        lengthwise = wholeRepeats(last.distance, shape.uvPerMetre) / last.distance;

    auto primitive = Primitive {};
    auto columns = section.size() - 1;

    auto place = [](const Hoop& hoop, const Vec2& point)
    {
        return hoop.centre
               + (hoop.right * point.x + hoop.up * point.y) * hoop.radius;
    };

    auto rows = hoops.size() - 1;

    appendGrid(primitive,
               columns,
               rows,
               [&](int column, int row)
               {
                   auto& hoop = hoops[row];
                   auto& point = section[columns - column];
                   auto share = 1.f - point.share;

                   // Each triangle at a closed tip gets its own slice's middle.
                   if (hoop.radius <= 0.f && section.size() > 1)
                       share += (row == 0 ? 0.5f : -0.5f) / (float) columns;

                   auto out = hoop.right * point.normal.x + hoop.up * point.normal.y;
                   auto vertex = Vertex {};
                   vertex.position = place(hoop, point.place);
                   vertex.normal =
                       normalize(out * hoop.outward + hoop.along * hoop.forward);
                   vertex.uv0 = {share * around, hoop.distance * lengthwise};
                   return vertex;
               });

    auto addCap = [&](const Hoop& hoop, float side)
    {
        auto scale =
            shape.uvPerMetre > 0.f ? shape.uvPerMetre * hoop.radius : 0.5f;
        auto centre = shape.uvPerMetre > 0.f ? 0.f : 0.5f;

        appendGrid(primitive,
                   columns,
                   1,
                   [&](int column, int row)
                   {
                       auto& point = section[side > 0.f ? column : columns - column];
                       auto spot = row == 0 ? Vec2 {} : point.place;
                       auto vertex = Vertex {};
                       vertex.position = place(hoop, spot);
                       vertex.normal = hoop.along * side;
                       vertex.uv0 = {centre + spot.x * scale * side,
                                     centre - spot.y * scale};
                       return vertex;
                   });
    };

    if (!shape.closed && shape.ends == PathEnds::Flat)
    {
        addCap(first, -1.f);
        addCap(last, 1.f);
    }

    finish(primitive);
    return primitive;
}

Vector<std::uint32_t> triangulate(const Vector<Vec2>& outline)
{
    auto left = Vector<int> {};
    auto indices = Vector<std::uint32_t> {};

    for (auto i = 0; i < outline.size(); ++i)
        left.add(i);

    auto isEar = [&](int a, int b, int c)
    {
        if (turnOf(outline[a], outline[b], outline[c]) <= 0.f)
            return false;

        for (auto other: left)
        {
            if (other == a || other == b || other == c)
                continue;

            auto& p = outline[other];

            if (turnOf(outline[a], outline[b], p) >= 0.f
                && turnOf(outline[b], outline[c], p) >= 0.f
                && turnOf(outline[c], outline[a], p) >= 0.f)
                return false;
        }

        return true;
    };

    // Of the ears, the one with the widest smallest angle: fewer slivers.
    auto quality = [&](int a, int b, int c)
    {
        auto ab = length(outline[b] - outline[a]);
        auto bc = length(outline[c] - outline[b]);
        auto ca = length(outline[a] - outline[c]);
        auto longest = std::max({ab, bc, ca, 1.e-12f});
        return turnOf(outline[a], outline[b], outline[c]) / (longest * longest);
    };

    while (left.size() > 3)
    {
        auto best = -1;
        auto bestQuality = -1.f;
        auto count = left.size();

        for (auto i = 0; i < count; ++i)
        {
            auto a = left[wrapped(i - 1, count)];
            auto b = left[i];
            auto c = left[wrapped(i + 1, count)];
            auto score = quality(a, b, c);

            if (score > bestQuality && isEar(a, b, c))
            {
                best = i;
                bestQuality = score;
            }
        }

        // Only a self-crossing or fully collinear outline has no ear.
        if (best < 0)
            return indices;

        indices.add({(std::uint32_t) left[wrapped(best - 1, count)],
                     (std::uint32_t) left[best],
                     (std::uint32_t) left[wrapped(best + 1, count)]});
        left.erase(left.begin() + best);
    }

    if (left.size() == 3)
        indices.add({(std::uint32_t) left[0],
                     (std::uint32_t) left[1],
                     (std::uint32_t) left[2]});

    return indices;
}

Primitive makeExtrusion(const Extrusion& shape)
{
    auto primitive = Primitive {};
    auto count = shape.outline.size();

    if (count < 3)
        return primitive;

    auto bevel = std::clamp(shape.bevel, 0.f, shape.depth * 0.49f);
    auto steps = bevel > 0.f ? std::max(shape.bevelSegments, 1) : 0;
    auto half = shape.depth * 0.5f;

    auto edgeNormal = [&](int edge)
    {
        auto along =
            shape.outline[wrapped(edge + 1, count)] - shape.outline[wrapped(edge, count)];
        auto size = std::max(length(along), 1.e-12f);
        return Vec2 {along.y / size, -along.x / size};
    };

    // How far each corner moves per metre the walls move in.
    auto mitres = Vector<Vec2> {};

    for (auto i = 0; i < count; ++i)
    {
        auto before = edgeNormal(i - 1);
        auto after = edgeNormal(i);
        auto middle = normalize(before + after);
        mitres.add(middle / std::max(dot(middle, after), 0.35f));
    }

    auto inset = [&](int corner, float amount)
    { return shape.outline[corner] - mitres[corner] * amount; };

    // From the front face over its bevel, down the wall and round the back.
    struct Layer
    {
        float inset, z, outward, forward, distance;
    };

    auto layers = Vector<Layer> {};

    auto addBevel = [&](float side)
    {
        for (auto i = 0; i <= steps; ++i)
        {
            auto angle = steps == 0 ? 0.f
                         : side > 0 ? halfPi * (1.f - (float) i / (float) steps)
                                    : halfPi * (float) i / (float) steps;
            auto layer = Layer {bevel * (1.f - std::cos(angle)),
                                side * (half - bevel + bevel * std::sin(angle)),
                                std::cos(angle),
                                side * std::sin(angle),
                                0.f};

            if (!layers.empty())
                layer.distance =
                    layers.back().distance
                    + std::hypot(layer.inset - layers.back().inset,
                                 layer.z - layers.back().z);

            layers.add(layer);
        }
    };

    addBevel(1.f);
    addBevel(-1.f);

    auto section = outlinePoints(shape.outline, shape.smoothDegrees);
    auto perimeter = finishShares(section);
    auto around = wholeRepeats(perimeter, shape.uvPerMetre);
    auto across =
        shape.uvPerMetre > 0.f ? shape.uvPerMetre : 1.f / layers.back().distance;

    for (auto edge = 0; edge < count; ++edge)
    {
        appendGrid(primitive,
                   1,
                   layers.size() - 1,
                   [&](int column, int row)
                   {
                       auto& point = section[edge * 2 + column];
                       auto& layer = layers[row];
                       auto place = inset(wrapped(edge + column, count), layer.inset);
                       auto vertex = Vertex {};
                       vertex.position = {place.x, place.y, layer.z};
                       vertex.normal = {point.normal.x * layer.outward,
                                        point.normal.y * layer.outward,
                                        layer.forward};
                       vertex.uv0 = {point.share * around, layer.distance * across};
                       return vertex;
                   });
    }

    auto face = Vector<Vec2> {};
    auto bounds = Bounds {};

    for (auto i = 0; i < count; ++i)
    {
        face.add(inset(i, bevel));
        bounds.include(Vec3 {shape.outline[i].x, shape.outline[i].y, 0.f});
    }

    auto triangles = triangulate(face);
    auto size = std::max({bounds.size().x, bounds.size().y, 1.e-6f});
    auto centre = bounds.centre();

    for (auto side: {1.f, -1.f})
    {
        auto first = (std::uint32_t) primitive.vertices.size();

        for (auto& place: face)
        {
            auto vertex = Vertex {};
            vertex.position = {place.x, place.y, side * half};
            vertex.normal = {0.f, 0.f, side};
            vertex.uv0 = shape.uvPerMetre > 0.f
                             ? Vec2 {place.x * side, -place.y} * shape.uvPerMetre
                             : Vec2 {0.5f + (place.x - centre.x) * side / size,
                                     0.5f - (place.y - centre.y) / size};
            primitive.vertices.add(vertex);
        }

        for (auto i = 0; i + 2 < triangles.size(); i += 3)
        {
            auto second = side > 0.f ? i + 1 : i + 2;
            auto third = side > 0.f ? i + 2 : i + 1;
            primitive.indices.add({first + triangles[i],
                                   first + triangles[second],
                                   first + triangles[third]});
        }
    }

    finish(primitive);
    return primitive;
}
} // namespace Litho::Kit
