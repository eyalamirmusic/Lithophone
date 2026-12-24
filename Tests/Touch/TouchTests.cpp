#include <litho_Touch/TouchControls.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <vector>

using namespace nano;
using namespace Litho;
using namespace Litho::Touch;

namespace
{
struct Screen
{
    Vec2 size;
    Insets insets;
};

const auto phone = Screen {{844.f, 390.f}, {47.f, 0.f, 47.f, 21.f}};

std::vector<Screen> screens()
{
    return {phone,
            {{390.f, 844.f}, {0.f, 47.f, 0.f, 34.f}},
            {{1180.f, 820.f}, {0.f, 24.f, 0.f, 20.f}},
            {{320.f, 568.f}, {}},
            {{568.f, 320.f}, {}}};
}

TouchControls makeControls(Mode mode = Mode::Playing, const Screen& screen = phone)
{
    auto controls = TouchControls {};
    controls.setLayout(screen.size, screen.insets);
    controls.setMode(mode);
    return controls;
}

bool isNear(const Vec2& a, const Vec2& b, float tolerance = 1.e-3f)
{
    return length(a - b) <= tolerance;
}

bool isNothing(const Actions& actions)
{
    return length(actions.move) == 0.f && length(actions.look) == 0.f
           && !actions.jump && !actions.strike && !actions.start && !actions.restart;
}

// Open spots on the phone: clear of the buttons and of every edge.
constexpr auto onLeft = Vec2 {200.f, 200.f};
constexpr auto onRight = Vec2 {520.f, 150.f};
} // namespace

auto tLayoutFits = test("Touch/layoutFitsEveryScreen") = []
{
    for (const auto& screen: screens())
    {
        auto visuals = makeControls(Mode::Ended, screen).visuals();
        auto circles =
            std::vector<Circle> {{visuals.stick.base, visuals.stick.radius},
                                 {visuals.jump.center, visuals.jump.radius},
                                 {visuals.strike.center, visuals.strike.radius},
                                 {visuals.restart.center, visuals.restart.radius}};

        for (auto i = std::size_t {0}; i < circles.size(); ++i)
        {
            const auto& [center, radius] = circles[i];
            check(radius >= 28.f);
            check(center.x - radius >= screen.insets.left);
            check(center.y - radius >= screen.insets.top);
            check(center.x + radius <= screen.size.x - screen.insets.right);
            check(center.y + radius <= screen.size.y - screen.insets.bottom);

            // Far enough apart for the hit areas not to meet either.
            for (auto j = i + 1; j < circles.size(); ++j)
                check(length(center - circles[j].center)
                      > radius + circles[j].radius + 16.f);
        }

        check(visuals.stick.base.x < screen.size.x * 0.45f);
        check(visuals.stick.base.y > screen.size.y * 0.5f);
        check(visuals.jump.center.x > screen.size.x * 0.5f);
        check(visuals.jump.center.y > screen.size.y * 0.5f);
        check(visuals.strike.center.x > screen.size.x * 0.5f);
        check(visuals.strike.center.y > screen.size.y * 0.5f);
    }
};

auto tLayoutEmpty = test("Touch/survivesHavingNoLayout") = []
{
    auto controls = TouchControls {};
    controls.setMode(Mode::Playing);
    controls.began(1, {10.f, 10.f});
    controls.moved(1, {20.f, 30.f});
    auto actions = controls.take();
    check(length(actions.move) <= 1.f);
    check(length(actions.look) == 0.f);
};

auto tVisibility = test("Touch/showsWhatTheModeNeeds") = []
{
    auto title = makeControls(Mode::Title).visuals();
    check(!title.stick.visible && !title.jump.visible);
    check(!title.strike.visible && !title.restart.visible);

    auto playing = makeControls(Mode::Playing).visuals();
    check(playing.stick.visible && playing.jump.visible);
    check(playing.strike.visible && !playing.restart.visible);

    auto over = makeControls(Mode::Ended).visuals();
    check(over.stick.visible && over.jump.visible);
    check(over.strike.visible && over.restart.visible);
};

auto tStickFloats = test("Touch/stickFloatsToTheFinger") = []
{
    auto controls = makeControls();
    check(!controls.visuals().stick.active);
    controls.began(7, onLeft);

    auto stick = controls.visuals().stick;
    check(stick.active);
    check(isNear(stick.base, onLeft));
    check(isNear(stick.knob, onLeft));
    check(isNothing(controls.take()));

    controls.ended(7);
    auto resting = controls.visuals().stick;
    check(!resting.active);
    check(isNear(resting.base, makeControls().visuals().stick.base));
    check(isNear(resting.base, resting.knob));
};

auto tStickDirections = test("Touch/stickMovesRightAndForward") = []
{
    auto controls = makeControls();
    auto radius = controls.visuals().stick.radius;
    controls.began(1, onLeft);

    controls.moved(1, onLeft + Vec2 {radius, 0.f});
    check(isNear(controls.take().move, {1.f, 0.f}));

    controls.moved(1, onLeft + Vec2 {0.f, -radius});
    check(isNear(controls.take().move, {0.f, 1.f}));

    // The move lasts as long as it is held.
    check(isNear(controls.take().move, {0.f, 1.f}));

    controls.ended(1);
    check(isNothing(controls.take()));
};

auto tStickDeadzone = test("Touch/stickHasADeadzoneAndRampsUp") = []
{
    auto controls = makeControls();
    auto radius = controls.visuals().stick.radius;
    controls.began(1, onLeft);
    controls.moved(1, onLeft + Vec2 {radius * 0.1f, 0.f});
    check(length(controls.take().move) == 0.f);

    auto last = 0.f;

    for (auto tilt: {0.15f, 0.4f, 0.7f, 0.95f})
    {
        controls.moved(1, onLeft + Vec2 {radius * tilt, 0.f});
        auto now = length(controls.take().move);
        check(now > last && now < 1.f);
        last = now;
    }
};

auto tStickTrails = test("Touch/stickBaseTrailsTheFinger") = []
{
    auto controls = makeControls();
    auto radius = controls.visuals().stick.radius;
    auto finger = onLeft + Vec2 {radius + 40.f, 0.f};
    controls.began(1, onLeft);
    controls.moved(1, finger);

    auto stick = controls.visuals().stick;
    check(isNear(stick.base, onLeft + Vec2 {40.f, 0.f}));
    check(isNear(stick.knob, finger));
    check(isNear(controls.take().move, {1.f, 0.f}));

    // Turning back answers at once.
    controls.moved(1, finger - Vec2 {radius * 1.5f, 0.f});
    check(controls.take().move.x < -0.3f);
};

auto tStickSafe = test("Touch/stickBaseStaysInTheSafeArea") = []
{
    for (const auto& screen: screens())
    {
        const auto& insets = screen.insets;
        auto controls = makeControls(Mode::Playing, screen);

        auto isInside = [&]
        {
            auto stick = controls.visuals().stick;
            auto edge = stick.radius - 1.e-3f;
            return stick.base.x >= insets.left + edge
                   && stick.base.y >= insets.top + edge
                   && stick.base.x <= screen.size.x - insets.right - edge
                   && stick.base.y <= screen.size.y - insets.bottom - edge
                   && length(stick.knob - stick.base) <= stick.radius + 1.e-3f
                   && length(controls.take().move) <= 1.f + 1.e-5f;
        };

        controls.began(1, {1.f, screen.size.y - 1.f});
        check(isInside());
        controls.moved(1, {0.f, 0.f});
        check(isInside());
        controls.moved(1, screen.size);
        check(isInside());
        controls.moved(1, {-100.f, screen.size.y * 0.5f});
        check(isInside());
    }
};

auto tStickZone = test("Touch/leftSteersAndRightLooks") = []
{
    for (const auto& screen: screens())
    {
        auto middle = screen.size.y * 0.4f;
        auto controls = makeControls(Mode::Playing, screen);
        controls.began(1, {screen.size.x * 0.44f, middle});
        check(controls.visuals().stick.active);
        controls.cancelAll();
        controls.began(1, {screen.size.x * 0.46f, middle});
        check(!controls.visuals().stick.active);
    }
};

auto tLookAccumulates = test("Touch/lookAddsUpUntilTaken") = []
{
    auto controls = makeControls();
    controls.began(1, onRight);
    controls.moved(1, onRight + Vec2 {10.f, -4.f});
    controls.moved(1, onRight + Vec2 {30.f, -20.f});

    // Right and up are positive, as with the mouse.
    check(isNear(controls.take().look, {0.15f, 0.1f}));
    check(isNothing(controls.take()));

    // What was dragged before the lift still counts.
    controls.moved(1, onRight + Vec2 {20.f, -20.f});
    controls.ended(1);
    check(isNear(controls.take().look, {-0.05f, 0.f}));
};

auto tLookScales = test("Touch/lookTurnsAlikeOnEveryScreen") = []
{
    for (const auto& screen: screens())
    {
        auto controls = makeControls(Mode::Playing, screen);
        auto from = Vec2 {screen.size.x * 0.5f, screen.size.y * 0.3f};
        auto shortSide = std::min(screen.size.x, screen.size.y);
        controls.began(1, from);
        controls.moved(1, from + Vec2 {shortSide, 0.f});
        check(isNear(controls.take().look, {1.95f, 0.f}));
    }
};

auto tButtonsPress = test("Touch/buttonsFireOnceOnTouchDown") = []
{
    auto controls = makeControls();
    auto visuals = controls.visuals();
    controls.began(1, visuals.jump.center);
    check(controls.visuals().jump.held);
    check(!controls.visuals().strike.held);

    auto actions = controls.take();
    check(actions.jump && !actions.strike && !actions.start && !actions.restart);
    check(isNothing(controls.take()));

    controls.ended(1);
    check(!controls.visuals().jump.held);
    check(isNothing(controls.take()));

    controls.began(2, visuals.strike.center);
    check(controls.visuals().strike.held);
    actions = controls.take();
    check(actions.strike && !actions.jump);
};

auto tButtonsSurvive = test("Touch/pressesWaitToBeTaken") = []
{
    auto controls = makeControls();
    auto visuals = controls.visuals();
    controls.began(1, visuals.jump.center);
    controls.ended(1);
    controls.began(1, visuals.strike.center);
    controls.ended(1);
    auto actions = controls.take();
    check(actions.jump && actions.strike);
    check(isNothing(controls.take()));
};

auto tButtonsSlack = test("Touch/buttonsReachPastTheirEdges") = []
{
    for (const auto& screen: screens())
    {
        auto controls = makeControls(Mode::Playing, screen);
        auto jump = controls.visuals().jump;
        controls.began(1, jump.center + Vec2 {0.f, -jump.radius - 5.f});
        check(controls.take().jump);
        controls.cancelAll();
        controls.began(1, jump.center + Vec2 {0.f, -jump.radius - 12.f});
        check(!controls.take().jump);
    }
};

auto tButtonsLook = test("Touch/aFingerOnAButtonLooksToo") = []
{
    auto controls = makeControls();
    auto jump = controls.visuals().jump.center;
    controls.began(1, jump);
    controls.moved(1, jump + Vec2 {-100.f, 0.f});
    auto actions = controls.take();
    check(actions.jump);
    check(isNear(actions.look, {-0.5f, 0.f}));

    // It keeps the button, wherever it goes.
    check(controls.visuals().jump.held);
    controls.moved(1, controls.visuals().strike.center);
    check(!controls.take().strike);
};

auto tLookOwner = test("Touch/onlyOneFingerLooksAtATime") = []
{
    auto controls = makeControls();
    auto visuals = controls.visuals();
    auto jump = visuals.jump.center;
    auto strike = visuals.strike.center;
    controls.began(1, jump);
    controls.began(2, strike);
    controls.moved(1, jump + Vec2 {10.f, 0.f});
    controls.moved(2, strike + Vec2 {10.f, 0.f});
    check(isNear(controls.take().look, {0.05f, 0.f}));

    // One that landed to look goes first.
    controls.began(3, onRight);
    controls.moved(1, jump + Vec2 {50.f, 0.f});
    controls.moved(3, onRight + Vec2 {20.f, 0.f});
    check(isNear(controls.take().look, {0.1f, 0.f}));

    // Without a jump when the button's finger takes over again.
    controls.ended(3);
    controls.moved(1, jump + Vec2 {60.f, 0.f});
    check(isNear(controls.take().look, {0.05f, 0.f}));
};

auto tTogether = test("Touch/everythingWorksAtOnce") = []
{
    auto controls = makeControls();
    auto visuals = controls.visuals();
    auto radius = visuals.stick.radius;
    controls.began(10, onLeft);
    controls.began(20, onRight);
    controls.began(30, visuals.jump.center);
    controls.began(40, visuals.strike.center);
    controls.moved(20, onRight + Vec2 {20.f, 0.f});
    controls.moved(10, onLeft + Vec2 {0.f, -radius});

    auto actions = controls.take();
    check(isNear(actions.move, {0.f, 1.f}));
    check(isNear(actions.look, {0.1f, 0.f}));
    check(actions.jump && actions.strike);

    // Lifting one leaves the others be.
    controls.ended(20);
    controls.ended(30);
    actions = controls.take();
    check(isNear(actions.move, {0.f, 1.f}));
    check(controls.visuals().strike.held && !controls.visuals().jump.held);

    // Jumping again while still running.
    controls.began(31, visuals.jump.center);
    check(controls.take().jump);
};

auto tExtraFingers = test("Touch/extraFingersAreIgnored") = []
{
    auto controls = makeControls();
    auto jump = controls.visuals().jump.center;
    auto secondLeft = onLeft + Vec2 {60.f, 60.f};
    controls.began(1, onLeft);
    controls.began(2, secondLeft);
    controls.moved(2, secondLeft + Vec2 {50.f, 0.f});
    check(isNear(controls.visuals().stick.base, onLeft));

    controls.began(3, onRight);
    controls.began(4, onRight + Vec2 {40.f, 0.f});
    controls.moved(4, onRight + Vec2 {90.f, 0.f});
    check(isNothing(controls.take()));

    controls.began(5, jump);
    check(controls.take().jump);
    controls.began(6, jump);
    check(!controls.take().jump);

    // An ignored finger does not inherit the role.
    controls.ended(1);
    controls.moved(2, secondLeft);
    check(!controls.visuals().stick.active);
    check(isNothing(controls.take()));
};

auto tUnknown = test("Touch/unknownFingersAreIgnored") = []
{
    for (auto mode: {Mode::Title, Mode::Playing, Mode::Ended})
    {
        auto controls = makeControls(mode);
        controls.moved(9, onLeft);
        controls.ended(9);
        check(isNothing(controls.take()));
        check(!controls.visuals().stick.active);
    }
};

auto tLostEnd = test("Touch/aFingerThatBeginsTwiceStartsOver") = []
{
    auto controls = makeControls();
    controls.began(1, onLeft);
    controls.began(1, onRight);
    check(!controls.visuals().stick.active);
    controls.ended(1);
    controls.began(2, onLeft);
    check(controls.visuals().stick.active);
};

auto tCancel = test("Touch/cancelZeroesEverything") = []
{
    auto controls = makeControls();
    auto jump = controls.visuals().jump.center;
    controls.began(1, onLeft);
    controls.moved(1, onLeft + Vec2 {50.f, 0.f});
    controls.began(2, onRight);
    controls.moved(2, onRight + Vec2 {50.f, 0.f});
    controls.began(3, jump);
    controls.cancelAll();

    check(isNothing(controls.take()));
    check(!controls.visuals().stick.active && !controls.visuals().jump.held);

    controls.moved(1, onLeft);
    controls.moved(2, onRight);
    controls.ended(3);
    check(isNothing(controls.take()));

    auto title = makeControls(Mode::Title);
    title.began(1, onLeft);
    title.cancelAll();
    title.ended(1);
    check(!title.take().start);
};

auto tTitle = test("Touch/titleStartsOnLift") = []
{
    auto spots = makeControls().visuals();

    for (const auto& spot: {onLeft, onRight, spots.jump.center})
    {
        auto controls = makeControls(Mode::Title);
        controls.began(1, spot);
        controls.moved(1, spot + Vec2 {5.f, 0.f});
        check(isNothing(controls.take()));
        controls.ended(1);

        auto actions = controls.take();
        check(actions.start && !actions.jump && !actions.strike);
        check(length(actions.move) == 0.f && length(actions.look) == 0.f);
        check(isNothing(controls.take()));
    }
};

auto tTitleHeld = test("Touch/aHeldTitleFingerNeverPresses") = []
{
    auto controls = makeControls(Mode::Title);
    auto jump = controls.visuals().jump.center;
    controls.began(1, jump);
    controls.began(2, onLeft);
    controls.setMode(Mode::Playing);
    controls.moved(1, jump + Vec2 {30.f, 0.f});
    controls.moved(2, onLeft + Vec2 {30.f, 0.f});
    check(isNothing(controls.take()));
    check(!controls.visuals().jump.held && !controls.visuals().stick.active);
    controls.ended(1);
    controls.ended(2);
    check(isNothing(controls.take()));

    controls.began(1, jump);
    check(controls.take().jump);
};

auto tToTitle = test("Touch/goingToTheTitleLetsGo") = []
{
    auto controls = makeControls();
    controls.began(1, onLeft);
    controls.moved(1, onLeft + Vec2 {50.f, 0.f});
    controls.setMode(Mode::Title);
    check(isNothing(controls.take()));
    controls.ended(1);
    check(!controls.take().start);

    controls.setMode(Mode::Playing);
    check(!controls.visuals().stick.active);
    check(isNothing(controls.take()));
};

auto tEnded = test("Touch/endedOffersRestartAndPlaysOn") = []
{
    auto controls = makeControls();
    auto radius = controls.visuals().stick.radius;
    auto restart = controls.visuals().restart.center;

    // Hidden, it is a place to look like any other.
    controls.began(1, restart);
    check(!controls.take().restart);
    controls.ended(1);

    // The end card does not interrupt a run.
    controls.began(1, onLeft);
    controls.moved(1, onLeft + Vec2 {radius, 0.f});
    controls.setMode(Mode::Ended);
    check(isNear(controls.take().move, {1.f, 0.f}));

    controls.began(2, onRight);
    controls.moved(2, onRight + Vec2 {20.f, 0.f});
    controls.began(3, restart);
    check(controls.visuals().restart.held);

    auto actions = controls.take();
    check(actions.restart && !actions.start && !actions.jump);
    check(isNear(actions.look, {0.1f, 0.f}));
    check(!controls.take().restart);

    controls.setMode(Mode::Playing);
    check(!controls.visuals().restart.held);
    controls.ended(1);
    controls.ended(2);
    controls.moved(3, onRight);
    check(isNothing(controls.take()));
};

auto tSameAgain = test("Touch/settingTheSameAgainChangesNothing") = []
{
    auto controls = makeControls();
    controls.began(1, onLeft);
    controls.moved(1, onLeft + Vec2 {100.f, 0.f});
    controls.setMode(Mode::Playing);
    controls.setLayout(phone.size, phone.insets);
    check(controls.visuals().stick.active);
    check(isNear(controls.take().move, {1.f, 0.f}));
};

auto tResize = test("Touch/resizingKeepsFingersAndTurningDropsThem") = []
{
    auto controls = makeControls();
    controls.began(1, onLeft);
    controls.moved(1, onLeft + Vec2 {100.f, 0.f});

    controls.setLayout({844.f, 340.f}, phone.insets);
    check(controls.visuals().stick.active);
    check(isNear(controls.take().move, {1.f, 0.f}));

    controls.setLayout({390.f, 844.f});
    check(!controls.visuals().stick.active);
    controls.moved(1, {50.f, 50.f});
    check(isNothing(controls.take()));
};
