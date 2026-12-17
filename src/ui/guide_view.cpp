#include "ui/guide_view.hpp"
#include "ui/board.hpp"

namespace c8jh::ui {
namespace {
using namespace panel;
using Op=GuideOp;
using S=Switch;

QRectF box(QPointF center,double width,double height)
{
    return {center.x()-width/2,center.y()-height/2,width,height};
}

QRectF switchBox(S key)
{
    for (const auto& control:controls)
        if (control.signal==key) return box(control.slide,35,76);
    if (key==S::LDDR3 || key==S::LDDR4) return box({key==S::LDDR3?796.:757.,102},24,54);
    switch (key) {
    case S::RunEnable: return box(runSlides[0],41,80);
    case S::Continuous: return box(runSlides[1],41,80);
    case S::SWC: return box(runSlides[2],41,80);
    case S::SWA: return box(runSlides[3],41,80);
    case S::Clear: return box(runSlides[4],41,80);
    default: return {};
    }
}

QString switchExplanation(S key,bool on)
{
    switch (key) {
    case S::CE: return on?"关闭 RAM 输出，准备设置数据源。":"选中 RAM，读写方向由 WE 决定。";
    case S::PCB: return "关闭 PC 输出，避免它同时驱动总线。";
    case S::ALUB: return on?"关闭运算器输出。":"让运算结果送到 BUSD 总线。";
    case S::SWB: return on?"释放 KD 数据总线。":"将 KD 开关的值送到数据总线。";
    case S::B299: return on?"关闭移位寄存器输出。":"启用 74LS299，用 S1、S0 选择移位方式。";
    case S::AR: return on?"保持进位标志。":"允许在 T4 锁存运算进位。";
    case S::WE: return on?"选择写入，等待片选和 T3。":"选择读取，检查片选 CE。";
    case S::LDAR: return on?"在下一个 T3 锁存地址。":"保持已锁存的地址。";
    case S::LDDR1: case S::LDDR2: case S::LDDR3: case S::LDDR4:
        return on?"允许该寄存器在下一个 T4 装入总线数据。":"关闭装载，保留刚写入的数据。";
    case S::RunEnable: return "允许按「启动运行」发出时序。";
    case S::Continuous: return "选择单步，每次启动只执行一个周期。";
    case S::SWC: case S::SWA: return "SWC、SWA 置 11，选择 RP 运行入口。";
    default: return "恢复本实验所需的初始档位。";
    }
}
QString binary(int value,int digits)
{
    return QString::number(value,2).rightJustified(digits,'0');
}
}

std::vector<DemonstrationStep> demonstration(Experiment id,int variant,const State& initial)
{
    std::vector<DemonstrationStep> plan;
    for (int stage=0;stage<int(guide(id).steps.size());++stage) {
        for (const auto action:guideActions(id,stage,variant)) {
            // Omit redundant cleanup, but keep the wiring checks prescribed by the manual.
            if (stage==0) {
                if (action.op==Op::Power && initial.power) continue;
                if (action.op==Op::Switch && !action.value && !initial.switchValue(action.key) &&
                    action.key!=S::AR && action.key!=S::B299 &&
                    !(action.key==S::Continuous && id==Experiment::Memory)) continue;
                if (action.op==Op::HighCable && !action.value && !initial.wiring.highRibbon) continue;
                if (action.op==Op::Links && id!=Experiment::Controller && id!=Experiment::Alu16 &&
                    !initial.wiring.cnLink && !initial.wiring.ziLink && !initial.wiring.forceLink) continue;
            }
            plan.push_back({stage,action});
        }
    }
    return plan;
}

GuideCue guideCue(Experiment id,GuideAction action,const State& before)
{
    using namespace panel;
    const auto v=action.value;
    const auto& w=before.wiring;
    switch (action.op) {
    case Op::Power:
        return {"接通电源","右上角电源接通，面板恢复供电。",{}};
    case Op::Switch: {
        const bool same=before.switchValue(action.key)==bool(v);
        QString position=QString::number(v);
        if (action.key==S::RunEnable) position=v?"运行":"停止";
        if (action.key==S::Continuous) position=v?"连续":"单步";
        const auto verb=same?"核对":v?"上拨":"下拨";
        QList<QRectF> areas{switchBox(action.key)};
        for (const auto& control:controls)
            if (control.signal==action.key) areas.append(box(control.lamp(),15,15));
        return {QString("%1 %2  ·  %3").arg(verb,q(switchName(action.key)),position),
                switchExplanation(action.key,v!=0),areas};
    }
    case Op::Input: {
        QStringList up,down;
        for (int i=7;i>=0;--i) {
            if ((before.kd^v)&(1<<i)) ((v&(1<<i))?up:down).append(QString::number(i));
        }
        QStringList changes;
        if (!up.empty()) changes<<"上拨 KD"+up.join("、");
        if (!down.empty()) changes<<"下拨 KD"+down.join("、");
        return {QString("KD  ·  %1H → %2H").arg(hx(before.kd),hx(v)),
                QString("%1  %2").arg(binary(v,8),changes.empty()?QString("核对输入位"):changes.join("，")),
                {QRectF(284,471,171,91)}};
    }
    case Op::Function:
        return {QString("S = %1H   M = %2   CN = %3").arg(hx(v>>2,1)).arg((v>>1)&1).arg(v&1),
                QString("从左到右拨动 S3–S0、M、CN。\n%1   %2   %3").arg(binary(v>>2,4)).arg((v>>1)&1).arg(v&1),
                {QRectF(289,943,159,67)}};
    case Op::Timing:
        return {v?"J23 右接 SD":"J23 左接 TS4",
                v?"短接 J20–J22。手动脉冲产生 T4。":"短接 J20–J22。由启动时序产生 T3、T4。",
                {QRectF(1155,514,170,31)}};
    case Op::Routing:
        return {"J24–J26 接左，J29 断开","核对时序与读写控制的跳帽位置。",
                {box(jPositions[4],37,24),QRectF(1154,556,82,26),box(jPositions[9],37,24)}};
    case Op::Width:
        return {v?"J27、J28 左接 16BIT":"J27、J28 右接 8BIT",
                v?"启用高、低两组运算器。":"使用低 8 位运算通路。",{QRectF(1244,554,83,28)}};
    case Op::Jumper: {
        const auto& jumper=jaJumpers.at(v);
        const bool value=guideWiring(id).ja.at(v);
        const bool first=value==jumper.firstValue;
        const auto dir=jumper.vertical?(first?"上":"下"):(first?"左":"右");
        const auto option=first?jumper.first:jumper.second;
        return {QString("%1 JA%2  ·  %3").arg(w.ja.at(v)==value?"核对":"切换").arg(v+1).arg(q(option.text)),
                QString("将跳帽置于%1侧的「%2」档。").arg(dir,q(option.text)),
                {box(jumper.center,jumper.vertical?20:31,jumper.vertical?31:19)}};
    }
    case Op::Mode:
        return {v?"JA6 切到微控":"JA6 切到手动",v?"编程开关置运行，由微指令提供控制信号。":"编程开关置运行，由面板开关直接控制。",
                {box(jaJumpers[5].center,22,34),box(programming,32,68)}};
    case Op::Cable: {
        const bool connected=w.ribbon && w.externalSocket==0 && w.internalSocket==2;
        const auto title=v?(connected?"核对 EXJ1 → BUS3":"EXJ1 连接 BUS3"):
                           (w.ribbon?"拔下低位排线":"核对低位排线已拔下");
        return {title,v?"连接外部和内部数据总线。":"微控模式使用机内总线通路。",
                {box(externalPorts[v?0:w.externalSocket],72,19),box(internalPorts[v?2:w.internalSocket],72,19)}};
    }
    case Op::HighCable:
        return {v?"ALUO1′ 连接 KBUS1":"拔下高位排线",v?"让高字节结果送上 KBUS。":"断开高字节输出。",
                {box(highOutput,72,19),box(highPorts[v?1:w.highSocket],72,19)}};
    case Op::Links:
        return {id==Experiment::Alu16?"短接 ZI2、CN4、CN0":id==Experiment::Controller?"短接 ZI2，断开 CN":"断开 ZI2 和 CN",
                "ZI2 控制零标志通路，CN4 和 CN0 连接两级进位。",{QRectF(855,169,71,27)}};
    case Op::Reset:
        return {"按下复位","清除寄存器和时序状态，保留拨码、接线和存储内容。",{box(resetButton,45,42)}};
    case Op::Pulse: {
        const auto pulse=box(manualPulse,34,72);
        const std::array<QRectF,4> registers{{{629,330,86,29},{510,330,84,29},{853,355,86,29},{744,354,81,29}}};
        for (int i=0;i<4;++i) {
            if (!before.switchValue(S(int(S::LDDR1)+i))) continue;
            return {QString("按下手动脉冲  ·  T4 → DR%1").arg(i+1),
                    QString("按下后将总线上的 %1H 锁存到 DR%2。").arg(q(before.bus.value.hex())).arg(i+1),
                    {pulse,registers[i]}};
        }
        if (id==Experiment::Shifter)
            return {"按下手动脉冲  ·  T4","执行移位寄存器当前选定的操作。",{pulse,QRectF(510,224,87,32)}};
        return {"按下手动脉冲  ·  T4","锁存 ALU 进位，观察 CY 指示灯。",{pulse,QRectF(1205,606,36,18)}};
    }
    case Op::Start:
        return {"按下启动运行  ·  T3",before.switchValue(S::LDAR)?"锁存地址 44H，观察地址寄存器。":"将数据 66H 写入地址 44H。",
                {box(startLever,35,75),before.switchValue(S::LDAR)?QRectF(594,588,85,28):QRectF(766,552,119,51)}};
    case Op::Install:
        return {"载入校订微码和 RAM","软件装入表 6.2 校订映像，0DH 的 WE 置 1，使 STA 能写入。",{QRectF(481,810,440,62)}};
    case Op::Instruction: {
        constexpr std::array names{"进入取指入口","IN  ·  读入 KD","ADD  ·  累加","STA  ·  存入 RAM","OUT  ·  输出","JMP  ·  跳转"};
        constexpr std::array notes{"从 00H 经 13H 转到取指入口 01H。","将 35H 送入 R0。","R0 加上 RAM[40H] 中的 12H。","将 R0 写入 RAM[41H]。","从 RAM[41H] 读出数据，观察数码管。","程序计数器回到 00H。"};
        const std::array<QRectF,6> areas{{{290,679,159,27},{504,420,221,92},{490,264,240,58},
            {760,548,132,60},{1280,303,105,79},{742,466,200,43}}};
        return {"F7  ·  "+q(names.at(v)),q(notes.at(v)),{areas.at(v)}};
    }
    }
    return {};
}

QString guideReadings(Experiment id,const State& s)
{
    const auto byte=[](Byte value){return q(value.hex());};
    const auto cy=QString("01ZX").mid(int(s.carry.q),1);
    switch (id) {
    case Experiment::Memory:
        return QString("KD  %1    AR  %2    RAM[44]  %3    BUSD  %4")
            .arg(hx(s.kd),byte(s.address.q),byte(s.ram.peek(0x44)),byte(s.bus.value));
    case Experiment::Controller:
        return QString("µA  %1    PC  %2    R0  %3    RAM[41]  %4    OUT  %5")
            .arg(hx(s.microAddress),byte(s.pc()),byte(s.r[0].q),byte(s.ram.peek(0x41)),byte(s.output.q));
    case Experiment::Shifter:
        return QString("KD  %1    299  %2    CY  %3    BUSD  %4")
            .arg(hx(s.kd),byte(s.shift.q),cy,byte(s.bus.value));
    case Experiment::Alu16:
        return QString("KD  %1    DR3:DR1  %2%3    DR4:DR2  %4%5    BUS  %6%7")
            .arg(hx(s.kd),byte(s.dr[2].q),byte(s.dr[0].q),byte(s.dr[3].q),byte(s.dr[1].q),
                 byte(s.highBus.value),byte(s.bus.value));
    default:
        return QString("KD  %1    DR1  %2    DR2  %3    CY  %4    BUSD  %5")
            .arg(hx(s.kd),byte(s.dr[0].q),byte(s.dr[1].q),cy,byte(s.bus.value));
    }
}
}
