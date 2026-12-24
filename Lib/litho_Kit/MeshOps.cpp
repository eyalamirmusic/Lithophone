#include "MeshOps.h"

#include "Detail.h"

#include <map>
#include <vector>

namespace Litho::Kit
{
using namespace Detail;

namespace
{
int corner(const Primitive& primitive, int index)
{
    return (int) primitive.indices[index];
}

float angleBetween(const Vec3& a, const Vec3& b)
{
    return std::acos(std::clamp(dot(normalize(a), normalize(b)), -1.f, 1.f));
}

// normalize() gives up below a millionth, which small triangles' edge
// products go under.
Vec3 direction(const Vec3& value)
{
    auto largest =
        std::max({std::abs(value.x), std::abs(value.y), std::abs(value.z)});
    return largest > 0.f ? normalize(value * (1.f / largest)) : Vec3 {};
}

// Hands every group the vertices in it, as ranges of `members`.
struct GroupMembers
{
    explicit GroupMembers(const PositionGroups& positions)
        : first((std::size_t) positions.count + 1, 0)
        , members((std::size_t) positions.groups.size())
    {
        for (auto group: positions.groups)
            ++first[(std::size_t) group + 1];

        for (auto i = std::size_t {1}; i < first.size(); ++i)
            first[i] += first[i - 1];

        auto cursor = first;

        for (auto i = 0; i < positions.groups.size(); ++i)
            members[(std::size_t) cursor[(std::size_t) positions.groups[i]]++] = i;
    }

    template <typename Visit>
    void visit(int group, Visit&& visitMember) const
    {
        for (auto i = first[(std::size_t) group]; i < first[(std::size_t) group + 1];
             ++i)
            visitMember(members[(std::size_t) i]);
    }

    std::vector<int> first;
    std::vector<int> members;
};

void movePositions(Primitive& primitive,
                   const Vector<Vec3>& positions,
                   float creaseDegrees)
{
    for (auto i = 0; i < primitive.vertices.size(); ++i)
        primitive.vertices[i].position = positions[i];

    recomputeNormals(primitive, creaseDegrees);
    updateBounds(primitive);
}
} // namespace

void updateBounds(Primitive& primitive)
{
    primitive.bounds = {};

    for (auto& vertex: primitive.vertices)
        primitive.bounds.include(vertex.position);
}

void flipFacing(Primitive& primitive)
{
    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
        std::swap(primitive.indices[i + 1], primitive.indices[i + 2]);

    for (auto& vertex: primitive.vertices)
    {
        vertex.normal = -vertex.normal;
        vertex.tangent.w = -vertex.tangent.w;
    }
}

void transform(Primitive& primitive, const Mat4& matrix)
{
    auto normalMatrix = matrix.inverted().transposed();
    auto mirrored = matrix.linearDeterminant() < 0.f;

    for (auto& vertex: primitive.vertices)
    {
        vertex.position = transformPoint(matrix, vertex.position);
        vertex.normal = direction(transformDirection(normalMatrix, vertex.normal));

        auto along = transformDirection(matrix, vertex.tangent.xyz());
        along = direction(along - vertex.normal * dot(along, vertex.normal));
        vertex.tangent = {along.x,
                          along.y,
                          along.z,
                          mirrored ? -vertex.tangent.w : vertex.tangent.w};
    }

    if (mirrored)
        for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
            std::swap(primitive.indices[i + 1], primitive.indices[i + 2]);

    updateBounds(primitive);
}

void transform(Primitive& primitive, const TRS& placement)
{
    transform(
        primitive,
        Mat4::fromTRS(placement.translation, placement.rotation, placement.scale));
}

Primitive transformed(Primitive primitive, const TRS& placement)
{
    transform(primitive, placement);
    return primitive;
}

void append(Primitive& into, const Primitive& part)
{
    auto offset = (std::uint32_t) into.vertices.size();
    into.vertices.reserveAtLeast(into.vertices.size() + part.vertices.size());
    into.indices.reserveAtLeast(into.indices.size() + part.indices.size());

    for (auto& vertex: part.vertices)
        into.vertices.add(vertex);

    for (auto index: part.indices)
        into.indices.add(index + offset);

    into.bounds.include(part.bounds);
}

void displace(Primitive& primitive,
              const std::function<float(const Vertex&)>& amount,
              float creaseDegrees)
{
    auto positions = groupPositions(primitive.vertices);
    auto normals = std::vector<Vec3>((std::size_t) positions.count);
    auto amounts = std::vector<float>((std::size_t) positions.count);
    auto counts = std::vector<float>((std::size_t) positions.count);

    for (auto i = 0; i < primitive.vertices.size(); ++i)
    {
        auto group = (std::size_t) positions.groups[i];
        normals[group] += primitive.vertices[i].normal;
        amounts[group] += amount(primitive.vertices[i]);
        counts[group] += 1.f;
    }

    auto moved = Vector<Vec3> {};
    moved.reserveAtLeast(primitive.vertices.size());

    for (auto i = 0; i < primitive.vertices.size(); ++i)
    {
        auto group = (std::size_t) positions.groups[i];
        moved.add(primitive.vertices[i].position
                  + normalize(normals[group]) * (amounts[group] / counts[group]));
    }

    movePositions(primitive, moved, creaseDegrees);
}

void deform(Primitive& primitive,
            const std::function<Vec3(const Vertex&)>& place,
            float creaseDegrees)
{
    auto moved = Vector<Vec3> {};
    moved.reserveAtLeast(primitive.vertices.size());

    for (auto& vertex: primitive.vertices)
        moved.add(place(vertex));

    movePositions(primitive, moved, creaseDegrees);
}

void recomputeNormals(Primitive& primitive, float creaseDegrees)
{
    auto cornerCount = primitive.indices.size();
    auto positions = groupPositions(primitive.vertices);
    auto faceNormals = std::vector<Vec3>((std::size_t) cornerCount / 3);
    auto angles = std::vector<float>((std::size_t) cornerCount);
    auto cornerPositions = PositionGroups {.count = positions.count};
    cornerPositions.groups.reserveAtLeast(cornerCount);

    for (auto i = 0; i < cornerCount; ++i)
    {
        auto face = i / 3 * 3;
        auto here = primitive.vertices[corner(primitive, i)].position;
        auto next =
            primitive.vertices[corner(primitive, face + (i + 1) % 3)].position;
        auto last =
            primitive.vertices[corner(primitive, face + (i + 2) % 3)].position;

        cornerPositions.groups.add(positions.groups[corner(primitive, i)]);
        angles[(std::size_t) i] =
            angleBetween(direction(next - here), direction(last - here));

        if (i == face)
            faceNormals[(std::size_t) face / 3] =
                direction(cross(direction(next - here), direction(last - here)));
    }

    auto members = GroupMembers {cornerPositions};
    auto cosine =
        creaseDegrees >= 180.f
            ? -2.f
            : std::cos(eacp::Maths::radians(std::max(creaseDegrees, 0.f))) - 1.e-4f;

    auto vertices = Vector<Vertex> {};
    vertices.reserveAtLeast(primitive.vertices.size());
    auto indices = Vector<std::uint32_t> {};
    indices.reserveAtLeast(cornerCount);

    // The new vertices made from each old one, as a linked list.
    auto newest = std::vector<int>((std::size_t) primitive.vertices.size(), -1);
    auto older = std::vector<int> {};

    for (auto i = 0; i < cornerCount; ++i)
    {
        auto& own = faceNormals[(std::size_t) i / 3];
        auto sum = Vec3 {};

        members.visit(cornerPositions.groups[i],
                      [&](int other)
                      {
                          auto& face = faceNormals[(std::size_t) other / 3];

                          if (dot(own, face) >= cosine)
                              sum += face * angles[(std::size_t) other];
                      });

        auto normal = normalize(sum);

        if (length(normal) < 0.5f)
            normal = own;

        auto source = (std::size_t) corner(primitive, i);
        auto found = newest[source];

        while (found >= 0 && dot(vertices[found].normal, normal) < 0.99999f)
            found = older[(std::size_t) found];

        if (found < 0)
        {
            auto vertex = primitive.vertices[(int) source];
            vertex.normal = normal;
            found = vertices.size();
            vertices.add(vertex);
            older.push_back(newest[source]);
            newest[source] = found;
        }

        indices.add((std::uint32_t) found);
    }

    primitive.vertices = std::move(vertices);
    primitive.indices = std::move(indices);
    computeTangents(primitive);
}

void computeTangents(Primitive& primitive)
{
    auto count = primitive.vertices.size();
    auto along = std::vector<Vec3>((std::size_t) count);
    auto down = std::vector<Vec3>((std::size_t) count);

    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto& a = primitive.vertices[corner(primitive, i)];
        auto& b = primitive.vertices[corner(primitive, i + 1)];
        auto& c = primitive.vertices[corner(primitive, i + 2)];

        auto edge1 = b.position - a.position;
        auto edge2 = c.position - a.position;
        auto uv1 = b.uv0 - a.uv0;
        auto uv2 = c.uv0 - a.uv0;
        auto area = uv1.x * uv2.y - uv2.x * uv1.y;

        if (std::abs(area) < 1.e-14f)
            continue;

        auto sign = area < 0.f ? -1.f : 1.f;
        auto faceAlong = direction((edge1 * uv2.y - edge2 * uv1.y) * sign);
        auto faceDown = direction((edge2 * uv1.x - edge1 * uv2.x) * sign);

        for (auto k = 0; k < 3; ++k)
        {
            auto index = corner(primitive, i + k);
            auto& here = primitive.vertices[index].position;
            auto& next =
                primitive.vertices[corner(primitive, i + (k + 1) % 3)].position;
            auto& last =
                primitive.vertices[corner(primitive, i + (k + 2) % 3)].position;
            auto angle = angleBetween(direction(next - here), direction(last - here));

            along[(std::size_t) index] += faceAlong * angle;
            down[(std::size_t) index] += faceDown * angle;
        }
    }

    auto signs = std::vector<float>((std::size_t) count, 1.f);

    for (auto i = 0; i < count; ++i)
    {
        auto& normal = primitive.vertices[i].normal;
        auto& tangent = along[(std::size_t) i];
        auto& bitangent = down[(std::size_t) i];
        tangent = direction(tangent - normal * dot(tangent, normal));

        if (length(tangent) < 0.5f)
            tangent = length(bitangent) > 0.f
                          ? direction(cross(bitangent, normal) * -1.f)
                          : anyPerpendicular(normal);

        if (length(tangent) < 0.5f)
            tangent = anyPerpendicular(normal);

        signs[(std::size_t) i] =
            dot(cross(normal, tangent), bitangent) > 0.f ? -1.f : 1.f;
    }

    // Both sides of a UV seam take the same tangent, or it would show.
    auto positions = groupPositions(primitive.vertices);
    auto members = GroupMembers {positions};

    for (auto i = 0; i < count; ++i)
    {
        auto& vertex = primitive.vertices[i];
        auto& own = along[(std::size_t) i];
        auto sum = Vec3 {};

        members.visit(positions.groups[i],
                      [&](int other)
                      {
                          if (signs[(std::size_t) other] == signs[(std::size_t) i]
                              && dot(primitive.vertices[other].normal, vertex.normal)
                                     > 0.95f
                              && dot(along[(std::size_t) other], own) > 0.7f)
                              sum += along[(std::size_t) other];
                      });

        auto tangent =
            direction(sum - vertex.normal * dot(sum, vertex.normal));
        vertex.tangent = {tangent.x, tangent.y, tangent.z, signs[(std::size_t) i]};
    }
}

void projectPlanar(Primitive& primitive, const Vec3& axis, float uvPerMetre)
{
    auto normal = direction(axis);
    auto right = std::abs(normal.y) > 0.99f ? Vec3 {1, 0, 0}
                                            : normalize(cross({0, 1, 0}, normal));
    auto up = cross(normal, right);

    for (auto& vertex: primitive.vertices)
        vertex.uv0 = Vec2 {dot(vertex.position, right), -dot(vertex.position, up)}
                     * uvPerMetre;

    computeTangents(primitive);
}

void projectBox(Primitive& primitive, float uvPerMetre)
{
    auto vertices = Vector<Vertex> {};
    auto indices = Vector<std::uint32_t> {};
    auto copies = std::vector<std::array<int, 6>>(
        (std::size_t) primitive.vertices.size(), {-1, -1, -1, -1, -1, -1});

    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto& a = primitive.vertices[corner(primitive, i)];
        auto& b = primitive.vertices[corner(primitive, i + 1)];
        auto& c = primitive.vertices[corner(primitive, i + 2)];

        // Averaged normals keep neighbouring triangles on one side together.
        auto normal = a.normal + b.normal + c.normal;
        auto axis = 2;

        if (std::abs(normal.x) > std::abs(normal.y)
            && std::abs(normal.x) > std::abs(normal.z))
            axis = 0;
        else if (std::abs(normal.y) > std::abs(normal.z))
            axis = 1;

        auto positive = normal[axis] >= 0.f;
        auto side = axis * 2 + (positive ? 0 : 1);
        auto sign = positive ? 1.f : -1.f;

        for (auto k = 0; k < 3; ++k)
        {
            auto source = corner(primitive, i + k);
            auto& copy = copies[(std::size_t) source][(std::size_t) side];

            if (copy < 0)
            {
                auto vertex = primitive.vertices[source];
                auto& p = vertex.position;

                if (axis == 0)
                    vertex.uv0 = Vec2 {-p.z * sign, -p.y} * uvPerMetre;
                else if (axis == 1)
                    vertex.uv0 = Vec2 {p.x, p.z * sign} * uvPerMetre;
                else
                    vertex.uv0 = Vec2 {p.x * sign, -p.y} * uvPerMetre;

                copy = vertices.size();
                vertices.add(vertex);
            }

            indices.add((std::uint32_t) copy);
        }
    }

    primitive.vertices = std::move(vertices);
    primitive.indices = std::move(indices);
    computeTangents(primitive);
}

void projectCylindrical(Primitive& primitive, float uvPerMetre)
{
    auto radius = 0.f;

    for (auto& vertex: primitive.vertices)
        radius += std::hypot(vertex.position.x, vertex.position.z);

    radius /= (float) std::max(primitive.vertices.size(), 1);
    auto repeats = wholeRepeats(twoPi * radius, uvPerMetre);

    auto turnOf = [](const Vec3& p) { return std::atan2(p.x, p.z) / twoPi; };

    auto vertices = Vector<Vertex> {};
    auto indices = Vector<std::uint32_t> {};
    auto copies = std::map<std::pair<int, int>, int> {};

    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto turns = std::array<float, 3> {};
        auto onAxis = std::array<bool, 3> {};
        auto reference = 0.f;

        for (auto k = std::size_t {0}; k < 3; ++k)
        {
            auto& p = primitive.vertices[corner(primitive, i + (int) k)].position;
            onAxis[k] = std::hypot(p.x, p.z) < radius * 1.e-4f;
            turns[k] = turnOf(p);

            if (!onAxis[k])
                reference = turns[k];
        }

        auto sum = 0.f;
        auto counted = 0.f;

        for (auto k = std::size_t {0}; k < 3; ++k)
        {
            if (onAxis[k])
                continue;

            turns[k] -= std::round(turns[k] - reference);
            sum += turns[k];
            counted += 1.f;
        }

        for (auto k = std::size_t {0}; k < 3; ++k)
        {
            auto source = corner(primitive, i + (int) k);
            auto turn = onAxis[k] ? sum / std::max(counted, 1.f) : turns[k];
            auto key = std::pair {source, (int) std::lround(turn * 1.e6f)};
            auto [place, isNew] = copies.try_emplace(key, vertices.size());

            if (isNew)
            {
                auto vertex = primitive.vertices[source];
                vertex.uv0 = {turn * repeats, -vertex.position.y * uvPerMetre};
                vertices.add(vertex);
            }

            indices.add((std::uint32_t) place->second);
        }
    }

    primitive.vertices = std::move(vertices);
    primitive.indices = std::move(indices);
    computeTangents(primitive);
}

void setColour(Primitive& primitive, const Vec4& colour)
{
    for (auto& vertex: primitive.vertices)
        vertex.colour = colour;
}

void multiplyColour(Primitive& primitive, const Vec4& colour)
{
    for (auto& vertex: primitive.vertices)
        vertex.colour = vertex.colour * colour;
}

void multiplyColour(Primitive& primitive,
                    const std::function<Vec4(const Vertex&)>& colour)
{
    for (auto& vertex: primitive.vertices)
        vertex.colour = vertex.colour * colour(vertex);
}

void weld(Primitive& primitive)
{
    EACPModels::weldMatchingVertices(primitive);
}

void removeUnusedVertices(Primitive& primitive)
{
    auto places = std::vector<int>((std::size_t) primitive.vertices.size(), -1);

    for (auto index: primitive.indices)
        places[index] = 0;

    auto vertices = Vector<Vertex> {};
    vertices.reserveAtLeast(primitive.vertices.size());

    for (auto i = 0; i < primitive.vertices.size(); ++i)
    {
        if (places[(std::size_t) i] < 0)
            continue;

        places[(std::size_t) i] = vertices.size();
        vertices.add(primitive.vertices[i]);
    }

    for (auto& index: primitive.indices)
        index = (std::uint32_t) places[index];

    primitive.vertices = std::move(vertices);
}

Triangles collisionTriangles(const Primitive& primitive)
{
    auto positions = groupPositions(primitive.vertices);
    auto result = Triangles {};
    result.points.resize(positions.count, Vec3 {});

    for (auto i = 0; i < primitive.vertices.size(); ++i)
        result.points[positions.groups[i]] = primitive.vertices[i].position;

    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto a = (std::uint32_t) positions.groups[corner(primitive, i)];
        auto b = (std::uint32_t) positions.groups[corner(primitive, i + 1)];
        auto c = (std::uint32_t) positions.groups[corner(primitive, i + 2)];

        if (a != b && b != c && c != a)
            result.indices.add({a, b, c});
    }

    return result;
}

Vector<Vec3> hullPoints(const Primitive& primitive, int maxPoints)
{
    auto points = collisionTriangles(primitive).points;
    auto result = Vector<Vec3> {};

    if (points.size() <= maxPoints)
        return points;

    auto taken = std::vector<bool>((std::size_t) points.size(), false);
    auto size = primitive.bounds.size();
    auto stretch = Vec3 {1.f / std::max(size.x, 1.e-6f),
                         1.f / std::max(size.y, 1.e-6f),
                         1.f / std::max(size.z, 1.e-6f)};

    auto take = [&](const Vec3& toward)
    {
        auto best = 0;

        for (auto i = 1; i < points.size(); ++i)
            if (dot(points[i], toward) > dot(points[best], toward))
                best = i;

        if (!taken[(std::size_t) best])
        {
            taken[(std::size_t) best] = true;
            result.add(points[best]);
        }
    };

    for (auto axis = 0; axis < 3; ++axis)
    {
        auto toward = Vec3 {};
        toward[axis] = 1.f;
        take(toward);
        take(-toward);
    }

    // Directions spread by the golden angle, more of them than points since
    // several find the same corner.
    auto directions = maxPoints * 6;

    for (auto i = 0; i < directions && result.size() < maxPoints; ++i)
    {
        auto shuffled = (int) ((long long) i * 7919 % directions);
        auto y = 1.f - 2.f * ((float) shuffled + 0.5f) / (float) directions;
        auto ring = std::sqrt(std::max(0.f, 1.f - y * y));
        auto turn = 2.3999632f * (float) shuffled;
        take(Vec3 {ring * std::cos(turn), y, ring * std::sin(turn)} * stretch);
    }

    return result;
}

MeshReport inspect(const Primitive& primitive)
{
    auto report = MeshReport {};
    auto count = primitive.vertices.size();
    report.indicesValid = primitive.indices.size() % 3 == 0;

    for (auto index: primitive.indices)
        report.indicesValid = report.indicesValid && index < (std::uint32_t) count;

    if (!report.indicesValid)
        return report;

    for (auto& vertex: primitive.vertices)
    {
        auto tangent = vertex.tangent.xyz();

        if (!(std::abs(length(vertex.normal) - 1.f) < 1.e-3f))
            ++report.badNormals;

        if (!(std::abs(length(tangent) - 1.f) < 1.e-3f)
            || !(std::abs(dot(tangent, vertex.normal)) < 2.e-3f)
            || std::abs(vertex.tangent.w) != 1.f)
            ++report.badTangents;
    }

    auto triangles = collisionTriangles(primitive);
    report.degenerateTriangles =
        (primitive.indices.size() - triangles.indices.size()) / 3;

    auto edges = std::map<std::pair<std::uint32_t, std::uint32_t>, int> {};
    auto centre = primitive.bounds.centre();
    auto volume = 0.0;

    for (auto i = 0; i + 2 < triangles.indices.size(); i += 3)
    {
        auto a = triangles.indices[i];
        auto b = triangles.indices[i + 1];
        auto c = triangles.indices[i + 2];
        auto pa = triangles.points[(int) a] - centre;
        auto pb = triangles.points[(int) b] - centre;
        auto pc = triangles.points[(int) c] - centre;

        if (length(cross(direction(pb - pa), direction(pc - pa))) < 1.e-5f)
            ++report.degenerateTriangles;

        volume += (double) dot(pa, cross(pb, pc)) / 6.0;
        ++edges[{a, b}];
        ++edges[{b, c}];
        ++edges[{c, a}];
    }

    for (auto& [edge, uses]: edges)
    {
        auto back = edges.find({edge.second, edge.first});

        if (uses != 1 || back == edges.end() || back->second != 1)
            ++report.openEdges;
    }

    report.volume = (float) volume;
    return report;
}
} // namespace Litho::Kit
