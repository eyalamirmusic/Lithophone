#include <litho_Core/Dawn.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Random.h>

#include <NanoTest/NanoTest.h>

#include <array>

using namespace nano;
using namespace Litho;

auto tDawnKeys = test("Dawn/matchesTheTable") = []
{
    check(nearlyEqual(sunElevationDegrees(0.f), -9.f, 1.e-3f));
    check(nearlyEqual(sunElevationDegrees(0.33f), -4.f, 1.e-3f));
    check(nearlyEqual(sunElevationDegrees(0.66f), 1.5f, 1.e-3f));
    check(nearlyEqual(sunElevationDegrees(1.f), 9.f, 1.e-3f));
    check(sunAzimuthDegrees(0.f) == 0.f && sunAzimuthDegrees(1.f) == 8.f);
    check(moonElevationDegrees(0.f) == 28.f && moonElevationDegrees(1.f) == 12.f);

    check(starVisibility(0.f) == 1.f && starVisibility(1.f) == 0.f);
    check(fireflyAmount(0.f) == 1.f && fireflyAmount(1.f) == 0.f);
    check(birdsong(0.f) == 0.f && birdsong(1.f) == 1.f);
    check(Dawn::afterRounds(0) == 0.f && Dawn::afterRounds(3) == 1.f);
};

auto tDawnRises = test("Dawn/sunOnlyRises") = []
{
    for (auto i = 0; i < 200; ++i)
        check(sunElevationDegrees((float) (i + 1) / 200.f)
              > sunElevationDegrees((float) i / 200.f));
};

auto tDirections = test("Dawn/directions") = []
{
    check(towardSun(0.f).y < 0.f && towardSun(1.f).y > 0.f);
    check(towardSun(1.f).x > 0.9f && towardSun(1.f).z > 0.f);
    check(towardMoon(0.5f).x < -0.8f && towardMoon(0.5f).y > 0.f);
    check(nearlyEqual(length(towardSun(0.4f)), 1.f, 1.e-4f));
};

auto tNoise = test("Noise/boundedSeededAndSmooth") = []
{
    auto low = 1.f;
    auto high = -1.f;
    auto differs = false;

    for (auto i = 0; i < 20000; ++i)
    {
        auto p = Vec2 {(float) i * 0.137f - 900.f, (float) i * 0.0713f};
        auto value = noise2(p, 7);
        low = std::min(low, value);
        high = std::max(high, value);
        differs = differs || std::abs(value - noise2(p, 8)) > 0.1f;

        check(std::abs(noise2(p + Vec2 {0.001f, 0.f}, 7) - value) < 0.01f);
        check(std::abs(noise3({p.x, p.y, 3.3f}, 7)) <= 1.f);

        auto ridge = ridged2(p, 7);
        check(ridge >= 0.f && ridge <= 1.f);
        check(cellular2(p, 7) < 1.5f);
    }

    check(low < -0.6f && low >= -1.f);
    check(high > 0.6f && high <= 1.f);
    check(differs);
};

auto tRandom = test("Random/repeatsAndStaysInRange") = []
{
    auto a = Random {42};
    auto b = Random {42};
    auto other = Random {43};
    auto items = std::array {3, 5, 9};
    auto sum = 0.f;
    auto same = 0;

    for (auto i = 0; i < 10000; ++i)
    {
        auto value = a.unit();
        check(value == b.unit());
        check(value >= 0.f && value < 1.f);
        same += value == other.unit() ? 1 : 0;
        sum += value;
    }

    check(same < 10);
    check(std::abs(sum / 10000.f - 0.5f) < 0.02f);

    for (auto i = 0; i < 1000; ++i)
    {
        check(length(a.inDisc(2.f)) <= 2.001f);
        check(nearlyEqual(length(a.onSphere()), 1.f, 1.e-4f));
        check(a.index(5) >= 0 && a.index(5) < 5);
        check(a.pick(items) >= 3);
    }
};

auto tApproach = test("Maths/approachIgnoresFrameRate") = []
{
    auto coarse = approach(0.f, 1.f, 6.f, 0.1f);
    auto fine = 0.f;

    for (auto i = 0; i < 10; ++i)
        fine = approach(fine, 1.f, 6.f, 0.01f);

    check(nearlyEqual(coarse, fine, 1.e-4f));
    check(approach(Vec3 {}, Vec3 {1, 1, 1}, 6.f, 0.1f).x == coarse);
};
