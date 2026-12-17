#pragma once

#include "core/machine.hpp"

#include <QPointF>
#include <QRectF>
#include <array>
#include <string_view>

class QPainter;

namespace c8jh::ui::panel {
inline constexpr QSizeF dimensions(1500,1070);
inline constexpr QRectF bounds(QPointF{},dimensions);
inline constexpr QRectF pcb(12,6,1469,1053);
inline constexpr std::string_view projectReadme="https://github.com/hellocheng37/C8JHVirtualLab/blob/main/README.md";
inline constexpr QRectF projectLinkArea(762,12,635,26);
inline constexpr std::array<QPointF,3> externalPorts{{{461,72},{462,99},{462,126}}};
inline constexpr std::array<QPointF,3> internalPorts{{{635,103},{635,76},{635,130}}};
inline constexpr std::array<QPointF,2> highPorts{{{419,169},{420,197}}};
inline constexpr QPointF highOutput(893,210);
inline constexpr QPointF startLever(990,961), manualPulse(1073,959), resetButton(1215,864);
inline constexpr QPointF programming(1116,967);
inline constexpr std::array<QPointF,5> runSlides{{{1182,963},{1232,963},{1283,963},{1335,963},{1387,962}}};
inline constexpr std::array<double,8> kdSwitches{296,317,338,359,380,400,422,443};
inline constexpr std::array<double,6> uaSwitches{304,330,356,382,408,434};
inline constexpr std::array<double,24> microLamps{
    482,501,520,539,558,577,596,615,644,663,682,701,719,738,757,776,805,824,844,862,882,901,920,938
};
inline constexpr std::array<double,24> microSwitches{
    482,501,520,539,558,577,596,615,644,663,682,700,719,738,757,776,805,824,843,862,881,900,919,938
};

struct Control {
    QPointF slide;
    Switch signal;
    std::string_view silk;
    std::string_view secondary;
    bool red;
    constexpr QPointF lamp() const { return {slide.x(),324}; }
};
inline constexpr std::array<Control,12> controls{{
    {{1009,194},Switch::LDPC,"LDPC",{},true},
    {{1050,194},Switch::PCB,"PCB",{},true},
    {{1091,194},Switch::WE,"WE",{},true},
    {{1133,194},Switch::CE,"CE",{},true},
    {{1174,194},Switch::LoadLed,"LOAD","LEDB",false},
    {{1215,194},Switch::LDAR,"LDAR","OUTW/R",false},
    {{1255,194},Switch::SWB,"SWB",{},false},
    {{1297,194},Switch::AR,"AR",{},false},
    {{1338,194},Switch::LDDR2,"LDDR2",{},true},
    {{1379,194},Switch::LDDR1,"LDDR1",{},true},
    {{1420,194},Switch::B299,"299B",{},true},
    {{1458,194},Switch::ALUB,"ALUB",{},true},
}};

struct Dial {
    QPointF center;
    std::string_view name;
    std::string_view marking;
    double initial;
};
inline constexpr std::array<Dial,3> dials{{
    {{1205,782},"W2","W2  22K",.82},
    {{1300,782},"W1","W1  10K",.55},
    {{78,888},"RW1","RW1",.21},
}};
struct JumperOption {
    QRectF label;
    std::string_view text;
};
struct JaJumper {
    QPointF center;
    JumperOption first, second; // Top and bottom for vertical headers, left and right for horizontal headers.
    bool vertical;
    bool firstValue;
};
inline constexpr std::array<JaJumper,8> jaJumpers{{
    {{490,429},{{495,414,27,12},"接通"},{{476,440,28,13},"高阻"},true,true},
    {{775,431},{{784,417,28,13},"接通"},{{784,433,28,13},"高阻"},true,true},
    {{500,195},{{470,189,21,13},"高阻"},{{510,193,22,13},"接通"},false,false},
    {{500,173},{{470,167,21,13},"高阻"},{{510,159,22,13},"接通"},false,false},
    {{1071,436},{{1081,423,28,13},"接通"},{{1081,440,28,13},"高阻"},true,true},
    {{1072,475},{{1082,463,28,13},"微控"},{{1082,480,28,13},"手动"},true,false},
    {},
    {{447,762},{{427,738,40,13},"微地址"},{{427,781,40,13},"微程序"},true,true},
}};
inline constexpr std::array<QPointF,10> jPositions{{
    {1174,530},{1219,530},{1262,530},{1307,530},{1359,530},
    {1174,569},{1218,569},{1263,569},{1309,569},{1356,569}
}};
inline constexpr std::array<std::string_view,10> jNames{
    "TS1 / T1","TS2 / T2","TS3 / T3","TS4 / SD","H24 / SP / H23",
    "W/R / OUTW/R","Y2 / LEDB","16BIT / ZID / 8BIT","16BIT / CN4 / 8BIT","SP / SD"
};
inline constexpr std::array<QPointF,3> carryJumpers{{{866,183},{889,183},{915,183}}};
inline constexpr std::array<QPointF,2> outputDigits{{{1310,342},{1359,342}}};

inline constexpr std::array<QPointF,2> extensionSlides{{{262,93},{260,549}}};
inline constexpr std::array<QPointF,2> extensionLamps{{{242,97},{264,596}}};
inline constexpr QPointF busLamp(int bit)
{
    return bit<8 ? QPointF(297+20.84*(7-bit),331) : QPointF(300+20.65*(15-bit),230);
}
enum class SlideBody { Micro, Data, Narrow, Program, Large };
void drawFixedPanel(QPainter& painter);
void drawDialPointer(QPainter& painter,QPointF center,double position,bool adjusting);
void drawThumb(QPainter& painter,QPointF center,SlideBody body,double position);
void drawButton(QPainter& painter,QPointF center,bool pressed);
void drawMomentarySwitch(QPainter& painter,QPointF center,bool pressed);
}
