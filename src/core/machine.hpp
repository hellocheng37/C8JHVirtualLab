#pragma once

#include "core/microcode.hpp"

#include <bitset>
#include <deque>
#include <optional>

namespace c8jh {
enum class Switch : uint8_t {
    S3, S2, S1, S0, M, CN, LDDR1, LDDR2, LDDR3, LDDR4, ALUB, SWB,
    AR, CE, WE, LDAR, B299, SWC, SWA, LDPC, PCB, LoadLed, RunEnable, Continuous, Clear, Count
};
std::string_view switchName(Switch control);
enum class Clock : uint8_t { None, SP, TS1, T1, TS2, T2, TS3, T3, TS4, T4 };
std::string_view clockName(Clock clock);
enum class Mode : uint8_t { Manual, Write, Read, Run };

struct C8JHHardwareProfile {
    std::size_t ramSize = 256;
    static constexpr std::size_t experimentRomWords = 64;
    static constexpr std::size_t productRomBytes = 1024;
};
struct Wiring {
    std::array<bool, 8> ja{false,false,false,false,true,true,false,true};
    std::array<bool, 10> j{true,true,true,true,false,false,false,true,true,false};
    bool cpldEnabled{}, peripheralEnabled{};
    bool ribbon{true};
    bool highRibbon{};
    bool cnLink{};
    bool ziLink{};
    bool forceLink{};
    uint8_t externalSocket{};      // EXJ1–EXJ3
    uint8_t internalSocket{2};     // BUS1–BUS3
    uint8_t highSocket{1};        // KBUS0–KBUS1
};
struct State {
    C8JHHardwareProfile profile;
    Wiring wiring;
    bool power{true};
    uint8_t kd{}, highAddress{}, uaSwitch{};
    uint32_t mkSwitch{};
    std::bitset<static_cast<std::size_t>(Switch::Count)> panel;
    std::bitset<static_cast<std::size_t>(Switch::Count)> control;
    Mode mode{Mode::Manual};
    Clock phase{Clock::None};
    bool rising{};
    std::bitset<10> clockHigh;
    std::array<LS273,4> dr;
    std::array<LS374,3> r;
    LS273 address, ir;
    LS374 output;
    LS161 pcLow, pcHigh;
    LS299 shift;
    LS74 carry, zero;
    Sram6264 ram;
    std::array<Eeprom2816,3> eeprom;
    std::bitset<64> romSet;
    std::bitset<8192> ramSet;
    std::array<LS74,6> microAddressLatch;
    std::array<LS273,2> microCommandBytes;
    LS175 microCommandTail;
    bool extendedFileAddress{};
    std::string microcodeMarker{"\xef\xbc\x84"};
    uint8_t microAddress{}, nextAddress{};
    uint32_t instruction{};
    std::string fault;
    Bus bus, external, highBus;
    std::optional<AluOutput> alu;
    bool signal(Switch key) const;
    bool switchValue(Switch key) const;
    bool wide() const;
    uint16_t ramAddress() const;
    Byte pc() const;
    uint32_t rom(uint8_t address) const;
};
struct Sample {
    uint64_t tick{};
    std::string event;
    Mode mode{};
    Clock phase{};
    bool rising{};
    Level cy{}, zi{};
    std::bitset<static_cast<std::size_t>(Switch::Count)> controls;
    Byte bus, address;
    uint8_t microAddress{};
    uint32_t instruction{};
    uint8_t contention{};
    std::optional<std::pair<uint16_t, Byte>> memoryWrite;
};
class Machine {
public:
    Machine();
    const State& state() const { return state_; }
    const std::deque<Sample>& history() const { return samples_; }
    std::size_t cursor() const { return cursor_; }
    void reset();
    void power(bool on);
    void setSwitch(Switch key, bool high);
    void setInput(uint8_t value);
    void setHighAddress(uint8_t value);
    void setWiring(Wiring value);
    void phase(Clock signal, bool high);
    void pulse(Clock signal);
    void setMode(Mode mode);
    void setPanelAddress(uint8_t address);
    void setPanelWord(uint32_t word);
    void start();
    bool microStep();
    bool instructionStep();
    void selectRAM(std::size_t bytes);
    void deposit(uint16_t address, Byte value);
    bool install(const ProgramImage& program);
    ProgramImage program() const;
    void seek(std::size_t index);
private:
    void record(std::string note);
    void settle();
    void edge(Clock clock, bool high);
    void clockFrame();
    void writeRom(uint8_t address, uint32_t word);
    State state_;
    std::deque<State> snapshots_;
    std::deque<Sample> samples_;
    std::size_t cursor_{};
    uint64_t tick_{};
    std::optional<std::pair<uint16_t, Byte>> memoryWrite_;
};
}
