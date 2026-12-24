#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace Litho;

auto tStonesOnRing = test("Layout/stonesStandOnTheRing") = []
{
    for (auto i = 0; i < Layout::stoneCount; ++i)
    {
        const auto& stone = stones()[(std::size_t) i];
        auto expected = radians(36.f + 72.f * (float) i);

        check(stone.index == i);
        check(nearlyEqual(stone.azimuth, expected, 1.e-4f));
        check(nearlyEqual(
            angleDifference(azimuthOf(stone.position), expected), 0.f, 1.e-4f));
        check(nearlyEqual(
            length(Vec2 {stone.position.x, stone.position.z}), 13.f, 1.e-3f));
    }
};

auto tPositionsOnGround = test("Layout/positionsSitOnTheGround") = []
{
    auto onGround = [](const Vec3& p) { return p.y == groundHeight(p.x, p.z); };

    for (const auto& stone: stones())
        check(onGround(stone.position));

    check(onGround(heart().position));
    check(onGround(Layout::chimeTreePosition()));
    check(onGround(Layout::playerStart()));
};

auto tStart = test("Layout/startIsPlayableAndFacesTheHeart") = []
{
    auto start = Layout::playerStart();
    check(length(Vec2 {start.x, start.z}) < Layout::playableRadius);

    auto facing = Quat::fromAxisAngle({0, 1, 0}, Layout::playerStartYaw)
                  * Vec3 {0.f, 0.f, 1.f};
    check(nearlyEqual(facing, Vec3 {0.f, 0.f, -1.f}, 1.e-4f));

    for (const auto& stone: stones())
        check(distance(start, stone.position) > Layout::padBlendRadius);
};

auto tGapClear = test("Layout/nothingStandsInTheGap") = []
{
    for (const auto& stone: stones())
        check(std::abs(angleDifference(Layout::gapAzimuth, stone.azimuth))
              > Layout::gapFadeEnd);

    check(Layout::chimeTreeAzimuth > Layout::gapFadeEnd);
};

auto tStoneTable = test("Layout/stonesRiseInPitchAndShrink") = []
{
    for (auto i = std::size_t {1}; i < stones().size(); ++i)
    {
        check(stones()[i].frequency > stones()[i - 1].frequency);
        check(stones()[i].height < stones()[i - 1].height);
    }

    check(stoneOrHeart(Layout::heartIndex).note == "D3");
    check(stoneOrHeart(2).note == "F#4");
};
