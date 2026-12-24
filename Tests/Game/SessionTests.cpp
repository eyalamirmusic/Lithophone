#include <litho_Game/Session.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

using namespace nano;
using namespace Litho::Game;

namespace
{
using Kind = EventKind;

constexpr auto tick = 1.0 / 120.0;

struct Stamped
{
    double time = 0.0;
    Event event;
};

struct Player
{
    explicit Player(Settings settings = {})
        : session(std::move(settings))
    {
    }

    void step(double dt)
    {
        session.update(dt);
        now += dt;

        for (auto& event: session.events())
            log.push_back({now, event});
    }

    void run(double seconds, double dt = tick)
    {
        auto steps = (int) std::lround(seconds / dt);

        for (auto i = 0; i < steps; ++i)
            step(dt);
    }

    bool runUntil(Phase phase, double dt = tick)
    {
        for (auto end = now + 60.0; session.phase() != phase && now < end;)
            step(dt);

        return session.phase() == phase;
    }

    void answerPhrase()
    {
        auto phrase = session.phrase();
        auto notes = std::vector<int>(phrase.begin(), phrase.end());

        for (auto note: notes)
            session.stoneStruck(note);
    }

    void reachFirstAnswer()
    {
        session.start();
        runUntil(Phase::Responding);
    }

    int wrongStone() const
    {
        auto wanted = session.phrase()[(std::size_t) session.progress()];
        return (wanted + 1) % 5;
    }

    std::vector<Event> events() const
    {
        auto result = std::vector<Event> {};

        for (auto& entry: log)
            result.push_back(entry.event);

        return result;
    }

    int count(Kind kind) const
    {
        return (int) std::count_if(log.begin(),
                                   log.end(),
                                   [&](auto& entry)
                                   { return entry.event.kind == kind; });
    }

    Session session;
    std::vector<Stamped> log;
    double now = 0.0;
};

void playPerfectly(Player& player, double dt)
{
    player.session.start();

    for (auto round = 0; round < player.session.roundCount(); ++round)
    {
        player.runUntil(Phase::Responding, dt);
        player.answerPhrase();
        player.step(0.0);
    }

    player.runUntil(Phase::FreePlay, dt);
}

struct Expected
{
    void add(Event event, double time) { entries.push_back({time, event}); }

    void enter(Phase phase, int round, double time)
    {
        add({Kind::PhaseChanged, -1, -1, round, 0.f, phase}, time);
    }

    std::vector<Stamped> entries;
};

std::vector<Stamped> perfectScript(const std::vector<int>& melody)
{
    auto script = Expected {};
    auto dawn = std::vector<float> {0.33f, 0.66f, 1.f};
    auto time = 0.0;

    script.enter(Phase::Intro, 0, time);
    time += 6.0;

    for (auto round = 0; round < 3; ++round)
    {
        auto length = round + 3;
        script.enter(Phase::Calling, round, time);
        script.add({Kind::HeartCall, -1, -1, round, 0.f, Phase::Calling}, time);

        for (auto i = 0; i < length; ++i)
            script.add({Kind::SingNote,
                        melody[(std::size_t) i],
                        i,
                        round,
                        0.f,
                        Phase::Calling},
                       time + 1.2 + 0.85 * i);

        time += 1.2 + 0.85 * (length - 1) + 0.7;
        script.enter(Phase::Responding, round, time);

        for (auto i = 0; i < length; ++i)
            script.add({Kind::NoteCorrect,
                        melody[(std::size_t) i],
                        i,
                        round,
                        0.f,
                        Phase::Responding},
                       time);

        script.add({Kind::RoundComplete, -1, -1, round, 0.f, Phase::Responding},
                   time);
        script.add({Kind::DawnTargetChanged,
                    -1,
                    -1,
                    round,
                    dawn[(std::size_t) round],
                    Phase::Responding},
                   time);
        script.enter(Phase::RoundComplete, round, time);
        time += 5.0;
    }

    script.enter(Phase::Finale, 2, time);
    script.add({Kind::FinaleBegan, -1, -1, 2, 0.f, Phase::Finale}, time);
    time += 14.0;
    script.enter(Phase::FreePlay, 2, time);
    script.add({Kind::FreePlayBegan, -1, -1, 2, 0.f, Phase::FreePlay}, time);

    return script.entries;
}

std::vector<int> finalPhrase(Settings settings = {})
{
    settings.phraseLengths = {settings.phraseLengths.back()};
    auto session = Session {settings};
    return {session.phrase().begin(), session.phrase().end()};
}
} // namespace

auto tTitleWaits = test("Game/titleWaitsForStart") = []
{
    auto player = Player {};
    player.session.stoneStruck(1);
    player.run(30.0);

    check(player.session.phase() == Phase::Title);
    check(player.session.prompt() == Prompt::PressToStart);
    check(player.log.empty());

    player.session.start();
    player.session.start();
    player.step(tick);
    check(player.session.phase() == Phase::Intro);
    check(player.log.size() == 1);
};

auto tPerfectPlaythrough = test("Game/perfectPlaythroughMatchesTheScript") = []
{
    auto player = Player {};
    playPerfectly(player, tick);

    auto script = perfectScript(finalPhrase());
    check(player.session.phase() == Phase::FreePlay);
    check(player.log.size() == script.size());

    auto count = std::min(player.log.size(), script.size());
    auto mismatches = 0;
    auto worstError = 0.0;

    for (auto i = std::size_t {0}; i < count; ++i)
    {
        mismatches += player.log[i].event == script[i].event ? 0 : 1;
        worstError = std::max(worstError,
                              std::abs(player.log[i].time - script[i].time));
    }

    // Answering can only happen on a tick, so each round may slip by one.
    check(mismatches == 0);
    check(worstError < 5.0 * tick);
};

auto tStepSize = test("Game/stepSizeDoesNotChangeTheEvents") = []
{
    auto script = perfectScript(finalPhrase());

    for (auto dt: {0.0007, 1.0 / 60.0, 0.31, 3.7})
    {
        auto player = Player {};
        playPerfectly(player, dt);
        auto events = player.events();

        auto matches = std::equal(events.begin(),
                                  events.end(),
                                  script.begin(),
                                  script.end(),
                                  [](auto& event, auto& entry)
                                  { return event == entry.event; });
        check(matches);
    }

    auto fine = Player {};
    auto coarse = Player {};
    fine.session.start();
    coarse.session.start();
    fine.run(95.0, 0.001);
    coarse.step(95.0);
    check(fine.events() == coarse.events());
    check(coarse.count(Kind::HeartCall) > 3);
    check(std::abs(fine.session.phaseTime() - coarse.session.phaseTime()) < 0.001f);
};

auto tWrongNote = test("Game/wrongNoteHushesAndSingsAgain") = []
{
    auto player = Player {};
    player.reachFirstAnswer();
    auto phrase = finalPhrase();
    player.session.stoneStruck(phrase[0]);
    check(player.session.progress() == 1);

    player.log.clear();
    auto wrong = player.wrongStone();
    player.session.stoneStruck(wrong);
    check(player.session.progress() == 0);
    check(player.session.prompt() == Prompt::TryAgain);
    player.step(0.0);

    auto expected = std::vector<Event> {
        {Kind::NoteCorrect, phrase[0], 0, 0, 0.f, Phase::Responding},
        {Kind::NoteWrong, wrong, 1, 0, 0.f, Phase::Responding},
        {Kind::Hush, -1, -1, 0, 0.f, Phase::Responding},
        {Kind::PhaseChanged, -1, -1, 0, 0.f, Phase::Wrong}};
    check(player.events() == expected);

    player.step(1.79);
    check(player.session.phase() == Phase::Wrong);
    player.step(0.02);
    check(player.session.phase() == Phase::Calling);
    check(std::ranges::equal(player.session.phrase(),
                             std::span {phrase}.first(3)));

    player.runUntil(Phase::Responding);
    player.answerPhrase();
    check(player.session.phase() == Phase::RoundComplete);
    check(player.session.dawnTarget() == 0.33f);
};

auto tIdleReplay = test("Game/idlePlayerHearsThePhraseAgain") = []
{
    auto player = Player {};
    player.reachFirstAnswer();
    player.session.update(10.0);
    player.session.stoneStruck(player.session.phrase()[0]);
    player.log.clear();

    player.step(13.9);
    check(player.session.phase() == Phase::Responding);
    check(player.session.progress() == 1);

    player.step(0.2);
    check(player.session.phase() == Phase::Calling);
    check(player.session.prompt() == Prompt::Listen);
    check(player.session.progress() == 0);
    check(player.count(Kind::HeartCall) == 1);
    check(player.count(Kind::NoteWrong) == 0);
    check(player.count(Kind::Hush) == 0);

    auto patient = Settings {};
    patient.idleReplay = 0.0;
    auto waiting = Player {patient};
    waiting.reachFirstAnswer();
    waiting.step(1000.0);
    check(waiting.session.phase() == Phase::Responding);
};

auto tIgnoredStrikes = test("Game/strikesOutsideRespondingAreNotJudged") = []
{
    auto noisy = Player {};
    auto quiet = Player {};

    auto both = [&](const std::function<void(Player&)>& action)
    {
        action(noisy);
        action(quiet);
    };

    auto hammer = [&](Phase phase)
    {
        check(noisy.session.phase() == phase);
        check(!noisy.session.acceptsAnswers());

        for (auto i = 0; i < 60; ++i)
        {
            noisy.session.stoneStruck(i % 5);
            both([](auto& player) { player.step(tick); });
        }
    };

    both([](auto& player) { player.session.start(); });
    hammer(Phase::Intro);
    both([](auto& player) { player.runUntil(Phase::Calling); });
    hammer(Phase::Calling);
    both([](auto& player) { player.runUntil(Phase::Responding); });
    both([](auto& player) { player.session.stoneStruck(player.wrongStone()); });
    hammer(Phase::Wrong);

    for (auto round = 0; round < 3; ++round)
    {
        both([](auto& player) { player.runUntil(Phase::Responding); });
        both([](auto& player) { player.answerPhrase(); });
        hammer(Phase::RoundComplete);
    }

    both([](auto& player) { player.runUntil(Phase::Finale); });
    hammer(Phase::Finale);
    both([](auto& player) { player.runUntil(Phase::FreePlay); });
    hammer(Phase::FreePlay);

    check(noisy.events() == quiet.events());
    check(noisy.count(Kind::NoteWrong) == 1);
    check(noisy.count(Kind::NoteCorrect) == 12);
};

auto tUnknownStone = test("Game/unknownStonesAreIgnored") = []
{
    auto player = Player {};
    player.reachFirstAnswer();
    player.session.stoneStruck(-1);
    player.session.stoneStruck(5);
    check(player.session.phase() == Phase::Responding);
};

auto tDeliveredOnce = test("Game/eventsAreDeliveredOnce") = []
{
    auto player = Player {};
    player.reachFirstAnswer();
    auto stone = player.session.phrase()[0];

    player.session.stoneStruck(stone);
    player.step(tick);
    check(player.session.events().size() == 1);
    check(player.session.events().front().kind == Kind::NoteCorrect);

    player.step(tick);
    check(player.session.events().empty());
};

auto tCumulative = test("Game/eachRoundExtendsThePhrase") = []
{
    auto failures = 0;

    for (auto seed = 0; seed < 2000; ++seed)
    {
        auto settings = Settings {};
        settings.seed = (std::uint64_t) seed;
        auto session = Session {settings};
        auto melody = finalPhrase(settings);
        session.start();

        for (auto round = 0; round < 3; ++round)
        {
            while (!session.acceptsAnswers())
                session.update(1.0);

            auto phrase =
                std::vector<int>(session.phrase().begin(), session.phrase().end());
            auto expected = std::span {melody}.first((std::size_t) round + 3);
            failures += session.round() == round ? 0 : 1;
            failures += std::ranges::equal(phrase, expected) ? 0 : 1;

            for (auto stone: phrase)
                session.stoneStruck(stone);
        }

        failures += session.phase() == Phase::RoundComplete ? 0 : 1;
        failures += session.dawnTarget() == 1.f ? 0 : 1;
    }

    check(failures == 0);
};

auto tRestart = test("Game/restartBeginsANewGameFromAnyPhase") = []
{
    for (auto phase: {Phase::Title,
                      Phase::Intro,
                      Phase::Calling,
                      Phase::Responding,
                      Phase::Wrong,
                      Phase::RoundComplete,
                      Phase::Finale,
                      Phase::FreePlay})
    {
        auto player = Player {};

        if (phase == Phase::Wrong)
        {
            player.reachFirstAnswer();
            player.session.stoneStruck(player.wrongStone());
        }
        else if (phase == Phase::RoundComplete)
        {
            player.reachFirstAnswer();
            player.answerPhrase();
        }
        else if (phase == Phase::Finale || phase == Phase::FreePlay)
        {
            player.session.start();

            for (auto round = 0; round < 3; ++round)
            {
                player.runUntil(Phase::Responding);
                player.answerPhrase();
            }

            player.runUntil(phase);
        }
        else if (phase != Phase::Title)
        {
            player.session.start();
            player.runUntil(phase);
        }

        check(player.session.phase() == phase);
        player.step(0.0);
        player.log.clear();
        player.session.restart();
        player.step(0.0);

        auto expected = std::vector<Event> {
            {Kind::PhaseChanged, -1, -1, 0, 0.f, Phase::Intro},
            {Kind::DawnTargetChanged, -1, -1, 0, 0.f, Phase::Intro}};
        check(player.events() == expected);
        check(player.session.round() == 0);
        check(player.session.progress() == 0);
        check(player.session.dawnTarget() == 0.f);
        check(player.session.phrase().size() == 3);

        playPerfectly(player, tick);
        check(player.session.phase() == Phase::FreePlay);
    }
};

auto tRestartPhrase = test("Game/restartChangesThePhraseDeterministically") = []
{
    auto settings = Settings {};
    settings.phraseLengths = {5};
    auto first = Session {settings};
    auto second = Session {settings};
    auto repeats = 0;
    auto differences = 0;

    for (auto i = 0; i < 200; ++i)
    {
        auto before =
            std::vector<int>(first.phrase().begin(), first.phrase().end());
        first.restart();
        second.restart();
        repeats += std::ranges::equal(first.phrase(), before) ? 1 : 0;
        differences += std::ranges::equal(first.phrase(), second.phrase()) ? 0 : 1;
    }

    check(repeats == 0);
    check(differences == 0);
};

auto tSingingStone = test("Game/singingStoneFollowsTheCall") = []
{
    auto session = Session {};
    session.start();
    session.update(6.0);
    check(session.phase() == Phase::Calling);
    check(session.singingStone() == -1);

    session.update(1.19);
    check(session.singingStone() == -1);
    session.update(0.02);

    for (auto i = std::size_t {0}; i < 3; ++i)
    {
        check(session.singingStone() == session.phrase()[i]);
        session.update(0.65);
        check(session.singingStone() == session.phrase()[i]);
        session.update(0.03);
        check(session.singingStone() == -1);
        session.update(0.17);
    }

    check(session.phase() == Phase::Responding);
    check(session.singingStone() == -1);
};

auto tOddInput = test("Game/oddTimeStepsAndSettingsAreSafe") = []
{
    auto session = Session {};
    session.start();
    session.update(-5.0);
    session.update(std::numeric_limits<double>::infinity());
    session.update(std::numeric_limits<double>::quiet_NaN());
    check(session.phase() == Phase::Intro);
    check(session.phaseTime() == 0.f);

    auto settings = Settings {};
    settings.stoneCount = 0;
    settings.phraseLengths = {};
    auto tiny = Player {settings};
    tiny.reachFirstAnswer();
    tiny.session.stoneStruck(0);
    check(tiny.session.dawnTarget() == 0.33f);
    check(tiny.runUntil(Phase::FreePlay));
};
