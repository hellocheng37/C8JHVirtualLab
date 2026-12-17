#include "core/machine.hpp"

#include <algorithm>
#include <utility>

namespace c8jh {
namespace {
constexpr std::size_t index(Switch control) { return static_cast<std::size_t>(control); }
constexpr std::size_t maxHistory = 768;
constexpr uint8_t known = 0xff;
bool autoControl(const State& state) { return state.mode == Mode::Run && !state.wiring.ja[5]; }
uint8_t select(const State& state)
{
    return static_cast<uint8_t>((state.signal(Switch::S3) << 3) | (state.signal(Switch::S2) << 2)
        | (state.signal(Switch::S1) << 1) | int(state.signal(Switch::S0)));
}
ShiftMode shiftMode(const State& state)
{
    constexpr std::array modes{ShiftMode::Hold, ShiftMode::Left, ShiftMode::Right, ShiftMode::Load};
    return modes[select(state) & 3];
}
std::optional<Level> carryPin(const State& state)
{
    if (!autoControl(state) && !state.signal(Switch::AR)) {
        if (state.carry.q == Level::High) return Level::Low;
        if (state.carry.q == Level::X) return {};
    }
    return level(state.signal(Switch::CN));
}
int registerSource(const State& state, uint8_t field)
{
    if (field == 3) return 2;
    if (field != 1 && field != 2) return 3;
    if (!state.ir.q.valid()) return -1;
    return (field == 1 ? state.ir.q.value >> 2 : state.ir.q.value) & 3;
}
}
std::string_view switchName(Switch control)
{
    constexpr std::array<std::string_view, index(Switch::Count)> names{
        "S3","S2","S1","S0","M","CN","LDDR1","LDDR2","LDDR3","LDDR4","ALUB","SWB",
        "AR","CE","WE","LDAR / OUTW/R","299B","SWC","SWA","LDPC","PCB","LOAD / LEDB",
        "运行控制","运行方式","总清拨杆"
    };
    return names[index(control)];
}
std::string_view clockName(Clock clock)
{
    constexpr std::array<std::string_view,10> names{"—","SP","TS1","T1","TS2","T2","TS3","T3","TS4","T4"};
    return names[static_cast<std::size_t>(clock)];
}

bool State::signal(Switch key) const { return control[index(key)]; }
bool State::switchValue(Switch key) const { return panel[index(key)]; }
bool State::wide() const { return !wiring.j[7] && !wiring.j[8] && !autoControl(*this); }
uint16_t State::ramAddress() const { return static_cast<uint16_t>((highAddress << 8) | address.q.value); }
Byte State::pc() const
{
    return {static_cast<uint8_t>((pcHigh.q.value << 4) | (pcLow.q.value & 15)),
            static_cast<uint8_t>((pcHigh.q.known << 4) | (pcLow.q.known & 15)), known};
}
uint32_t State::rom(uint8_t addressValue) const
{
    uint32_t word = 0;
    for (const auto& chip : eeprom) word = (word << 8) | chip.output(addressValue & 63, false, false, true).value;
    return word;
}
Machine::Machine()
{
    state_.ram.initialize(state_.profile.ramSize);
    record("上电");
}
void Machine::record(std::string note)
{
    settle();
    while (!samples_.empty() && samples_.size() > cursor_ + 1) {
        samples_.pop_back();
        snapshots_.pop_back();
    }
    snapshots_.push_back(state_);
    samples_.push_back({tick_++, std::move(note), state_.mode, state_.phase, state_.rising, state_.carry.q, state_.zero.q,
                        state_.control, state_.bus.value, state_.address.q, state_.microAddress, state_.instruction,
                        state_.bus.contention, std::exchange(memoryWrite_, std::nullopt)});
    if (samples_.size() > maxHistory) {
        samples_.pop_front();
        snapshots_.pop_front();
    }
    cursor_ = samples_.size() - 1;
}
void Machine::seek(std::size_t indexValue)
{
    if (indexValue >= snapshots_.size()) return;
    cursor_ = indexValue;
    state_ = snapshots_[cursor_];
}
void Machine::reset()
{
    state_.dr = {};
    state_.r = {};
    state_.address = {};
    state_.ir = {};
    state_.output = {};
    state_.pcLow = {};
    state_.pcHigh = {};
    state_.shift = {};
    state_.carry = {};
    state_.zero = {};
    state_.phase = Clock::None;
    state_.rising = false;
    state_.clockHigh.reset();
    state_.microAddressLatch = {};
    state_.microCommandBytes = {};
    state_.microCommandTail = {};
    state_.microAddress = 0;
    state_.nextAddress = 0;
    state_.instruction = 0;
    state_.highAddress = 0;
    state_.fault.clear();
    record("系统总清");
}
void Machine::power(bool on)
{
    if (state_.power == on) return;
    state_.power = on;
    if (on) reset();
    else {
        state_.phase = Clock::None;
        state_.rising = false;
        record("电源关闭");
    }
}
void Machine::setSwitch(Switch key, bool high)
{
    state_.panel.set(index(key), high);
    if (index(key)<=index(Switch::CN)) {
        const auto mask=static_cast<uint8_t>(1u<<(index(Switch::CN)-index(key)));
        state_.uaSwitch=static_cast<uint8_t>((state_.uaSwitch&~mask)|(high ? mask : 0));
    }
    record(std::string(switchName(key)) + (high ? " = 1" : " = 0"));
}
void Machine::setInput(uint8_t value)
{
    state_.kd = value;
    record("KD = " + hex(value, 2));
}
void Machine::setHighAddress(uint8_t value)
{
    state_.highAddress = state_.profile.ramSize == 8192 ? value & 31 : 0;
    record("A12…A8 = " + hex(state_.highAddress, 2));
}
void Machine::setWiring(Wiring value)
{
    value.externalSocket=std::min<uint8_t>(2,value.externalSocket);
    value.internalSocket=std::min<uint8_t>(2,value.internalSocket);
    value.highSocket=std::min<uint8_t>(1,value.highSocket);
    state_.wiring = value;
    record("接线配置");
}
void Machine::setMode(Mode mode)
{
    state_.mode = mode;
    state_.wiring.ja[5] = mode == Mode::Manual;
    if (mode != Mode::Manual) {
        state_.wiring.j[3] = false;
        state_.wiring.ja[7] = false;
    }
    state_.fault.clear();
    constexpr std::array names{"手动控制","编程写入","编程读出","微程序运行"};
    record(names[static_cast<int>(mode)]);
}
void Machine::setPanelAddress(uint8_t address)
{
    state_.uaSwitch = address & 63;
    for (std::size_t i=0;i<=index(Switch::CN);++i)
        state_.panel.set(i,(state_.uaSwitch&(1u<<(index(Switch::CN)-i)))!=0);
    if (state_.power && state_.mode == Mode::Run && state_.wiring.forceLink) {
        const auto asserted = static_cast<uint8_t>((~address) & 63);
        state_.microAddress |= asserted;
        state_.nextAddress |= asserted;
    }
    record("UA 开关 = " + hex(state_.uaSwitch, 2));
}
void Machine::setPanelWord(uint32_t word)
{
    state_.mkSwitch = word & 0xffffff;
    record("MK 开关 = " + hex(state_.mkSwitch, 6));
}
void Machine::selectRAM(std::size_t bytes)
{
    if (state_.profile.ramSize == bytes || (bytes != 256 && bytes != 8192)) return;
    const auto old = state_.ram;
    state_.profile.ramSize = bytes;
    state_.ram.initialize(bytes);
    for (uint16_t i = 0; i < std::min(old.size(), bytes); ++i) state_.ram.deposit(i, old.peek(i));
    state_.highAddress = 0;
    for (std::size_t address = bytes; address < state_.ramSet.size(); ++address) state_.ramSet.reset(address);
    record(bytes == 8192 ? "6264 全地址 8 KB" : "C8JH 实验地址 256 B");
}
void Machine::deposit(uint16_t address, Byte value)
{
    if (address >= state_.profile.ramSize) return;
    state_.ram.deposit(address, value);
    state_.ramSet.set(address);
    memoryWrite_ = std::pair{address, value};
    record("监视器写入 RAM[" + hex(address, 4) + "]");
}
void Machine::writeRom(uint8_t address, uint32_t word)
{
    for (std::size_t i = 0; i < state_.eeprom.size(); ++i)
        state_.eeprom[i].program(address, static_cast<uint8_t>(word >> ((2 - i) * 8)), false, false);
    state_.romSet.set(address);
}
bool Machine::install(const ProgramImage& program)
{
    if ((!program.ram.empty() && program.ram.rbegin()->first >= state_.ram.size())
        || (!program.rom.empty() && program.rom.rbegin()->first >= state_.romSet.size())) return false;
    if (!program.rom.empty()) {
        state_.romSet.reset();
        state_.eeprom = {};
        for (const auto& [address, word] : program.rom) writeRom(static_cast<uint8_t>(address), word);
    }
    for (const auto& [address, data] : program.ram) {
        state_.ram.deposit(address, Byte::from(data));
        state_.ramSet.set(address);
    }
    state_.microcodeMarker = program.format;
    state_.extendedFileAddress = program.extendedAddress;
    state_.fault.clear();
    record("导入实验映像");
    return true;
}
ProgramImage Machine::program() const
{
    ProgramImage result;
    result.format = state_.microcodeMarker;
    result.extendedAddress = state_.extendedFileAddress;
    for (uint16_t i = 0; i < state_.romSet.size(); ++i)
        if (state_.romSet[i]) result.rom[i] = state_.rom(static_cast<uint8_t>(i));
    for (uint16_t i = 0; i < state_.ram.size(); ++i) {
        const auto byte = state_.ram.peek(i);
        if (byte.valid() && state_.ramSet[i]) result.ram[i] = byte.value;
    }
    return result;
}

void Machine::settle()
{
    state_.control = state_.panel;
    state_.alu.reset();
    state_.bus = {};
    state_.external = {};
    state_.highBus = {};
    if (!state_.power) { state_.control.reset(); return; }
    const bool automatic = autoControl(state_);
    const auto micro = MicroWord::decode(state_.instruction);
    if (automatic) {
        state_.control.reset();
        auto set = [this](Switch id, bool high) { state_.control.set(index(id), high); };
        set(Switch::S3, (micro.select & 8) != 0);
        set(Switch::S2, (micro.select & 4) != 0);
        set(Switch::S1, (micro.select & 2) != 0);
        set(Switch::S0, (micro.select & 1) != 0);
        set(Switch::M, micro.logic);
        set(Switch::CN, micro.carryN);
        set(Switch::LDDR1, micro.a == 2);
        set(Switch::LDDR2, micro.a == 3);
        set(Switch::ALUB, micro.b != 5);
        set(Switch::B299, micro.b != 4);
        set(Switch::AR, micro.c != 5);
        set(Switch::SWB, micro.io != 0 || micro.we || !state_.fault.empty());
        set(Switch::CE, micro.io != 1 || !state_.fault.empty());
        set(Switch::WE, micro.we);
        set(Switch::LDAR, micro.a == 6);
        set(Switch::LDPC, micro.c == 6);
        set(Switch::PCB, micro.b != 6);
        set(Switch::LoadLed, micro.io == 2 && micro.we);
    }
    const auto qa = state_.dr[0].q;
    const auto qb = state_.dr[1].q;
    const auto ha = state_.dr[2].q;
    const auto hb = state_.dr[3].q;
    const bool logic = state_.signal(Switch::M);
    const auto cn = carryPin(state_);
    const auto fn = select(state_);
    if (qa.valid() && qb.valid() && (cn || logic)) {
        const auto low = cascade181(qa.value, qb.value, 2, fn, logic, cn != Level::Low);
        if (!state_.wide()) state_.alu = low;
        else if (ha.valid() && hb.valid()) {
            const auto high = cascade181(ha.value, hb.value, 2, fn, logic,
                                          state_.wiring.cnLink ? !low.carry : cn != Level::Low);
            state_.alu = AluOutput{static_cast<uint16_t>((high.value << 8) | low.value), high.carry};
        }
    }
    const bool drivenAlu = !state_.signal(Switch::ALUB) && (state_.wiring.ja[2] || automatic);
    const auto segment = [&](int shift) {
        return state_.alu ? Byte::from(static_cast<uint8_t>(state_.alu->value >> shift)) : Byte::unknown();
    };
    const bool shifterOff = state_.signal(Switch::B299) || !(state_.wiring.ja[3] || automatic);
    const auto source = automatic ? registerSource(state_, micro.b) : 3;
    const auto regByte = source == -1 ? Byte::unknown()
        : source == 3 ? Byte::floating() : state_.r[source].output(false);
    const auto memoryByte = state_.address.q.valid()
        ? state_.ram.output(state_.ramAddress(), state_.signal(Switch::CE), !state_.signal(Switch::WE), false)
        : (!state_.signal(Switch::CE) && !state_.signal(Switch::WE) ? Byte::unknown() : Byte::floating());

    const std::array internal{
        Driver{"ALU", ls245(segment(0), !drivenAlu)},
        Driver{"74LS299", state_.shift.output(shifterOff, shifterOff, shiftMode(state_))},
        Driver{"PC", ls245(state_.pc(), state_.signal(Switch::PCB))},
        Driver{"R0–R2", regByte}
    };
    const std::array external{Driver{"KD", ls245(Byte::from(state_.kd), state_.signal(Switch::SWB))},
                              Driver{"RAM", memoryByte}};
    if (state_.wiring.ribbon || automatic) {
        const std::array attached{internal[0],internal[1],internal[2],internal[3],external[0],external[1]};
        state_.bus = resolve(attached);
        state_.external = state_.bus;
    } else {
        state_.bus = resolve(internal);
        state_.external = resolve(external);
    }
    const std::array high{Driver{"ALU-H",ls245(segment(8), !drivenAlu || !state_.wide() || !state_.wiring.highRibbon)}};
    state_.highBus = resolve(high);
}

void Machine::edge(Clock clock, bool high)
{
    const bool automatic = autoControl(state_);
    const auto micro = MicroWord::decode(state_.instruction);
    const auto input = state_.bus.value;
    if (clock == Clock::T2 && automatic) {
        uint8_t address = 0;
        for (int i = 0; i < 6; ++i) {
            auto& flipFlop = state_.microAddressLatch[i];
            flipFlop.update(high, true, true, level(state_.nextAddress & (1u << i)));
            if (flipFlop.q == Level::High) address |= static_cast<uint8_t>(1u << i);
        }
        if (high) state_.microAddress = address;
        const bool present = state_.romSet[state_.microAddress];
        const auto raw = present ? state_.rom(state_.microAddress) : 0u;
        const auto commands = raw >> 6;
        for (int i = 0; i < 2; ++i)
            state_.microCommandBytes[i].update(high, true, Byte::from(static_cast<uint8_t>(commands >> (i * 8))));
        state_.microCommandTail.update(high, true, Byte::from(static_cast<uint8_t>(commands >> 16)));
        if (high) {
            if (!present) state_.fault = "该微地址尚未写入 EEPROM";
            const auto latched = uint32_t(state_.microCommandBytes[0].q.value)
                               | (uint32_t(state_.microCommandBytes[1].q.value) << 8)
                               | (uint32_t(state_.microCommandTail.q.value) << 16);
            state_.instruction = (latched << 6) | (raw & 63);
        }
    }
    if (clock == Clock::T3) {
        const auto address = state_.ramAddress();
        const auto data = state_.external.value;
        if (high && state_.address.q.valid() && state_.ram.write(address, state_.signal(Switch::CE),
                                                               !state_.signal(Switch::WE), data)) {
            state_.ramSet.set(address);
            memoryWrite_ = std::pair{address, data.sampled()};
        }
        state_.address.update(high, true, input, state_.signal(Switch::LDAR));
    }
    if (clock != Clock::T4) return;

    if (high && state_.mode == Mode::Write) writeRom(state_.uaSwitch, state_.mkSwitch);
    if (high && state_.mode == Mode::Read) {
        state_.microAddress = state_.uaSwitch;
        state_.instruction = state_.rom(state_.uaSwitch);
    }
    if (state_.mode == Mode::Read || state_.mode == Mode::Write || !state_.fault.empty()) return;
    constexpr std::array loads{Switch::LDDR1, Switch::LDDR2, Switch::LDDR3, Switch::LDDR4};
    const auto previousAlu = state_.alu;
    const auto mode = shiftMode(state_);
    const bool shiftEnabled = !state_.signal(Switch::B299);
    const bool rotate = shiftEnabled && (mode == ShiftMode::Left || mode == ShiftMode::Right);
    const bool rotateCarry = rotate && state_.signal(Switch::M);
    const auto outgoing = state_.shift.q.bit(mode == ShiftMode::Left ? 7 : 0);

    for (std::size_t i = 0; i < loads.size(); ++i)
        state_.dr[i].update(high, true, input, (i < 2 || state_.wide()) && state_.signal(loads[i]));
    const auto right = rotateCarry ? state_.carry.q : state_.shift.q.bit(0);
    const auto left = rotateCarry ? state_.carry.q : state_.shift.q.bit(7);
    state_.shift.update(high, true, rotate || mode == ShiftMode::Load ? mode : ShiftMode::Hold, input, right, left);

    const auto carry = previousAlu ? level(previousAlu->carry) : Level::X;
    const bool sampleAlu = !state_.signal(Switch::AR) && !rotate;
    state_.carry.update(high, true, true, rotateCarry ? outgoing : carry, sampleAlu || rotateCarry);
    const auto zeroMask = state_.wide() && !state_.wiring.ziLink ? 0x00ff : 0xffff;
    state_.zero.update(high, true, true, previousAlu ? level(!(previousAlu->value & zeroMask)) : Level::X, sampleAlu);

    state_.output.update(high, input, state_.signal(Switch::LoadLed));
    const bool pcLoad = automatic && micro.a == 5 && state_.signal(Switch::LDPC);
    const bool pcCount = state_.signal(Switch::LDPC);
    const auto pcLow = state_.pcLow.q;
    state_.pcLow.update(high, true, !pcLoad, pcCount, input);
    state_.pcHigh.update(high, true, !pcLoad, pcCount && pcLow.valid() && pcLow.value == 15,
                        {static_cast<uint8_t>(input.value >> 4),static_cast<uint8_t>(input.known >> 4),
                         static_cast<uint8_t>(input.driven >> 4)});
    if (!automatic) return;
    state_.ir.update(high, true, input, micro.a == 4);
    const auto destination = state_.ir.q.valid() ? state_.ir.q.value & 3 : 3;
    for (std::size_t i = 0; i < state_.r.size(); ++i)
        state_.r[i].update(high, input, micro.a == 1 && i == static_cast<std::size_t>(destination));
    if (!high) return;
    uint8_t next = micro.next;
    if ((micro.c == 1 || micro.c == 2) && !state_.ir.q.valid()) state_.fault = "IR 不确定，无法选择微地址";
    if (micro.c == 1) next |= static_cast<uint8_t>(state_.ir.q.value >> 4);
    if (micro.c == 2) next |= static_cast<uint8_t>((state_.ir.q.value >> 2) & 3);
    if (micro.c == 3 && (state_.zero.q == Level::High || state_.carry.q == Level::High)) next |= 0x10;
    if (micro.c == 4) next |= static_cast<uint8_t>((state_.switchValue(Switch::SWC) << 1) | int(state_.switchValue(Switch::SWA)));
    state_.nextAddress = next & 63;
}

void Machine::phase(Clock signal, bool high)
{
    const auto channel = static_cast<std::size_t>(signal);
    if (!state_.power || signal == Clock::None || state_.clockHigh[channel] == high) return;
    state_.clockHigh.set(channel, high);
    state_.phase = signal;
    state_.rising = high;
    edge(signal, high);
    record(std::string(clockName(signal)) + (high ? " ↑" : " ↓"));
}
void Machine::pulse(Clock signal)
{
    phase(signal, true);
    phase(signal, false);
}
void Machine::start()
{
    if (!state_.power) return;
    if (state_.mode == Mode::Run) { microStep(); return; }
    clockFrame();
}
void Machine::clockFrame()
{
    pulse(Clock::SP);
    pulse(Clock::TS1);
    if (state_.wiring.j[0]) pulse(Clock::T1);
    pulse(Clock::TS2);
    if (state_.wiring.j[1]) pulse(Clock::T2);
    if (!state_.fault.empty()) return;
    pulse(Clock::TS3);
    if (state_.wiring.j[2]) pulse(Clock::T3);
    pulse(Clock::TS4);
    if (!state_.wiring.j[3]) pulse(Clock::T4);
}
bool Machine::microStep()
{
    if (!state_.power || !autoControl(state_) || !state_.fault.empty()) return false;
    if (state_.wiring.j[3]) {
        state_.fault = "J23 在 SD 位置，微程序需要 TS4";
        record(state_.fault);
        return false;
    }
    if (!state_.wiring.j[1]) {
        state_.fault = "J21 断开，微地址缺少 T2 时钟";
        record(state_.fault);
        return false;
    }
    clockFrame();
    return state_.fault.empty();
}
bool Machine::instructionStep()
{
    for (int step = 0; step < 64; ++step) {
        if (!microStep()) return false;
        if (state_.nextAddress == 1) return true;
    }
    state_.fault = "64 条微指令内未回到取指入口 01H";
    record(state_.fault);
    return false;
}
}

