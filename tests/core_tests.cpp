#include "core/experiments.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace c8jh;
namespace {
void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void alu()
{
    for (int a = 0; a < 16; ++a) for (int b = 0; b < 16; ++b) {
        const int n = 15 ^ b;
        const int arithmetic[]{a,a|b,a|n,-1,a+(a&n),(a|b)+(a&n),a-b-1,(a&n)-1,
            a+(a&b),a+b,(a|n)+(a&b),(a&b)-1,a*2,(a|b)+a,(a|n)+a,a-1};
        const int logic[]{a^15,(a|b)^15,(a^15)&b,0,(a&b)^15,n,a^b,a&n,
            (a^15)|b,(a^b)^15,b,a&b,15,a|n,a|b,a};
        for (int s = 0; s < 16; ++s) {
            for (const bool carryN : {true, false}) {
                check(ls181(uint8_t(a),uint8_t(b),uint8_t(s),false,carryN).value == ((arithmetic[s] + !carryN) & 15), "181 arithmetic");
                check(ls181(uint8_t(a),uint8_t(b),uint8_t(s),true,carryN).value == logic[s], "181 logic");
            }
        }
    }
    auto output = cascade181(0x55,0xaa,2,9,false,true);
    check(output.value == 0xff && !output.carry, "addition no carry");
    output = cascade181(0x55,0xaa,2,9,false,false);
    check(output.value == 0 && output.carry, "addition carry");
    check(cascade181(0x7c69,0x1234,4,6,false,false).value == 0x6a35, "16-bit subtraction");
    check(cascade181(0x1234,0x7c69,4,6,false,false).value == 0x95cb, "16-bit negative subtraction");
}
void chips()
{
    LS273 d;
    d.update(true,true,Byte::from(0x35));
    d.update(true,true,Byte::from(0x48));
    check(d.q == Byte::from(0x35), "273 only captures rising edge");
    d.update(false,false,Byte::from(0x48));
    check(d.q == Byte::from(0), "273 async clear");
    LS175 four;
    four.update(true,true,Byte::from(0xfa));
    check(four.q == Byte::from(10), "175 four bits");
    LS374 output;
    output.update(true,Byte::from(0x48),false);
    check(output.q == Byte::from(0), "374 disabled");
    output.update(false,Byte::floating());
    output.update(true,Byte::floating());
    check(output.q == Byte::unknown(), "374 captures uncertain input");
    check(output.output(true) == Byte::floating(), "374 output enable");
    LS74 ff;
    ff.update(false,true,false,Level::Low);
    check(ff.q == Level::High, "74 async preset");
    ff.update(true,true,true,Level::Low,false);
    check(ff.q == Level::High, "74 gated edge");
    LS161 counter;
    counter.update(true,true,false,false,Byte::from(15));
    check(counter.q.value == 15, "161 synchronous parallel load");
    counter.update(false,true,true,true,Byte::from(0));
    counter.update(true,true,true,true,Byte::from(0));
    check(counter.q == Byte::from(0), "161 wraps");
    LS299 shift;
    shift.update(true,true,ShiftMode::Load,Byte::from(0x35),Level::Low,Level::Low);
    check(shift.q.value == 0x35 && shift.output(false,false,ShiftMode::Load) == Byte::floating(), "299 load and tri-state");
    shift.update(false,true,ShiftMode::Right,Byte::floating(),Level::High,Level::Low);
    shift.update(true,true,ShiftMode::Right,Byte::floating(),Level::High,Level::Low);
    check(shift.q.value == 0x9a, "299 right serial");
    check(ls245(Byte::from(0x35),true) == Byte::floating(), "245 disable");
    const auto transceiver = LS245::transfer(Byte::from(0x35),Byte::from(0x48),false,false);
    check(transceiver.toA == Byte::from(0x48) && transceiver.toB == Byte::floating(), "245 direction");
    const std::array conflicting{Driver{"A",Byte::from(0xaa)},Driver{"B",Byte::from(0x55)}};
    const auto bus = resolve(conflicting);
    check(bus.value == Byte::unknown() && bus.contention == 0xff && bus.sources.size() == 2, "bus contention");
    check(resolve({}).value == Byte::floating(), "floating bus");
    const std::array unknown{Driver{"A",Byte::unknown()},Driver{"B",Byte::from(0)}};
    check(resolve(unknown).contention == 0 && resolve(unknown).value == Byte::unknown(), "unknown distinct from contention");
    Sram6264 ram;
    ram.initialize(8192);
    check(!ram.write(8191,true,false,Byte::from(0xa5)), "SRAM deselect");
    check(ram.write(8191,false,false,Byte::from(0xa5)), "SRAM write");
    check(ram.output(8191,false,true,false) == Byte::from(0xa5), "SRAM read");
    check(ram.output(8191,false,true,true) == Byte::floating(), "SRAM output disable");
    Eeprom2816 chip;
    check(chip.program(2047,0x9d,false,false), "EEPROM program");
    check(chip.output(2047,false,false,true) == Byte::from(0x9d), "EEPROM read");
    check(chip.output(2047,false,false,false) == Byte::floating(), "EEPROM no drive when writing");
}
void formats()
{
    const auto word = MicroWord::decode(0x959a01);
    check(word.select == 9 && word.carryN && word.a == 1 && word.b == 5 && word.c == 0 && word.next == 1,
          "manual instruction decode");
    for (uint32_t bits = 0; bits <= 0xffffff; bits += 17) {
        check(MicroWord::decode(bits).encode() == bits, "micro instruction encode");
    }
    for (const std::string marker : {"$","\xef\xbc\x84","\xa1\xe7"}) {
        for (const bool four : {false,true}) {
            const auto parsed = loadMicrocode(marker + "M" + (four ? "0000" : "00") + "959A01\n"
                                           + marker + "P" + (four ? "0044" : "44") + "66\n");
            check(parsed && parsed.image.rom.at(0) == 0x959a01 && parsed.image.ram.at(0x44) == 0x66, "microcode parser");
            const auto restored = loadMicrocode(saveMicrocode(parsed.image));
            check(restored && restored.image.rom == parsed.image.rom && restored.image.ram == parsed.image.ram
                && restored.image.format == marker && restored.image.extendedAddress == four, "microcode round trip");
        }
    }
    check(!loadMicrocode("$M40959A01\n") && !loadMicrocode("$M00000000\n$M00000001\n"), "microcode invalid");
    Machine m;
    const auto zero=loadMicrocode("$P4400\n$M00000000\n");
    check(zero && m.install(zero.image) && m.program().ram.at(0x44)==0 && m.program().format=="$", "explicit zero survives machine export");
    check(manualProgram().rom.size() == 25 && manualProgram().rom.at(0x0d) == 0x048201, "manual ROM preserved");
}
void guides()
{
    for (int id = 0; id < 6; ++id) {
        const auto exp = static_cast<Experiment>(id);
        const int cases[]{2,2,3,7,1,1};
        for (int variant = 0; variant < cases[id]; ++variant) {
            Machine m;
            for (int i = 0; i < static_cast<int>(guide(exp).steps.size()); ++i) applyGuideStep(m,exp,i,variant);
            const auto v = observe(m,exp,variant);
            if (!v.match) throw std::runtime_error("Experiment " + std::to_string(id+1) + ": expected " + v.expected + ", actual " + v.actual);
        }
    }
    Machine m;
    const auto exp = Experiment::Carry;
    for (int i = 0; i < 4; ++i) applyGuideStep(m,exp,i,1);
    m.setSwitch(Switch::CN,true);
    check(m.state().bus.value.value == 0 && m.state().carry.q == Level::High, "carry feedback");
    selectAlu(m,0,false,true);
    m.pulse(Clock::T3);
    check(m.state().carry.q == Level::High, "T3 independent of T4");
    m.setSwitch(Switch::AR,true);
    m.pulse(Clock::T4);
    check(m.state().carry.q == Level::High, "AR holds carry");
    m.setSwitch(Switch::AR,false);
    m.pulse(Clock::T4);
    check(m.state().carry.q == Level::Low, "manual clears carry");
}
void controller()
{
    Machine m;
    configure(m,Experiment::Controller);
    check(m.install(teachingProgram()), "teaching program installed");
    m.setInput(0x35);
    check(m.microStep() && m.state().microAddress == 0 && m.state().nextAddress == 0x13, "P4 panel branch");
    check(m.microStep() && m.state().microAddress == 0x13 && m.state().nextAddress == 1, "T2 progression");
    check(m.instructionStep() && m.state().r[0].q == Byte::from(0x35), "IN");
    check(m.instructionStep() && m.state().r[0].q == Byte::from(0x47), "ADD");
    check(m.instructionStep() && m.state().ram.peek(0x41) == Byte::from(0x47), "STA");
    check(m.instructionStep() && m.state().output.q == Byte::from(0x47), "OUT");
    check(m.instructionStep() && m.state().pc() == Byte::from(0), "JMP");
    const auto last=m.cursor();
    m.seek(last-1);
    check(m.state().rising && m.state().phase == Clock::T4, "rewind phase");
    m.seek(last);
    check(!m.state().rising, "redo phase");

    m.setMode(Mode::Write);
    m.setPanelAddress(0x3e);
    m.setPanelWord(0x123456);
    m.start();
    check(m.state().romSet[0x3e] && m.state().rom(0x3e) == 0x123456, "EEPROM program panel");
    m.setMode(Mode::Read);
    m.start();
    check(m.state().instruction == 0x123456, "EEPROM read panel");
    m.setMode(Mode::Run);
    m.reset();
    m.deposit(1,Byte::from(0x40));
    check(m.instructionStep() && m.instructionStep(), "SUB exercise setup");
    auto wiring = m.state().wiring;
    wiring.forceLink = true;
    m.setWiring(wiring);
    m.setPanelAddress(static_cast<uint8_t>(~0x19));
    check(m.instructionStep() && m.state().r[0].q == Byte::from(0x23), "SUB");
}
}
int main()
{
    try { alu(); chips(); formats(); guides(); controller(); }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    std::cout << "5 regression groups passed (all 6 experiment guides)\n";
    return EXIT_SUCCESS;
}

