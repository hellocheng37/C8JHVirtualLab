#pragma once

#include "core/machine.hpp"

namespace c8jh {
enum class Experiment : int { Alu8, Carry, Alu16, Shifter, Memory, Controller };
struct GuideStep { std::string_view title, instructions; };
struct Guide {
    std::string_view title, objective, wiring, diagram, reference;
    std::vector<GuideStep> steps;
};
const Guide& guide(Experiment experiment);

// A single physical operation, a related switch bank, or a simulator command.
enum class GuideOp {
    Power, Switch, Input, Function, Timing, Routing, Width, Jumper, Mode,
    Cable, HighCable, Links, Reset, Pulse, Start, Install, Instruction
};
struct GuideAction {
    GuideOp op;
    int value{};
    Switch key{};
};
Wiring guideWiring(Experiment experiment);
std::vector<GuideAction> guideActions(Experiment experiment, int step, int variant);
void applyGuideAction(Machine& machine, Experiment experiment, const GuideAction& action);
void applyGuideStep(Machine& machine, Experiment experiment, int step, int variant = 0);
struct Observation { std::string expected, actual; bool match; };
Observation observe(const Machine& machine, Experiment experiment, int variant = 0);
void selectAlu(Machine& machine, uint8_t select, bool logic, bool carryN);
void configure(Machine& machine, Experiment experiment);
}

