#include "core/experiments.hpp"

namespace c8jh {
namespace {
using S = Switch;
constexpr std::array loadSwitches{S::LDDR1, S::LDDR2, S::LDDR3, S::LDDR4};

using Op = GuideOp;
using Actions = std::vector<GuideAction>;

GuideAction flip(S key, bool high) { return {Op::Switch, high, key}; }

GuideAction function(int select, bool logic, bool carryN)
{
    return {Op::Function, (select << 2) | (int(logic) << 1) | int(carryN)};
}

Actions load(std::initializer_list<uint8_t> values)
{
    Actions actions{flip(S::ALUB,true),flip(S::SWB,false)};
    std::size_t i=0;
    for (const auto value : values) {
        const auto key=loadSwitches.at(i++);
        actions.push_back({Op::Input,value});
        actions.push_back(flip(key,true));
        actions.push_back({Op::Pulse});
        actions.push_back(flip(key,false));
    }
    actions.push_back(flip(S::SWB,true));
    actions.push_back(flip(S::ALUB,false));
    return actions;
}

Actions address44()
{
    return {flip(S::CE,true), flip(S::SWB,false), flip(S::LDAR,true),
            {Op::Input,0x44}, {Op::Start}, flip(S::SWB,true), flip(S::LDAR,false)};
}
constexpr std::string_view sharedJumps = "J20–J22 接短路片，J24–J26 接左，J27–J28 接右。J23 右接 SD。"
    "JA3、JA5 接通，JA6 手动，JA8 微地址，JA1、JA2、JA4 高阻。EXJ1 接 BUS3。";

const std::array<Guide,6> guides{{
    {"8 位算术逻辑运算","观察 74LS181 的算术、逻辑及两片级联。",sharedJumps,
     "KD → U51 → EXD / BUSD → DR1、DR2 → U31 / U32 → U33 → BUSD", "指导书第 2–4 页",
     {{"设置接线","将 CE 与 AR 置 1，J23 右接 SD。"},
      {"写入 35H 和 48H","ALUB=1、SWB=0。先把 KD=35H 打入 DR1，再把 KD=48H 打入 DR2。每次用独立的 T4。"},
      {"读回寄存器","SWB=1，ALUB=0，M=1，S=FH 读 DR1，S=AH 读 DR2。随后可在面板改变功能码验证完整功能表。"}}},
    {"带进位的 8 位运算","用 T4 锁存并回送进位 CY。",sharedJumps,
     "ALU /CN4 → UN4E / UN2C / UN3B → UN5B → CY → ALU", "指导书第 5–6 页",
     {{"设置接线","CE=1、299B=1，AR=0。"},
      {"写入 55H 和 AAH","依次置入 DR1 和 DR2，再关闭 SWB、打开 ALUB，关闭 LDDR1/2。"},
      {"清除进位","确认 DR1<FFH，AR=0、S=0、M=0，发 T4。CY 应变为 0。"},
      {"执行加法","S=9、M=0，选择 CN=1 或 CN=0，按 T4 记录 CY。CY 已为 1 时可再拨 CN 验证反馈。"}}},
    {"16 位算术逻辑运算","检查高低字节和四片 ALU 的级联进位。",
     "按 8 位 ALU 接线，J27–J28 改为左接。ALUO1′ 接 KBUS1，短接 ZI2、CN4、CN0。",
     "DR3:DR1、DR4:DR2 → 四片 74LS181 → BUSD[15:0]", "指导书第 7–9 页",
     {{"连接高字节","J27、J28 接左，接通高位排线和进位链，CE=1、AR=1。"},
      {"置入两个操作数","发四次 T4，分别写入 DR1 至 DR4。DR3、DR4 分别提供 A、B 的高字节。"},
      {"观察高低位结果","SWB=1，ALUB=0，LDDR1–4=0。选加法 S=9、CN=1，或减法 S=6、CN=0。"}}},
    {"移位运算器","比较保持、循环移位与带进位循环。","按 8 位 ALU 接线，JA4 额外接通。",
     "KD → BUSD → U34 / 74LS299 → BUSD，串行端可经 CY 反馈", "指导书第 10–11 页",
     {{"设置接线","CE=1、ALUB=1、299B=0，J23 右接 SD。"},
      {"并行装入 35H","S1=S0=1，KD=35H，SWB=0，发 T4，随后 SWB=1。"},
      {"观察移位","按选定的 S1、S0、M 组合发 T4，观察总线及 CY。CY=1 的示例先用一次带进位右移置位，再重新装入 35H。"}}},
    {"静态存储器","观察 U37 地址锁存及 6264 读写。","J20–J22 短接，J23–J26 接左，J27–J28 接右。"
     "JA1–JA4 高阻，JA5 接通，JA6 手动，JA8 微地址，EXJ1 接 BUS3。",
     "KD → EXD / BUSD → U37 → A0–A7；EXD ↔ 6264 SRAM", "指导书第 12–13 页",
     {{"接通 TS3","J22 接通，运行控制置运行、运行方式单步。点启动运行获得 T3。"},
      {"锁存地址 44H","KD=44H，CE=1，SWB=0，LDAR=1，启动运行。"},
      {"写入 66H","KD=66H，CE=0，WE=1，SWB=0，LDAR=0，启动运行。"},
      {"重新置址并读出","按置址顺序再次锁存 44H，然后 SWB=1、CE=0、WE=0、LDAR=0。读出无需额外时钟。"}}},
    {"微控制器","读写 24 位控存，观察取指、执行和 P 字段转移。",
     "J20–J22、ZI2 短接，J23–J26 左，J27–J28 右，J29 不接。"
     "JA1–JA4 高阻，JA5 接通，JA6 微控，JA8 微程序。",
     "2816 × 3 → 18 位微命令 + 6 位 UA → T2 装入 / T4 判别", "指导书第 14–19 页",
     {{"设置微控接线","将 JA6 切到微控，J23 选 TS4。指导书微码原表可在微码编辑器加载。"},
      {"装入可运行示例","装入表 6.2 的校订映像和示例 RAM。示例将 0DH 的 WE 改为 1，以执行图 6.2 的 STA。"},
      {"单步执行五条机器指令","置 KD=35H、SWC/SWA=11（RP），总清后按机器指令单步。依次执行 IN、ADD、STA、OUT、JMP，LED 应显示 47H。"}}}
}};
}
const Guide& guide(Experiment experiment) { return guides[static_cast<int>(experiment)]; }

void selectAlu(Machine& machine, uint8_t code, bool logic, bool carryN)
{
    machine.setSwitch(S::S3, (code & 8) != 0);
    machine.setSwitch(S::S2, (code & 4) != 0);
    machine.setSwitch(S::S1, (code & 2) != 0);
    machine.setSwitch(S::S0, (code & 1) != 0);
    machine.setSwitch(S::M, logic);
    machine.setSwitch(S::CN, carryN);
}

Wiring guideWiring(Experiment id)
{
    Wiring wiring;
    const bool automatic=id==Experiment::Controller;
    const bool wide=id==Experiment::Alu16;
    wiring.highRibbon=wide;
    wiring.cnLink=wide;
    wiring.ziLink=wide || automatic;
    wiring.j[7]=wiring.j[8]=!wide;
    wiring.j[3]=wiring.ja[2]=id!=Experiment::Memory && !automatic;
    wiring.ja[3]=id==Experiment::Shifter;
    wiring.ja[5]=wiring.ja[7]=wiring.ribbon=!automatic;
    return wiring;
}

std::vector<GuideAction> guideActions(Experiment id, int step, int variant)
{
    if (step==0) {
        const bool automatic=id==Experiment::Controller;
        const auto wiring=guideWiring(id);
        Actions actions{{Op::Power},flip(S::Clear,false)};
        if (id==Experiment::Memory)
            actions.insert(actions.end(),{flip(S::RunEnable,true),flip(S::Continuous,false)});
        actions.insert(actions.end(),{
            flip(S::CE,true), flip(S::PCB,true),
            flip(S::ALUB,true), flip(S::B299,id!=Experiment::Shifter), flip(S::SWB,true),
            flip(S::AR,id!=Experiment::Carry), flip(S::WE,false), flip(S::LDAR,false),
            flip(S::LDPC,false), flip(S::LoadLed,false)
        });
        for (auto key:loadSwitches) actions.push_back(flip(key,false));
        actions.insert(actions.end(),{
            {Op::Timing,wiring.j[3]}, {Op::Routing}, {Op::Width,wiring.highRibbon},
            {Op::Jumper,0}, {Op::Jumper,1}, {Op::Jumper,2}, {Op::Jumper,3},
            {Op::Jumper,4}, {Op::Jumper,7}, {Op::Mode,automatic},
            {Op::Cable,wiring.ribbon}, {Op::HighCable,wiring.highRibbon}, {Op::Links}
        });
        if (automatic) actions.insert(actions.end(),{flip(S::SWC,true),flip(S::SWA,true)});
        actions.insert(actions.end(),{function(0,false,true),{Op::Reset}});
        return actions;
    }
    switch (id) {
    case Experiment::Alu8:
        if (step==1) return load({0x35,0x48});
        if (step==2) return {function(variant?10:15,true,true)};
        break;
    case Experiment::Carry:
        if (step==1) return load({0x55,0xaa});
        if (step==2) return {function(0,false,true),{Op::Pulse}};
        if (step==3) return {function(9,false,!variant),{Op::Pulse}};
        break;
    case Experiment::Alu16:
        if (step==1) {
            if (variant==0) return load({0xfe,0x02,0x01,0x01});
            if (variant==1) return load({0x69,0x34,0x7c,0x12});
            return load({0x34,0x69,0x12,0x7c});
        }
        if (step==2) return {function(variant?6:9,false,!variant)};
        break;
    case Experiment::Shifter:
        if (step==1) {
            Actions actions{function(3,false,true),{Op::Input,0x35},flip(S::SWB,false),
                            {Op::Pulse},flip(S::SWB,true)};
            if (variant>=5) actions.insert(actions.end(),{
                function(2,true,true),{Op::Pulse},function(3,false,true),
                flip(S::SWB,false),{Op::Pulse},flip(S::SWB,true)});
            return actions;
        }
        if (step==2) {
            constexpr std::array modes{0,2,1,2,1,2,1};
            return {function(modes.at(variant),variant>=3,true),{Op::Pulse}};
        }
        break;
    case Experiment::Memory:
        if (step==1) return address44();
        if (step==2) return {{Op::Input,0x66},flip(S::WE,true),flip(S::SWB,false),
                            flip(S::CE,false),{Op::Start},flip(S::CE,true)};
        if (step==3) {
            auto actions=address44();
            actions.push_back(flip(S::WE,false));
            actions.push_back(flip(S::CE,false));
            return actions;
        }
        break;
    case Experiment::Controller:
        if (step==1) return {{Op::Install}};
        if (step==2) {
            Actions actions{{Op::Reset},{Op::Input,0x35}};
            // The first F7 reaches the fetch entry, then five instructions execute.
            for (int i=0;i<6;++i) actions.push_back({Op::Instruction,i});
            return actions;
        }
        break;
    }
    return {};
}

void applyGuideAction(Machine& m, Experiment id, const GuideAction& action)
{
    const auto v=action.value;
    auto w=m.state().wiring;
    switch (action.op) {
    case Op::Power: m.power(true); return;
    case Op::Switch: m.setSwitch(action.key,v!=0); return;
    case Op::Input: m.setInput(static_cast<uint8_t>(v)); return;
    case Op::Function: selectAlu(m,static_cast<uint8_t>(v>>2),(v&2)!=0,(v&1)!=0); return;
    case Op::Timing:
        w.j[0]=w.j[1]=w.j[2]=true;
        w.j[3]=v!=0;
        break;
    case Op::Routing:
        w.j[4]=w.j[5]=w.j[6]=w.j[9]=false;
        break;
    case Op::Width: w.j[7]=w.j[8]=!v; break;
    case Op::Jumper:
        w.ja.at(v)=guideWiring(id).ja.at(v);
        break;
    case Op::Mode: m.setMode(v?Mode::Run:Mode::Manual); return;
    case Op::Cable:
        w.ribbon=v!=0;
        w.externalSocket=0;
        w.internalSocket=2;
        break;
    case Op::HighCable:
        w.highRibbon=v!=0;
        w.highSocket=1;
        break;
    case Op::Links:
        w.cnLink=id==Experiment::Alu16;
        w.ziLink=w.cnLink || id==Experiment::Controller;
        w.forceLink=false;
        break;
    case Op::Reset: m.reset(); return;
    case Op::Pulse: m.pulse(Clock::T4); return;
    case Op::Start: m.start(); return;
    case Op::Install: m.install(teachingProgram()); return;
    case Op::Instruction: m.instructionStep(); return;
    }
    m.setWiring(w);
}

void applyGuideStep(Machine& m, Experiment id, int step, int variant)
{
    for (const auto& action:guideActions(id,step,variant)) applyGuideAction(m,id,action);
}

void configure(Machine& machine, Experiment experiment)
{
    applyGuideStep(machine,experiment,0);
}

Observation observe(const Machine& m, Experiment id, int variant)
{
    const auto& s = m.state();
    const auto shown = [](Byte value) { return value.hex() + "H"; };
    const auto cy = s.carry.q == Level::High ? "1" : s.carry.q == Level::Low ? "0" : "X";
    std::string actual, expected;
    switch (id) {
    case Experiment::Alu8:
        expected = variant ? "48H" : "35H";
        actual = shown(s.bus.value);
        break;
    case Experiment::Carry:
        expected = variant ? "00H · CY=1" : "FFH · CY=0";
        actual = shown(s.bus.value) + " · CY=" + cy;
        break;
    case Experiment::Alu16:
        expected = std::array{"0300H","6A35H","95CBH"}.at(variant);
        actual = s.highBus.value.hex() + s.bus.value.hex() + "H";
        break;
    case Experiment::Shifter:
        expected = std::array{"35H · CY=0","9AH · CY=0","6AH · CY=0","1AH · CY=1",
                              "6AH · CY=0","9AH · CY=1","6BH · CY=0"}.at(variant);
        actual = shown(s.shift.q) + " · CY=" + cy;
        break;
    case Experiment::Memory:
        expected = "44H → 66H";
        actual = shown(s.address.q) + " → " + shown(s.bus.value);
        break;
    case Experiment::Controller:
        expected = "47H";
        actual = shown(s.output.q);
        break;
    }
    return {expected,actual,expected == actual};
}
}

