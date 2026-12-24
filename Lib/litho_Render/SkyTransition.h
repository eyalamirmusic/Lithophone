#pragma once

#include <EACPModelsBlocks/Sky/Atmosphere.h>

namespace Litho::Render
{
// An atmosphere that follows a changing target without holding a frame up. A
// new sky's tables are built a part each frame while the one shown moves evenly
// between the last two finished ones. A target that drifts is followed a few
// frames behind; one that jumps is reached over a second or so.
class SkyTransition
{
public:
    using Settings = EACPModels::Blocks::AtmosphereSettings;

    void setTarget(const Settings& settings) { wanted = settings; }

    // Takes a few milliseconds.
    void jumpTo(const Settings& settings);

    // Once a frame. Returns whether another sky is shown than before.
    bool advance(float seconds);

    bool isSettled() const;
    const EACPModels::Blocks::Atmosphere& getShown() const { return shown; }

private:
    void takeFinished();
    void buildPart(float seconds);
    bool moveOn(float seconds);

    EACPModels::Blocks::Atmosphere shown;
    EACPModels::Blocks::Atmosphere from;
    EACPModels::Blocks::Atmosphere to;
    EACPModels::Blocks::Atmosphere next;

    Settings wanted;
    Settings newest;
    float secondsBuilding = 0.f;
    float secondsOnTheWay = 0.f;
    float secondsMoved = 0.f;
    bool isBuilding = false;
    bool isFinished = false;
    bool isMoving = false;
};
} // namespace Litho::Render
