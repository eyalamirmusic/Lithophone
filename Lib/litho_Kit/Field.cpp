#include "Field.h"

#include "Detail.h"

#include <limits>
#include <vector>

namespace Litho::Kit
{
using namespace Detail;

namespace
{
int downCells(const NoiseShape& shape)
{
    return std::max(shape.cellsDown > 0 ? shape.cellsDown : shape.cells, 1);
}

// A unit gradient per lattice point, looked up instead of hashed per texel.
struct GradientLattice
{
    GradientLattice(int acrossToUse, int downToUse, std::uint32_t seed)
        : across(acrossToUse)
        , down(downToUse)
        , gradients((std::size_t) across * (std::size_t) down)
    {
        for (auto y = 0; y < down; ++y)
        {
            for (auto x = 0; x < across; ++x)
            {
                auto turn = twoPi * unit(cellHash(x, y, 0, seed));
                gradients[(std::size_t) (y * across + x)] = {std::cos(turn),
                                                             std::sin(turn)};
            }
        }
    }

    const Vec2& gradient(int x, int y) const
    {
        return gradients[(std::size_t) (y * across + x)];
    }

    int across;
    int down;
    std::vector<Vec2> gradients;
};

float quintic(float t)
{
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}

// Adds shape(noise) * weight to every texel, noise being within -1..1.
template <typename Shape>
void addOctave(
    Field& field, const GradientLattice& lattice, float weight, const Shape& shape)
{
    auto size = field.size;

    parallelRanges(
        size,
        [&](int begin, int end)
        {
            for (auto row = begin; row < end; ++row)
            {
                auto y = ((float) row + 0.5f) / (float) size * (float) lattice.down;
                auto top = (int) y;
                auto bottom = top + 1 == lattice.down ? 0 : top + 1;
                auto dy = y - (float) top;
                auto fadeY = quintic(dy);
                auto* values = &field.at(0, row);

                for (auto column = 0; column < size; ++column)
                {
                    auto x = ((float) column + 0.5f) / (float) size
                             * (float) lattice.across;
                    auto left = (int) x;
                    auto right = left + 1 == lattice.across ? 0 : left + 1;
                    auto dx = x - (float) left;
                    auto fadeX = quintic(dx);

                    auto reach = [](const Vec2& g, float px, float py)
                    { return g.x * px + g.y * py; };

                    auto upper =
                        mixFloat(reach(lattice.gradient(left, top), dx, dy),
                                 reach(lattice.gradient(right, top), dx - 1.f, dy),
                                 fadeX);
                    auto lower = mixFloat(
                        reach(lattice.gradient(left, bottom), dx, dy - 1.f),
                        reach(lattice.gradient(right, bottom), dx - 1.f, dy - 1.f),
                        fadeX);

                    values[column] +=
                        weight * shape(1.41421f * mixFloat(upper, lower, fadeY));
                }
            }
        },
        8);
}

template <typename Shape>
Field octaves(int size, const NoiseShape& settings, const Shape& shape)
{
    auto field = Field(size);
    auto weight = 1.f;
    auto total = 0.f;
    auto across = std::max(settings.cells, 1);
    auto down = downCells(settings);

    for (auto octave = 0; octave < std::max(settings.octaves, 1); ++octave)
    {
        // Finer than two texels a cell is only aliasing.
        if (octave > 0 && std::max(across, down) > size / 2)
            break;

        addOctave(field,
                  GradientLattice {
                      across, down, settings.seed * 131U + (std::uint32_t) octave},
                  weight,
                  shape);
        total += weight;
        weight *= settings.gain;
        across *= 2;
        down *= 2;
    }

    for (auto& value: field.values)
        value /= total;

    return field;
}

template <typename T>
T blended(const T& base, const T& top, Blend mode);

template <>
float blended(const float& base, const float& top, Blend mode)
{
    switch (mode)
    {
        case Blend::Normal:
            return top;
        case Blend::Add:
            return base + top;
        case Blend::Subtract:
            return base - top;
        case Blend::Multiply:
            return base * top;
        case Blend::Screen:
            return 1.f - (1.f - base) * (1.f - top);
        case Blend::Overlay:
            return base < 0.5f ? 2.f * base * top
                               : 1.f - 2.f * (1.f - base) * (1.f - top);
        case Blend::Lighten:
            return std::max(base, top);
        case Blend::Darken:
            return std::min(base, top);
    }

    return top;
}

template <>
Vec3 blended(const Vec3& base, const Vec3& top, Blend mode)
{
    return {blended(base.x, top.x, mode),
            blended(base.y, top.y, mode),
            blended(base.z, top.z, mode)};
}

// One running-sum box blur along rows, written turned on its side so that two
// passes blur both ways.
Field boxTurned(const Field& field, int reach)
{
    auto size = field.size;
    auto result = Field(size);
    auto scale = 1.f / (float) (2 * reach + 1);

    parallelRanges(
        size,
        [&](int begin, int end)
        {
            for (auto y = begin; y < end; ++y)
            {
                auto sum = 0.f;

                for (auto x = -reach; x <= reach; ++x)
                    sum += field.wrapped(x, y);

                for (auto x = 0; x < size; ++x)
                {
                    result.at(y, x) = sum * scale;
                    sum += field.at(field.wrap(x + reach + 1), y)
                           - field.at(field.wrap(x - reach), y);
                }
            }
        },
        8);

    return result;
}

// Runs draw(stamp, rowBegin, rowEnd) for bands of rows at once; what a stamp
// draws over the edges must wrap.
void drawInBands(int size, const std::function<void(int, int)>& draw)
{
    parallelRanges(size, draw, std::max(size / 64, 16));
}
} // namespace

Field fbm(int size, const NoiseShape& shape)
{
    return octaves(
        size, shape, [](float value) { return clamp01(0.5f + 0.5f * value); });
}

Field ridged(int size, const NoiseShape& shape)
{
    return octaves(size,
                   shape,
                   [](float value)
                   {
                       auto crest = 1.f - std::min(std::abs(value) * 1.4f, 1.f);
                       return crest * crest;
                   });
}

Field Cells::borders() const
{
    return combine([](float a, float b) { return b - a; }, nearest, second);
}

Cells cellular(int size, const NoiseShape& shape, float jitter)
{
    auto across = std::max(shape.cells, 1);
    auto down = downCells(shape);
    auto cells = Cells {Field(size), Field(size), Field(size)};

    struct Point
    {
        float x, y, id;
    };

    auto points = std::vector<Point>((std::size_t) across * (std::size_t) down);

    for (auto y = 0; y < down; ++y)
        for (auto x = 0; x < across; ++x)
            points[(std::size_t) (y * across + x)] = {
                0.5f + jitter * (unit(cellHash(x, y, 1, shape.seed)) - 0.5f),
                0.5f + jitter * (unit(cellHash(x, y, 2, shape.seed)) - 0.5f),
                unit(cellHash(x, y, 3, shape.seed))};

    parallelRanges(
        size,
        [&](int begin, int end)
        {
            for (auto row = begin; row < end; ++row)
            {
                auto y = ((float) row + 0.5f) / (float) size * (float) down;
                auto cellY = (int) y;

                for (auto column = 0; column < size; ++column)
                {
                    auto x = ((float) column + 0.5f) / (float) size * (float) across;
                    auto cellX = (int) x;
                    auto first = std::numeric_limits<float>::max();
                    auto second = first;
                    auto id = 0.f;

                    for (auto dy = -1; dy <= 1; ++dy)
                    {
                        auto line = Detail::wrapped(cellY + dy, down) * across;

                        for (auto dx = -1; dx <= 1; ++dx)
                        {
                            auto& point = points[(std::size_t) (
                                line + Detail::wrapped(cellX + dx, across))];
                            auto toX = (float) (cellX + dx) + point.x - x;
                            auto toY = (float) (cellY + dy) + point.y - y;
                            auto distance = toX * toX + toY * toY;

                            if (distance < first)
                            {
                                second = first;
                                first = distance;
                                id = point.id;
                            }
                            else
                                second = std::min(second, distance);
                        }
                    }

                    cells.nearest.at(column, row) = std::sqrt(first);
                    cells.second.at(column, row) = std::sqrt(second);
                    cells.id.at(column, row) = id;
                }
            }
        },
        8);

    return cells;
}

Field warp(const Field& field, const Field& pushX, const Field& pushY, float amount)
{
    auto result = Field(field.size);

    parallelRanges(
        field.size,
        [&](int begin, int end)
        {
            for (auto y = begin; y < end; ++y)
                for (auto x = 0; x < field.size; ++x)
                    result.at(x, y) =
                        field.sample(((float) x + 0.5f) / (float) field.size
                                         + (pushX.at(x, y) * 2.f - 1.f) * amount,
                                     ((float) y + 0.5f) / (float) field.size
                                         + (pushY.at(x, y) * 2.f - 1.f) * amount);
        },
        8);

    return result;
}

Field warp(const Field& field, float amount, const NoiseShape& shape)
{
    auto other = shape;
    other.seed = shape.seed + 7919;
    return warp(field, fbm(field.size, shape), fbm(field.size, other), amount);
}

Field levels(const Field& field, float black, float white, float gamma)
{
    auto scale = 1.f / (white - black);

    if (gamma == 1.f)
        return combine([=](float value) { return clamp01((value - black) * scale); },
                       field);

    return combine([=](float value)
                   { return std::pow(clamp01((value - black) * scale), gamma); },
                   field);
}

Field step(const Field& field, float low, float high)
{
    return combine([=](float value) { return smooth(low, high, value); }, field);
}

Field remap(const Field& field, float low, float high)
{
    return combine([=](float value) { return mixFloat(low, high, value); }, field);
}

Field invert(const Field& field)
{
    return combine([](float value) { return 1.f - value; }, field);
}

Field normalised(const Field& field)
{
    auto low = std::numeric_limits<float>::max();
    auto high = -low;

    for (auto value: field.values)
    {
        low = std::min(low, value);
        high = std::max(high, value);
    }

    return high > low ? levels(field, low, high) : field;
}

Field blend(const Field& base, const Field& top, Blend mode, float amount)
{
    return combine([=](float a, float b)
                   { return mixFloat(a, blended(a, b, mode), amount); },
                   base,
                   top);
}

Field blend(const Field& base, const Field& top, Blend mode, const Field& mask)
{
    return combine([=](float a, float b, float amount)
                   { return mixFloat(a, blended(a, b, mode), amount); },
                   base,
                   top,
                   mask);
}

ColourField blend(const ColourField& base,
                  const ColourField& top,
                  Blend mode,
                  const Field& mask)
{
    return combine([=](const Vec3& a, const Vec3& b, float amount)
                   { return a + (blended(a, b, mode) - a) * amount; },
                   base,
                   top,
                   mask);
}

Field blur(const Field& field, float radius)
{
    // Three boxes of this reach have the variance of a gaussian of `radius`.
    auto texels = radius * (float) field.size;
    auto reach = (int) std::lround(0.5f * (std::sqrt(4.f * texels * texels + 1.f) - 1.f));
    reach = std::min(reach, field.size / 2 - 1);

    if (reach < 1)
        return field;

    auto result = field;

    for (auto pass = 0; pass < 3; ++pass)
        result = boxTurned(boxTurned(result, reach), reach);

    return result;
}

Field slope(const Field& height, float relief, float steepest)
{
    auto size = height.size;
    auto scale = relief * (float) size * 0.5f / steepest;

    return makeField(size,
                     [&](float u, float v)
                     {
                         auto x = (int) (u * (float) size);
                         auto y = (int) (v * (float) size);
                         auto dx =
                             height.wrapped(x + 1, y) - height.wrapped(x - 1, y);
                         auto dy =
                             height.wrapped(x, y + 1) - height.wrapped(x, y - 1);
                         return clamp01(std::hypot(dx, dy) * scale);
                     });
}

Field curvature(const Field& height, float radius, float strength)
{
    return combine([=](float value, float around)
                   { return clamp01(0.5f + (value - around) * strength); },
                   height,
                   blur(height, radius));
}

Field occlusion(const Field& height, float radius, float strength)
{
    auto shade = [strength](float value, float close, float middle, float far)
    {
        auto depth = std::max(close - value, 0.f) + std::max(middle - value, 0.f)
                     + std::max(far - value, 0.f);
        return 1.f / (1.f + depth * strength);
    };

    return combine(shade,
                   height,
                   blur(height, radius * 0.25f),
                   blur(height, radius),
                   blur(height, radius * 3.f));
}

StampProfile softDot(float hardness)
{
    return [hardness](float distance)
    { return 1.f - smooth(std::min(hardness, 0.98f), 1.f, distance); };
}

StampProfile dome()
{
    return [](float distance)
    { return std::sqrt(std::max(0.f, 1.f - distance * distance)); };
}

StampProfile ringShape(float width)
{
    return [width](float distance)
    {
        auto offset = std::abs(distance - (1.f - width)) / width;
        return offset >= 1.f ? 0.f : 1.f - smooth(0.f, 1.f, offset);
    };
}

Field scatter(int size, const Stamps& settings, const StampProfile& profile)
{
    struct Stamp
    {
        float x, y, radius, strength;
        float cosine, sine, squash;
        std::array<float, 3> lumps;
        std::array<float, 3> phases;
    };

    auto stream = Stream {settings.seed};
    auto stamps = std::vector<Stamp> {};

    auto crowding = [&](const Stamp& stamp)
    {
        auto nearest = 10.f;

        for (auto& other: stamps)
        {
            auto dx = std::abs(stamp.x - other.x);
            auto dy = std::abs(stamp.y - other.y);
            dx = std::min(dx, 1.f - dx);
            dy = std::min(dy, 1.f - dy);
            nearest =
                std::min(nearest, std::hypot(dx, dy) - stamp.radius - other.radius);
        }

        return nearest;
    };

    for (auto i = 0; i < settings.count; ++i)
    {
        auto stamp = Stamp {};
        auto share = std::pow(stream.next(), settings.sizeBias);
        stamp.radius =
            mixFloat(settings.minimumRadius, settings.maximumRadius, share);
        stamp.strength = stream.range(settings.faintest, 1.f);
        auto turn = stream.range(0.f, twoPi);
        stamp.cosine = std::cos(turn);
        stamp.sine = std::sin(turn);
        stamp.squash = 1.f - 0.7f * settings.stretch * stream.next();

        for (auto k = std::size_t {0}; k < 3; ++k)
        {
            stamp.lumps[k] =
                0.45f * settings.irregularity * stream.next() / (float) (k + 1);
            stamp.phases[k] = stream.range(0.f, twoPi);
        }

        auto best = stamp;
        auto room = -10.f;

        for (auto tries = 0; tries < (settings.spread ? 8 : 1); ++tries)
        {
            stamp.x = stream.next();
            stamp.y = stream.next();
            auto here = settings.spread ? crowding(stamp) : 0.f;

            if (here > room)
            {
                room = here;
                best = stamp;
            }

            if (room >= 0.f)
                break;
        }

        stamps.push_back(best);
    }

    auto field = Field(size);

    auto draw = [&](const Stamp& stamp, int begin, int end)
    {
        auto extent = stamp.radius * (1.f + settings.irregularity);
        auto pixels = (float) size;
        auto top = (int) std::floor((stamp.y - extent) * pixels);
        auto bottom = (int) std::ceil((stamp.y + extent) * pixels);
        auto left = (int) std::floor((stamp.x - extent) * pixels);
        auto right = (int) std::ceil((stamp.x + extent) * pixels);

        for (auto y = top; y <= bottom; ++y)
        {
            auto row = field.wrap(y);

            if (row < begin || row >= end)
                continue;

            for (auto x = left; x <= right; ++x)
            {
                auto dx = ((float) x + 0.5f) / pixels - stamp.x;
                auto dy = ((float) y + 0.5f) / pixels - stamp.y;
                auto along = (dx * stamp.cosine + dy * stamp.sine) / stamp.radius;
                auto across = (dy * stamp.cosine - dx * stamp.sine)
                              / (stamp.radius * stamp.squash);
                auto distance = std::hypot(along, across);

                if (distance > 1.f + settings.irregularity)
                    continue;

                if (settings.irregularity > 0.f)
                {
                    auto angle = std::atan2(across, along);
                    auto rim = 1.f;

                    for (auto k = std::size_t {0}; k < 3; ++k)
                        rim += stamp.lumps[k]
                               * std::sin((float) (k + 2) * angle + stamp.phases[k]);

                    distance /= std::max(rim, 0.2f);
                }

                if (distance >= 1.f)
                    continue;

                auto& value = field.at(field.wrap(x), row);
                value = std::max(value, profile(distance) * stamp.strength);
            }
        }
    };

    drawInBands(size,
                [&](int begin, int end)
                {
                    for (auto& stamp: stamps)
                        draw(stamp, begin, end);
                });

    return field;
}

Field scratches(int size, const Scratches& settings)
{
    struct Piece
    {
        Vec2 from, to;
        float start, end, strength;
    };

    constexpr auto piecesEach = 8;
    auto stream = Stream {settings.seed};
    auto pieces = std::vector<Piece> {};

    for (auto i = 0; i < settings.count; ++i)
    {
        auto place = Vec2 {stream.next(), stream.next()};
        auto share = stream.next();
        auto reach =
            mixFloat(settings.minimumLength, settings.maximumLength, share * share);
        auto angle =
            settings.angle + settings.angleSpread * stream.range(-1.f, 1.f);
        auto bend = settings.bend * stream.range(-1.f, 1.f) / (float) piecesEach;
        auto strength = stream.range(settings.faintest, 1.f);

        for (auto k = 0; k < piecesEach; ++k)
        {
            auto next = place
                        + Vec2 {std::cos(angle), std::sin(angle)}
                              * (reach / (float) piecesEach);
            pieces.push_back({place,
                              next,
                              (float) k / (float) piecesEach,
                              (float) (k + 1) / (float) piecesEach,
                              strength});
            place = next;
            angle += bend;
        }
    }

    auto field = Field(size);
    auto pixels = (float) size;

    // Thinner than a texel fades instead of breaking up.
    auto half = std::max(settings.width * 0.5f, 0.6f / pixels);
    auto thin = std::min(1.f, settings.width * 0.5f / half);

    auto draw = [&](const Piece& piece, int begin, int end)
    {
        auto low = min(piece.from, piece.to);
        auto high = max(piece.from, piece.to);
        auto along = piece.to - piece.from;
        auto lengthSquared = std::max(dot(along, along), 1.e-12f);

        for (auto y = (int) std::floor((low.y - half) * pixels);
             y <= (int) std::ceil((high.y + half) * pixels);
             ++y)
        {
            auto row = field.wrap(y);

            if (row < begin || row >= end)
                continue;

            for (auto x = (int) std::floor((low.x - half) * pixels);
                 x <= (int) std::ceil((high.x + half) * pixels);
                 ++x)
            {
                auto p = Vec2 {((float) x + 0.5f) / pixels, ((float) y + 0.5f) / pixels};
                auto t = clamp01(dot(p - piece.from, along) / lengthSquared);
                auto distance = length(p - piece.from - along * t) / half;

                if (distance >= 1.f)
                    continue;

                auto place = mixFloat(piece.start, piece.end, t);
                auto taper = std::sqrt(std::max(0.f, 4.f * place * (1.f - place)));
                auto& value = field.at(field.wrap(x), row);
                value = std::max(value,
                                 (1.f - distance * distance) * taper * thin
                                     * piece.strength);
            }
        }
    };

    drawInBands(size,
                [&](int begin, int end)
                {
                    for (auto& piece: pieces)
                        draw(piece, begin, end);
                });

    return field;
}

Vec3 srgb(std::uint32_t hex)
{
    auto channel = [hex](int shift)
    {
        auto value = (float) ((hex >> shift) & 255U) / 255.f;
        return value <= 0.04045f ? value / 12.92f
                                 : std::pow((value + 0.055f) / 1.055f, 2.4f);
    };

    return {channel(16), channel(8), channel(0)};
}

ColourField ramp(const Field& field, const Vector<ColourStop>& stops)
{
    if (stops.empty())
        return ColourField(field.size);

    return combine(
        [&](float value)
        {
            if (value <= stops[0].at)
                return stops[0].colour;

            for (auto i = 1; i < stops.size(); ++i)
            {
                auto& a = stops[i - 1];
                auto& b = stops[i];

                if (value < b.at)
                    return a.colour
                           + (b.colour - a.colour) * ((value - a.at) / (b.at - a.at));
            }

            return stops.back().colour;
        },
        field);
}

ColourField mix(const ColourField& a, const ColourField& b, const Field& mask)
{
    return combine([](const Vec3& from, const Vec3& to, float amount)
                   { return from + (to - from) * amount; },
                   a,
                   b,
                   mask);
}

ColourField mix(const ColourField& a, const Vec3& b, const Field& mask)
{
    return combine([&b](const Vec3& from, float amount)
                   { return from + (b - from) * amount; },
                   a,
                   mask);
}

ColourField multiply(const ColourField& colour, const Field& brightness)
{
    return combine([](const Vec3& value, float amount) { return value * amount; },
                   colour,
                   brightness);
}
} // namespace Litho::Kit
