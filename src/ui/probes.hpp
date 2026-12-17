#pragma once

#include "core/machine.hpp"

#include <QRectF>
#include <QString>
#include <vector>

namespace c8jh::ui {
enum class Probe {
    External, Internal, HighBus, Input, Dr1, Dr2, Dr3, Dr4, Alu, HighAlu,
    Shift, Flags, Address, Ram, Registers, R0, R1, R2, Pc, Ir, Output,
    MicroAddress, MicroWord, Rom, Timing, Cpld, Expansion
};
struct ChipSite { QRectF bounds; QString name; Probe probe; int busBit{-1}; };
struct Reading { QString title, values, explanation; };
Reading inspect(const State& state, Probe probe);
Reading inspectChip(const State& state,const ChipSite& chip);
namespace panel { const std::vector<ChipSite>& chipSites(); }
}
