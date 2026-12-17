#include "ui/probes.hpp"
#include "ui/board.hpp"

#include <QStringList>

namespace c8jh::ui {
namespace {
QString voltage(Level bit)
{
    constexpr std::array values{"0","1","Z","X"};
    return values[static_cast<unsigned>(bit)];
}
QString driversOf(const Bus& bus)
{
    QStringList drivers;
    for (const auto& name : bus.sources) drivers << q(name);
    return drivers.isEmpty() ? QStringLiteral("高阻 Z") : drivers.join(" + ");
}
Reading busReading(QString title,const Bus& bus,QString description)
{
    auto value=QStringLiteral("数据 %1  ·  驱动 %2").arg(q(bus.value.hex()),driversOf(bus));
    if (bus.contention) value+=QStringLiteral("  ·  争用位 %1H").arg(hx(bus.contention));
    return {title,value,description};
}
}
Reading inspect(const State& s,Probe probe)
{
    const auto pin=[&](Switch key){return QString::number(int(s.signal(key)));};
    const auto hexByte=[](Byte byte){return q(byte.hex());};
    const auto bus=hexByte(s.bus.value);
    const auto word=MicroWord::decode(s.instruction);
    switch (probe) {
    case Probe::External: return busReading("外部总线 EXD",s.external,
        QStringLiteral("KD 与 RAM 接在外部数据总线上。手动实验中，接通排线后才能与内部总线交换数据。"));
    case Probe::Internal: return busReading("内部总线 BUSD",s.bus,
        QStringLiteral("Z 表示没有器件驱动，X 表示位值未知。若驱动器输出相反电平，会标出争用位。"));
    case Probe::HighBus: return busReading("扩展总线 KBUS",s.highBus,
        QStringLiteral("16 位运算时接通高位排线，才能在这里观察 ALU 的高 8 位。"));
    case Probe::Input: return {"数据开关与三态门",
        QStringLiteral("KD %1  ·  SWB %2  ·  EXD %3").arg(hx(s.kd),pin(Switch::SWB),hexByte(s.external.value)),
        QStringLiteral("SWB 为 0 时，U51 将 KD 的八位拨码送到外部总线。")};
    case Probe::Dr1: case Probe::Dr2: case Probe::Dr3: case Probe::Dr4: {
        const int i=int(probe)-int(Probe::Dr1);
        const auto ld=static_cast<Switch>(int(Switch::LDDR1)+i);
        return {QStringLiteral("操作数寄存器 DR%1").arg(i+1),
            QStringLiteral("D %1  ·  Q %2  ·  LDDR%3 %4").arg(bus,hexByte(s.dr[i].q)).arg(i+1).arg(pin(ld)),
            (i>=2?QStringLiteral("16 位模式下，"):QString{})+QStringLiteral("置装载信号为 1，T4 上升沿把内部总线 D 锁存到 Q。")};
    }
    case Probe::Alu: case Probe::HighAlu: {
        const bool high=probe==Probe::HighAlu;
        const int i=high?2:0;
        const auto result=high&&!s.wide()?QStringLiteral("未启用"):s.alu?hx((s.alu->value>>(high?8:0))&255):QString("XX");
        return {high?"高 8 位运算器":"低 8 位运算器",
            QStringLiteral("A %1  ·  B %2  ·  F %3\nS %4%5%6%7  ·  M %8  ·  CN %9")
                .arg(hexByte(s.dr[i].q),hexByte(s.dr[i+1].q),result,pin(Switch::S3),pin(Switch::S2),
                     pin(Switch::S1),pin(Switch::S0),pin(Switch::M),pin(Switch::CN)),
            QStringLiteral("两片 74LS181 组成一级 8 位运算器。改变 S 或 M 会改变组合结果，输出门决定结果能否上总线。")};
    }
    case Probe::Shift: return {"移位寄存器 74LS299",
        QStringLiteral("Q %1  ·  299B %2  ·  S1 S0 %3%4").arg(hexByte(s.shift.q),pin(Switch::B299),pin(Switch::S1),pin(Switch::S0)),
        QStringLiteral("S1 S0 选择保持、左移、右移或并行装入。观察 T4 前后的 Q 可看到位移动。")};
    case Probe::Flags: return {"运算标志",
        QStringLiteral("CY %1  ·  ZI %2  ·  AR %3").arg(voltage(s.carry.q),voltage(s.zero.q),pin(Switch::AR)),
        QStringLiteral("在运算实验中，AR 为 0 时，T4 上升沿锁存进位和零标志。")};
    case Probe::Address: return {"地址寄存器 AR",
        QStringLiteral("D %1  ·  Q %2  ·  LDAR %3").arg(bus,hexByte(s.address.q),pin(Switch::LDAR)),
        QStringLiteral("LDAR 为 1 时，T3 上升沿锁存低八位地址。该地址送至 RAM 的地址端。")};
    case Probe::Ram: return {"程序存储器 6264",
        QStringLiteral("地址 %1  ·  单元 %2  ·  CE %3  ·  WE %4")
            .arg(s.address.q.valid()?hx(s.ramAddress(),4):"XXXX",s.address.q.valid()?hexByte(s.ram.peek(s.ramAddress())):"XX",pin(Switch::CE),pin(Switch::WE)),
        QStringLiteral("CE 为 0 时选中。面板 WE 为 0 时读出，为 1 时在 T3 写入外部总线数据。")};
    case Probe::R0: case Probe::R1: case Probe::R2: case Probe::Registers:
        return {"通用寄存器组",
            QStringLiteral("R0 %1  ·  R1 %2  ·  R2 %3  ·  IR %4").arg(hexByte(s.r[0].q),hexByte(s.r[1].q),hexByte(s.r[2].q),hexByte(s.ir.q)),
            QStringLiteral("微指令的 B 字段选读，A 字段选写。写入目的寄存器由 IR 低两位选择，在 T4 锁存。")};
    case Probe::Pc: return {"程序计数器 PC",
        QStringLiteral("PC %1  ·  PCB %2  ·  LDPC %3").arg(hexByte(s.pc()),pin(Switch::PCB),pin(Switch::LDPC)),
        QStringLiteral("PCB 为 0 时 PC 驱动内部总线。T4 按控制信号执行装入或计数。")};
    case Probe::Ir: return {"指令寄存器 IR",
        QStringLiteral("IR %1  ·  D %2  ·  A 字段 %3").arg(hexByte(s.ir.q),bus).arg(word.a),
        QStringLiteral("当微指令 A 字段为 4，在 T4 把指令字节锁存到 IR，供译码和微地址分支使用。")};
    case Probe::Output: return {"输出锁存与显示",
        QStringLiteral("输入 %1  ·  已锁存 %2  ·  LOAD %3").arg(bus,hexByte(s.output.q),pin(Switch::LoadLed)),
        QStringLiteral("LOAD 为 1 时，T4 上升沿锁存总线值。总线随后变化，显示仍保持上次写入的字节。")};
    case Probe::MicroAddress: return {"微地址控制",
        QStringLiteral("当前 %1  ·  下一地址 %2  ·  面板 µA %3").arg(hx(s.microAddress),hx(s.nextAddress),hx(s.uaSwitch)),
        QStringLiteral("自动运行时，T4 的判别逻辑决定下一地址，随后由 T2 锁存。")};
    case Probe::Rom: {
        const auto a=s.mode==Mode::Write||s.mode==Mode::Read?s.uaSwitch:s.microAddress;
        return {"控制存储器 · 2816 × 3",QStringLiteral("地址 %1  ·  存储字 %2  ·  MK %3").arg(hx(a),hx(s.rom(a),6),hx(s.mkSwitch,6)),
            QStringLiteral("三片 EEPROM 各保存一个字节，合成 24 位微指令。编程开关选择写入、读出或运行。")};
    }
    case Probe::MicroWord: return {"微命令译码",
        QStringLiteral("指令 %1  ·  A %2  ·  B %3  ·  C %4").arg(hx(s.instruction,6)).arg(word.a).arg(word.b).arg(word.c),
        QStringLiteral("A 字段选择写入，B 字段选择读出，C 字段控制运算标志、计数或微地址判别。")};
    case Probe::Timing: return {"时序与控制",
        QStringLiteral("时钟 %1  ·  µA %2  ·  指令 %3").arg(q(clockName(s.phase)),hx(s.microAddress),hx(s.instruction,6)),
        QStringLiteral("T2 取微指令，T3 处理地址和存储器写入，T4 更新数据寄存器与分支条件。")};
    case Probe::Cpld: return {"CPLD 扩展区",
        s.power&&s.wiring.cpldEnabled?"区域开关接通":"区域关闭",
        QStringLiteral("EPM240 可配置逻辑。这里观察区域开关和指示灯，用户逻辑及 JTAG 下载未建模。")};
    case Probe::Expansion: return {"外设扩展区",
        s.power&&s.wiring.peripheralEnabled?"区域开关接通":"区域关闭",
        QStringLiteral("此处标出扩展器件和区域开关。外设端口读写、中断应答与模拟转换未建模。")};
    }
    return {};
}
Reading inspectChip(const State& s,const ChipSite& chip)
{
    if (chip.busBit>=0) {
        const auto& bus=chip.probe==Probe::Internal?s.bus:s.highBus;
        const int bit=chip.busBit%8;
        const auto level=bus.value.bit(bit);
        const auto pin=QStringLiteral("BUSD%1").arg(chip.busBit);
        const bool contended=(bus.contention & (1u<<bit))!=0;
        const auto state=contended?QStringLiteral("总线争用"):
            level==Level::X?QStringLiteral("电平未知"):
            level==Level::Z?QStringLiteral("高阻"):
            level==Level::High?QStringLiteral("高电平"):QStringLiteral("低电平");
        return {QStringLiteral("总线数据指示灯 · %1").arg(pin),
            QStringLiteral("%1 %2  ·  状态 %3\n总线驱动 %4").arg(pin,voltage(level),state,driversOf(bus)),
            QStringLiteral("LZD%1 实时显示 %2 的电平。确定为高电平时点亮。")
                .arg(chip.busBit).arg(pin)+(chip.busBit<8
                    ?QStringLiteral("KD 拨码经 U51 送到外部总线，经排线连至内部总线。")
                    :QStringLiteral("高位运算结果经 ALUO1′ 排线接到 KBUS 时可在这里读出。"))};
    }
    auto reading=inspect(s,chip.probe);
    if (chip.probe==Probe::Expansion) {
        struct Peripheral { const char* id; const char* name; const char* purpose; };
        constexpr Peripheral chips[]{
            {"IDT7132","双端口 RAM","两侧端口可分别访问同一存储阵列。"},
            {"8259A","中断控制器","IR 输入提出请求，控制器按屏蔽和优先级产生中断。"},
            {"8253","定时计数器","计数通道接收 CLK，按装入的计数值和方式产生 OUT。"},
            {"8255A","并行接口","A、B、C 三组端口按控制字配置输入输出方向。"},
            {"ADC0809","模数转换","所选模拟通道经转换得到八位数字码，EOC 指示转换结束。"},
            {"DAC0832","数模转换","八位数字输入控制模拟输出。"}
        };
        for (const auto& peripheral : chips) {
            if (!chip.name.contains(q(peripheral.id))) continue;
            reading.title=q(peripheral.name);
            reading.explanation=q(peripheral.purpose)+QStringLiteral("当前可观察区域开关，扩展芯片内部状态未建模。");
            break;
        }
    }
    if (chip.probe==Probe::Alu || chip.probe==Probe::HighAlu) {
        if (chip.name.contains("74LS181")) {
            const bool highBank=chip.probe==Probe::HighAlu;
            const unsigned shift=chip.name.startsWith("U31")?4:0;
            const auto nibble=[&](Byte byte){return q(byte.hex()).mid(shift?0:1,1);};
            const unsigned offset=highBank?2:0;
            const auto result=highBank&&!s.wide()?QStringLiteral("未启用"):
                s.alu?hx((s.alu->value>>((highBank?8:0)+shift))&15,1):QString("X");
            reading.values+=QStringLiteral("\n本片 %1…%2 位   A %3  B %4  F %5")
                .arg((highBank?8:0)+shift+3).arg((highBank?8:0)+shift)
                .arg(nibble(s.dr[offset].q),nibble(s.dr[offset+1].q),result);
        }
    }
    if (chip.probe==Probe::Rom) {
        const std::array<QString,3> memory{"U17","U18","U19"};
        const auto address=s.mode==Mode::Write||s.mode==Mode::Read?s.uaSwitch:s.microAddress;
        for (int i=0;i<3;++i) {
            if (!chip.name.startsWith(memory[i]+" ")) continue;
            const int shift=16-i*8;
            reading.values+=QStringLiteral("\n本片 D%1…D%2   %3H").arg(shift+7).arg(shift).arg(hx((s.rom(address)>>shift)&255));
        }
    }
    return reading;
}
}
