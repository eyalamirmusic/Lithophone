#pragma once

#include <litho_Music/Dsp.h>

namespace Litho::Music
{
// The dawn chorus. Each bird wakes at its own point in the dawn and sings phrases of
// swept, warbled syllables; the whole flock joins the finale.
class Birds
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset(Rng& rng);
    void render(const Controls& controls, Rng& rng, StereoBlock& out);

private:
    enum class Species
    {
        Robin,
        Finch,
        Tit,
        Blackbird,
        Cuckoo
    };

    struct Syllable
    {
        float startHz = 3000.f;
        float endHz = 3000.f;
        float archHz = 0.f;
        float seconds = 0.1f;
        float gap = 0.05f;
        float warbleHz = 0.f;
        float warbleDepth = 0.f;
        float level = 1.f;
    };

    struct Bird
    {
        Species species = Species::Robin;
        float wakesAt = 0.5f;
        float level = 1.f;
        float voicing = 1.f;
        Pan pan;

        Syllable syllable;
        int index = 0;
        int count = 0;
        float base = 3000.f;
        float age = 0.f;
        float wait = 1.f;
        float phase = 0.f;
        Ramp gain;
    };

    static void startPhrase(Bird& bird, Rng& rng);
    static Syllable nextSyllable(Bird& bird, Rng& rng);
    static float restAfterPhrase(const Bird& bird, Rng& rng);

    Timing timing;
    std::array<Bird, 8> birds;
};
} // namespace Litho::Music
