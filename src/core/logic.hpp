#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace c8jh {

enum class Level : uint8_t { Low, High, Z, X };
constexpr Level level(bool high) { return high ? Level::High : Level::Low; }
constexpr Level invert(Level bit)
{
    return bit == Level::Low ? Level::High : bit == Level::High ? Level::Low : Level::X;
}

struct Byte {
    uint8_t value{};
    uint8_t known{};
    uint8_t driven{};

    static constexpr Byte from(uint8_t v) { return {v, 0xff, 0xff}; }
    static constexpr Byte floating() { return {}; }
    static constexpr Byte unknown() { return {0, 0, 0xff}; }
    constexpr bool valid() const { return known == 0xff; }
    Level bit(int index) const;
    void setBit(int index, Level bit);
    Byte sampled(uint8_t mask = 0xff) const;
    std::string binary() const;
    std::string hex() const;
    bool operator==(const Byte&) const = default;
};

struct Driver { std::string_view name; Byte value; };
struct Bus {
    Byte value;
    uint8_t contention{};
    std::vector<std::string_view> sources;
};
Bus resolve(std::span<const Driver> drivers);
Byte ls245(Byte input, bool enableN);
struct LS245 {
    Byte toA, toB;
    static LS245 transfer(Byte a, Byte b, bool aToB, bool enableN);
};

struct AluOutput {
    uint16_t value;
    bool carry;
};
AluOutput ls181(uint8_t a, uint8_t b, uint8_t select, bool logic, bool carryN);
AluOutput cascade181(uint16_t a, uint16_t b, int nibbles, uint8_t select, bool logic, bool carryN);

class Edge {
public:
    bool rising(bool clock) { const bool result = clock && !last_; last_ = clock; return result; }
private:
    bool last_{};
};

template<uint8_t Mask>
class Latch {
public:
    void update(bool clock, bool clearN, Byte d, bool enable = true)
    {
        const bool rising = edge_.rising(clock);
        if (!clearN) q = Byte::from(0);
        else if (rising && enable) q = d.sampled(Mask);
    }
    Byte q = Byte::from(0);
private:
    Edge edge_;
};
using LS273 = Latch<0xff>;
using LS175 = Latch<0x0f>;
struct LS374 {
    void update(bool clock, Byte d, bool clockEnabled = true);
    Byte output(bool enableN) const;
    Byte q{Byte::from(0)};
private:
    Edge edge_;
};

struct LS74 {
    void update(bool clock, bool clearN, bool presetN, Level d, bool enable = true);
    Level q{Level::Low};
private:
    Edge edge_;
};

struct LS161 {
    void update(bool clock, bool clearN, bool loadN, bool count, Byte d);
    Byte q{Byte::from(0)};
private:
    Edge edge_;
};

enum class ShiftMode { Hold, Right, Left, Load };
struct LS299 {
    void update(bool clock, bool clearN, ShiftMode mode, Byte d, Level serialRight, Level serialLeft);
    Byte output(bool g1N, bool g2N, ShiftMode mode) const;
    Byte q{Byte::from(0)};
private:
    Edge edge_;
};

class Sram6264 {
public:
    void initialize(std::size_t size);
    std::size_t size() const { return size_; }
    Byte peek(uint16_t address) const;
    Byte output(uint16_t address, bool ceN, bool weN, bool oeN) const;
    bool write(uint16_t address, bool ceN, bool weN, Byte value);
    void deposit(uint16_t address, Byte value);
private:
    std::array<Byte, 8192> contents_{};
    std::size_t size_ = 256;
};

struct Eeprom2816 {
    std::array<uint8_t, 2048> bytes{};
    Byte output(uint16_t address, bool ceN, bool oeN, bool weN) const;
    bool program(uint16_t address, uint8_t value, bool ceN, bool weN);
};
}

