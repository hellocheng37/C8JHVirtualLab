#include "core/logic.hpp"

#include <array>

namespace c8jh {
namespace {
constexpr char digits[] = "0123456789ABCDEF";
}

Level Byte::bit(int index) const
{
    const int mask = 1 << index;
    if (!(driven & mask)) return Level::Z;
    if (!(known & mask)) return Level::X;
    return level((value & mask) != 0);
}

void Byte::setBit(int index, Level state)
{
    const auto mask = static_cast<uint8_t>(1 << index);
    value &= static_cast<uint8_t>(~mask);
    known &= static_cast<uint8_t>(~mask);
    driven &= static_cast<uint8_t>(~mask);
    if (state != Level::Z) driven |= mask;
    if (state == Level::High || state == Level::Low) known |= mask;
    if (state == Level::High) value |= mask;
}

Byte Byte::sampled(uint8_t mask) const
{
    return {static_cast<uint8_t>(value & known & mask),
            static_cast<uint8_t>((known & mask) | ~mask), 0xff};
}

std::string Byte::binary() const
{
    std::string result;
    for (int i = 7; i >= 0; --i) result += "01ZX"[static_cast<int>(bit(i))];
    return result;
}

std::string Byte::hex() const
{
    std::string result;
    for (const int shift : {4, 0}) {
        const int mask = 15 << shift;
        if ((known & mask) == mask) result += digits[(value >> shift) & 15];
        else if (!(driven & mask)) result += 'Z';
        else result += 'X';
    }
    return result;
}

Bus resolve(std::span<const Driver> drivers)
{
    Bus result;
    unsigned high = 0;
    unsigned low = 0;
    unsigned unknown = 0;
    for (const auto& driver : drivers) {
        const auto data = driver.value;
        if (!data.driven) continue;
        result.sources.push_back(driver.name);
        high |= data.value & data.known & data.driven;
        low |= ~data.value & data.known & data.driven;
        unknown |= ~data.known & data.driven;
    }
    const unsigned conflict = high & low;
    result.contention = static_cast<uint8_t>(conflict);
    result.value = {static_cast<uint8_t>(high & ~(conflict | unknown)),
                    static_cast<uint8_t>((high | low) & ~(conflict | unknown)),
                    static_cast<uint8_t>(high | low | unknown)};
    return result;
}

Byte ls245(Byte input, bool enableN)
{
    return enableN ? Byte::floating() : input.sampled();
}

LS245 LS245::transfer(Byte a, Byte b, bool aToB, bool enableN)
{
    return {ls245(b, enableN || aToB), ls245(a, enableN || !aToB)};
}

void LS374::update(bool clock, Byte d, bool clockEnabled)
{
    if (edge_.rising(clock) && clockEnabled) q = d.sampled();
}
Byte LS374::output(bool enableN) const
{
    return ls245(q, enableN);
}

AluOutput ls181(uint8_t aPin, uint8_t bPin, uint8_t select, bool logic, bool carryN)
{
    const int a = aPin & 15;
    const int b = bPin & 15;
    const int n = b ^ 15;
    const std::array<int, 16> arithmetic = {
        a, a | b, a | n, 15, a + (a & n), (a | b) + (a & n), a + n, (a & n) + 15,
        a + (a & b), a + b, (a | n) + (a & b), (a & b) + 15, a + a, (a | b) + a,
        (a | n) + a, a + 15
    };
    const std::array<int, 16> boolean = {
        ~a, ~(a | b), ~a & b, 0, ~(a & b), ~b, a ^ b, a & n,
        ~a | b, ~(a ^ b), b, a & b, 15, a | n, a | b, a
    };
    const int total = arithmetic[select & 15] + !carryN;
    // The carry generator is independent of the mode switch.
    return {static_cast<uint16_t>((logic ? boolean[select & 15] : total) & 15), total > 15};
}

AluOutput cascade181(uint16_t a, uint16_t b, int nibbles, uint8_t select, bool logic, bool carryN)
{
    uint16_t value = 0;
    for (int part = 0; part < nibbles; ++part) {
        const int shift = part * 4;
        const auto output = ls181(static_cast<uint8_t>(a >> shift), static_cast<uint8_t>(b >> shift),
                                  select, logic, carryN);
        value |= static_cast<uint16_t>(output.value << shift);
        carryN = !output.carry;
    }
    return {value, !carryN};
}

void LS74::update(bool clock, bool clearN, bool presetN, Level d, bool enable)
{
    const bool rising = edge_.rising(clock);
    if (!clearN && !presetN) q = Level::X;
    else if (!clearN) q = Level::Low;
    else if (!presetN) q = Level::High;
    else if (rising && enable) q = d == Level::Z ? Level::X : d;
}

void LS161::update(bool clock, bool clearN, bool loadN, bool count, Byte d)
{
    const bool rising = edge_.rising(clock);
    if (!clearN) q = Byte::from(0);
    else if (rising && !loadN) q = d.sampled(15);
    else if (rising && count) q = q.valid() ? Byte::from((q.value + 1) & 15) : Byte::unknown().sampled(15);
}

void LS299::update(bool clock, bool clearN, ShiftMode mode, Byte d, Level right, Level left)
{
    const bool rising = edge_.rising(clock);
    if (!clearN) { q = Byte::from(0); return; }
    if (!rising) return;
    if (mode == ShiftMode::Load) q = d.sampled();
    if (mode == ShiftMode::Hold || mode == ShiftMode::Load) return;
    Byte next;
    const int offset = mode == ShiftMode::Right ? 1 : -1;
    for (int i = 0; i < 8; ++i) {
        const int index = i + offset;
        next.setBit(i, index < 0 ? left : index > 7 ? right : q.bit(index));
    }
    q = next.sampled();
}

Byte LS299::output(bool g1N, bool g2N, ShiftMode mode) const
{
    return g1N || g2N || mode == ShiftMode::Load ? Byte::floating() : q;
}

void Sram6264::initialize(std::size_t size)
{
    size_ = size == 8192 ? 8192 : 256;
    contents_.fill(Byte::from(0));
}
Byte Sram6264::peek(uint16_t address) const
{
    return address < size_ ? contents_[address] : Byte::unknown();
}
Byte Sram6264::output(uint16_t address, bool ceN, bool weN, bool oeN) const
{
    return ceN || !weN || oeN ? Byte::floating() : peek(address);
}
bool Sram6264::write(uint16_t address, bool ceN, bool weN, Byte value)
{
    if (ceN || weN || address >= size_) return false;
    deposit(address, value);
    return true;
}
void Sram6264::deposit(uint16_t address, Byte value)
{
    if (address < size_) contents_[address] = value.sampled();
}

Byte Eeprom2816::output(uint16_t address, bool ceN, bool oeN, bool weN) const
{
    return ceN || oeN || !weN ? Byte::floating() : Byte::from(bytes[address & 0x7ff]);
}
bool Eeprom2816::program(uint16_t address, uint8_t value, bool ceN, bool weN)
{
    if (ceN || weN) return false;
    bytes[address & 0x7ff] = value;
    return true;
}
}

