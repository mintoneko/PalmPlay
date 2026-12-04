#include "../src/GestureState.h"
#include <cstdlib>
#include <iostream>
#include <limits>

using Phase = GestureState::Phase;
static const Pose palm{true, .75f, .5f, .5f};
static const Pose neutral{false, .75f, .5f, .5f};
static const Pose pinch{false, .26f, .5f, .5f};

static void expect(bool passed, const char *description) {
    if (passed) return;
    std::cerr << description << '\n';
    std::exit(1);
}

int main() {
    GestureState state;
    const auto phase = [&](const std::optional<Pose> &p, int t, int hold=550) {
        return state.update(p, t, hold).phase;
    };
    expect(phase(palm, 0) == Phase::Holding, "palm must dwell");
    expect(phase(palm, 300) == Phase::Holding, "partial hold must not toggle");
    expect(phase(palm, 550) == Phase::Toggled, "continuous hold toggles once");
    expect(phase(palm, 750) == Phase::Unchanged, "holding does not toggle twice");
    phase(std::nullopt, 900); phase(std::nullopt, 975);
    expect(phase(palm, 1050) == Phase::Unchanged, "brief tracking loss must not rearm palm");
    phase(palm, 1300); phase(palm, 1550);
    expect(phase(palm, 1750) == Phase::Unchanged, "long continued pose must not toggle again");
    phase(neutral, 1900); phase(palm, 2000); phase(palm, 2250);
    expect(phase(palm, 2550) == Phase::Toggled, "neutral hand rearms palm");
    state.reset();
    phase(palm, 0);
    expect(phase(palm, 700) == Phase::Holding, "frame gaps must not finish a hold");
    phase(palm, 950); phase(std::nullopt, 1000);
    expect(phase(palm, 1050) == Phase::Holding, "missed frame resets incomplete hold");

    state.reset();
    expect(phase(pinch, 0) == Phase::Unchanged, "accidental pinch must not begin dragging");
    expect(phase(pinch, 120) == Phase::Pinched, "confirmed pinch sets anchor");
    expect(phase(Pose{false, .25f, .63f, .63f}, 180) == Phase::Unchanged, "diagonal must not pick an axis");
    auto move = state.update(Pose{false, .49f, .85f, .52f}, 240, 550);
    expect(move.phase == Phase::Seek && move.delta > 0, "horizontal midpoint drift seeks right");
    expect(phase(Pose{false, .3f, .52f, .95f}, 300) == Phase::Seek, "axis is locked");
    expect(phase(neutral, 360) == Phase::Waiting, "release ends drag");
    phase(pinch, 450); phase(pinch, 560);
    move = state.update(Pose{false, .29f, .5f, .30f}, 620, 550);
    expect(move.phase == Phase::Volume && move.delta < 0, "upward pinch adjusts volume");
    phase(std::nullopt, 700); phase(std::nullopt, 800);
    expect(phase(pinch, 900) == Phase::Unchanged, "lost track cancels drag");
    expect(phase(Pose{false, .25f, std::numeric_limits<float>::quiet_NaN(), .5f}, 1000)
           == Phase::Waiting, "invalid samples are harmless");
    expect(phase(pinch, 1100) == Phase::Unchanged, "invalid sample cannot arm pinch");
    std::cout << "Palm hold, tracking dropout, pinch, axis lock and invalid samples passed\n";
}
