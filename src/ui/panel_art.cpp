#include "ui/probes.hpp"
#include "ui/panel_layout.hpp"
#include "ui/board.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace c8jh::ui::panel {
namespace {
const QColor silk("#e4e9d9"), softSilk("#b6cdd7"), housing("#131b21");

QRectF centered(QPointF pt,double w,double h)
{
    return {pt.x()-w/2,pt.y()-h/2,w,h};
}

void label(QPainter& p,QPointF pos,const QString& text,int size=9,
           Qt::Alignment align=Qt::AlignLeft,bool chinese=false,QColor color=silk)
{
    if (text.isEmpty()) return;
    QFont font=chinese ? QFont(QStringLiteral("Microsoft YaHei UI")) : mono(size,true);
    font.setPixelSize(size);
    if (chinese) font.setWeight(QFont::DemiBold);
    p.setFont(font);
    p.setPen(color);
    double x=pos.x();
    if (align==Qt::AlignHCenter) x-=120;
    if (align==Qt::AlignRight) x-=240;
    p.drawText(QRectF(x,pos.y()-12,240,24),align|Qt::AlignVCenter,text);
}

void ref(QPainter& p,QPointF pos,std::string_view text,int size=8)
{
    label(p,pos,q(text),size,Qt::AlignLeft,false,softSilk);
}

void section(QPainter& p,QPointF pos,const QString& text)
{
    label(p,pos,text,11,Qt::AlignLeft,true);
}

void indexed(QPainter& p,QPointF pt,const char* prefix,int bit,int size=8)
{
    label(p,pt,QString::fromLatin1(prefix)+QString::number(bit),size,Qt::AlignHCenter);
}

void screw(QPainter& p,QPointF pt)
{
    QRadialGradient steel(pt-QPointF(1.8,2.4),8.8);
    steel.setColorAt(0,"#f8efd3");
    steel.setColorAt(.7,"#b6a587");
    steel.setColorAt(1,"#665b4b");
    p.setPen(QPen(QColor("#4b4238"),.8));
    p.setBrush(steel);
    p.drawEllipse(pt,7,7);
    p.setPen(QPen(QColor("#524c43"),1.7,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(pt+QPointF(-3.3,-2.5),pt+QPointF(3.3,2.5));
    p.drawLine(pt+QPointF(-2.5,3.3),pt+QPointF(2.5,-3.3));
}

void boardSurface(QPainter& p)
{
    QLinearGradient rail(bounds.topLeft(),bounds.bottomRight());
    rail.setColorAt(0,"#d6cfb7");
    rail.setColorAt(.11,"#e8e1c9");
    rail.setColorAt(.53,"#888579");
    rail.setColorAt(.83,"#d9d2b9");
    rail.setColorAt(1,"#b1a793");
    p.setPen(QPen(QColor("#202a31"),1.6));
    p.setBrush(rail);
    p.drawRoundedRect(bounds.adjusted(1,1,-1,-1),8,8);
    p.setPen(QPen(QColor("#857b67"),1.5));
    QLinearGradient blue(pcb.topLeft(),pcb.bottomRight());
    blue.setColorAt(0,"#174287");
    blue.setColorAt(.44,"#163975");
    blue.setColorAt(1,"#123162");
    p.setBrush(blue);
    p.drawRoundedRect(pcb,3,3);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#d2dfd6"),1.25));
    p.drawRect(QRectF(34,48,1433,974));
    const QList<QLineF> borders{
        {276,48,276,1022},{469,155,469,1022},{950,48,950,1022},
        {554,48,554,155},{736,48,736,525},{276,155,1467,155},
        {34,348,276,348},{276,275,469,275},{276,364,469,364},
        {276,584,469,584},{276,679,469,679},{276,846,469,846},
        {469,414,950,414},{469,525,950,525},{706,525,706,639},
        {469,638,950,638},{950,339,1467,339},{1212,339,1212,467},{1212,467,1467,467}
    };
    p.drawLines(borders);
    for (const auto pt : {QPointF(70,17),QPointF(727,19),QPointF(1428,18),QPointF(1478,527),
                          QPointF(25,529),QPointF(71,1053),QPointF(729,1054),QPointF(1428,1053)})
        screw(p,pt);
}

void boardTraces(QPainter& p)
{
    struct Route { QPointF from,to; double corner; int lines; double pitch; };
    constexpr Route routes[]{
        {{181,232},{346,291},227,7,3.2},{{101,271},{44,309},81,5,3.3},
        {{324,368},{533,400},400,7,2.9},{{457,570},{706,608},546,7,2.7},
        {{474,498},{930,550},773,12,2.65},{{645,521},{963,563},862,5,3.2},
        {{553,739},{938,790},596,10,3.7},{{616,823},{957,877},772,7,3.3},
        {{722,84},{953,181},812,8,3.35},{{999,495},{1322,534},1230,6,4.1},
        {{1003,621},{1387,677},1157,7,3.6},{{1085,771},{1414,797},1228,7,3.6},
        {{1196,881},{1441,908},1325,6,4.3},{{43,614},{271,643},111,5,3.3},
        {{112,690},{270,718},185,5,3.7}
    };
    QPainterPath traces;
    for (const auto& route : routes) {
        const double dx=std::abs(route.to.y()-route.from.y())*(route.to.x()>route.from.x()?1:-1);
        for (int i=0;i<route.lines;++i) {
            const QPointF offset(0,i*route.pitch);
            const auto from=route.from+offset;
            const auto to=route.to+offset;
            traces.moveTo(from);
            traces.lineTo(route.corner,from.y());
            traces.lineTo(route.corner+dx,to.y());
            traces.lineTo(to);
        }
    }
    p.setPen(QPen(QColor("#38629a"),.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(traces);
}

struct Chip {
    Probe probe;
    double x,y,w,h;
    int pins;
    std::string_view id;
    std::string_view part{};
    bool vertical{};
};

void dip(QPainter& p,const Chip& chip)
{
    const QRectF body(0,0,chip.w,chip.h);
    p.save();
    p.translate(chip.x,chip.y);
    if (chip.vertical) p.rotate(90);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(5,13,26,135));
    p.drawRoundedRect(body.adjusted(-5,-3,5,6),2,2);
    const double pitch=(chip.w-12)/(chip.pins/2-1);
    const double width=std::min(4.6,pitch*.64);
    for (int i=0;i<chip.pins/2;++i) {
        const double x=6+i*pitch;
        for (double y : {-5.,chip.h-1.}) {
            p.fillRect(QRectF(x-width*.5,y,width,6),QColor("#ab9876"));
            p.fillRect(QRectF(x-width*.31,y,width*.36,5.5),QColor("#e0c69a"));
        }
    }
    QLinearGradient plastic(body.topLeft(),body.bottomLeft());
    plastic.setColorAt(0,"#3b4242");
    plastic.setColorAt(.2,"#282e30");
    plastic.setColorAt(.82,"#1e2426");
    plastic.setColorAt(1,"#101517");
    p.setPen(QPen(QColor("#11181e"),1.0));
    p.setBrush(plastic);
    p.drawRoundedRect(body,2.7,2.7);
    p.setPen(QPen(QColor("#515959"),.65));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(body.adjusted(2,2,-2,-2),1.4,1.4);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#12181a"));
    p.drawEllipse(QPointF(1,body.center().y()),3.3,4.2);
    p.setBrush(QColor("#626462"));
    p.drawEllipse(QPointF(9,7),1.65,1.65);
    label(p,body.center(),q(chip.part),chip.h>41?10:8,Qt::AlignHCenter,false,QColor("#b7b8aa"));
    p.restore();
    if (chip.vertical) ref(p,{chip.x-chip.h-1,chip.y+chip.w+11},chip.id);
    else ref(p,{chip.x,chip.y+chip.h+12},chip.id);
}

void squareChip(QPainter& p,const QRectF& box,int pins,const QString& part,const QString& line,
                const QColor& rim)
{
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(4,13,23,148));
    p.drawRoundedRect(box.translated(3,5),4,4);
    p.setPen(QPen(QColor("#131719"),1.1));
    p.setBrush(rim);
    p.drawRoundedRect(box,4,4);
    const double pitch=(box.width()-13)/(pins-1);
    p.setPen(QPen(QColor("#c9ac78"),1.35));
    for (int i=0;i<pins;++i) {
        const double dx=6.5+i*pitch;
        p.drawLine(box.topLeft()+QPointF(dx,3),box.topLeft()+QPointF(dx,10));
        p.drawLine(box.bottomLeft()+QPointF(dx,-3),box.bottomLeft()+QPointF(dx,-10));
        p.drawLine(box.topLeft()+QPointF(3,dx),box.topLeft()+QPointF(10,dx));
        p.drawLine(box.topRight()+QPointF(-3,dx),box.topRight()+QPointF(-10,dx));
    }
    const auto body=box.adjusted(9,9,-9,-9);
    QLinearGradient material(body.topLeft(),body.bottomRight());
    material.setColorAt(0,"#414846");
    material.setColorAt(.44,"#262b2b");
    material.setColorAt(1,"#181e20");
    p.setPen(QPen(QColor("#101719"),1.2));
    p.setBrush(material);
    p.drawRoundedRect(body,2.3,2.3);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#776b53"));
    p.drawEllipse(body.topLeft()+QPointF(5,5),1.55,1.55);
    label(p,body.center()-QPointF(0,line.isEmpty()?0:6),part,
          box.width()>95?22:box.width()>58?16:7,Qt::AlignHCenter,false,QColor("#f1e6c7"));
    if (!line.isEmpty())
        label(p,body.center()+QPointF(0,13),line,10,Qt::AlignHCenter,false,QColor("#b5bab0"));
}

// Drawing and hit-testing share these measured footprints.
constexpr Chip chips[]{
        {Probe::Expansion,59,384,205,47,48,"U1","IDT7132"},
        {Probe::Expansion,110,526,124,44,28,"U3","8259A"},
        {Probe::Expansion,114,620,113,43,24,"U2","8253"},
        {Probe::Expansion,66,723,172,43,40,"U1","8255A"},
        {Probe::Expansion,182,814,58,23,14,"UB42"},
        {Probe::Expansion,124,870,112,44,28,"UB43","ADC0809CCN"},
        {Probe::Expansion,71,961,65,23,16,"UB12"},
        {Probe::Expansion,155,960,87,25,20,"UB11","DAC0832"},
        {Probe::HighBus,301,165,77,30,20,"U62","74LS245"},
        {Probe::Internal,359,281,79,26,20,"U61","74LS245"},
        {Probe::Input,360,371,82,29,20,"U51","74LS245"},
        {Probe::MicroAddress,283,596,52,20,14,"U15"},
        {Probe::MicroAddress,376,593,65,23,16,"U16"},
        {Probe::MicroAddress,285,635,70,22,16,"U12"},
        {Probe::MicroAddress,379,631,66,25,16,"U14"},
        {Probe::MicroAddress,310,717,86,27,20,"U56"},
        {Probe::MicroAddress,312,756,82,26,20,"U13"},
        {Probe::MicroAddress,285,798,79,23,20,"UA11"},
        {Probe::MicroAddress,378,798,76,23,20,"UA10"},
        {Probe::Alu,532,175,62,25,14,"UA12"},
        {Probe::Alu,643,174,77,24,20,"UA7"},
        {Probe::Shift,512,226,83,28,20,"U34","74LS299"},
        {Probe::Alu,640,227,81,26,20,"U54"},
        {Probe::Alu,496,268,98,46,24,"U32","74LS181"},
        {Probe::Alu,624,270,99,45,24,"U31","74LS181"},
        {Probe::Dr2,512,332,80,25,20,"U30","74LS273"},
        {Probe::Dr1,631,331,82,26,20,"U29","74LS273"},
        {Probe::Alu,632,374,82,25,20,"UA9"},
        {Probe::HighAlu,744,229,82,27,20,"U55"},
        {Probe::HighBus,851,227,82,28,20,"U33′"},
        {Probe::HighAlu,740,267,99,48,24,"U32′","74LS181"},
        {Probe::HighAlu,851,266,98,47,24,"U31′","74LS181"},
        {Probe::Dr4,746,356,77,25,20,"U30′","74LS273"},
        {Probe::Dr3,855,357,82,25,20,"U29′","74LS273"},
        {Probe::Registers,511,428,83,25,20,"UA5"},
        {Probe::Registers,630,428,82,25,20,"U43"},
        {Probe::Registers,511,477,82,25,20,"U41","74LS374"},
        {Probe::Registers,631,475,82,25,20,"U42","74LS374"},
        {Probe::Pc,750,474,79,25,20,"U39"},
        {Probe::Pc,853,473,79,25,20,"U38"},
        {Probe::Pc,856,420,83,26,20,"U40"},
        {Probe::Address,490,589,81,24,20,"UA6","74LS273"},
        {Probe::Address,596,590,81,24,20,"U37"},
        {Probe::Ram,768,554,115,47,28,"U52","UT6264"},
        {Probe::MicroWord,480,718,77,25,20,"U57"},
        {Probe::MicroWord,584,719,61,23,16,"U26"},
        {Probe::MicroWord,656,718,81,26,20,"U58"},
        {Probe::MicroWord,765,718,63,24,16,"U28"},
        {Probe::MicroWord,839,719,84,26,20,"U59"},
        {Probe::MicroWord,509,771,76,24,20,"U23"},
        {Probe::MicroWord,656,771,80,25,20,"U24"},
        {Probe::MicroWord,754,771,63,23,16,"U27"},
        {Probe::MicroWord,845,771,79,25,20,"U25"},
        {Probe::Rom,489,817,98,49,28,"U17","2816"},
        {Probe::Rom,656,817,100,49,28,"U18","2816"},
        {Probe::Rom,814,816,101,49,28,"U19","2816"},
        {Probe::Rom,492,887,77,24,20,"U20"},
        {Probe::Rom,659,886,74,25,20,"U21"},
        {Probe::Rom,819,885,75,25,20,"U22"},
        {Probe::Flags,861,65,59,25,14,"U9A","74HC08"},
        {Probe::Flags,860,113,60,24,14,"U9B"},
        {Probe::Ir,969,366,79,25,20,{}},
        {Probe::MicroWord,1112,370,83,25,20,"U64"},
        {Probe::Ir,971,414,79,25,20,"UA13"},
        {Probe::Ir,969,461,65,24,16,"UA3"},
        {Probe::MicroWord,1112,437,83,26,20,"U63"},
        {Probe::Output,1249,412,94,25,20,"U53"},
        {Probe::Output,1362,413,90,24,20,"U54"},
        {Probe::Timing,1125,481,67,23,16,"UA2","74LS157"},
        {Probe::Timing,1238,481,70,23,16,"UA4","74LS157"},
        {Probe::Timing,1322,480,72,23,16,"UA1","74LS157"},
        {Probe::Flags,1258,609,64,23,16,"U50"},
        {Probe::Timing,964,648,77,23,20,"U9"},
        {Probe::Timing,1077,649,79,23,20,"U5"},
        {Probe::Timing,964,719,79,24,20,"U7"},
        {Probe::Timing,1076,719,79,24,20,"U11"},
        {Probe::Timing,965,765,80,23,20,"U4"},
        {Probe::Timing,1078,765,80,24,20,"U6"},
        {Probe::Timing,965,812,80,23,20,"U3"},
        {Probe::Timing,965,861,80,23,20,"U2"},
        {Probe::Timing,1328,669,57,23,14,"U45",{},true},
        {Probe::Timing,1349,681,70,22,16,"U49"},
        {Probe::Timing,1349,722,70,22,16,"U47"},
        {Probe::Timing,1399,765,43,21,8,"U46","NE555"},
        {Probe::Timing,1441,831,53,29,16,"U10","MAX232",true},
        {Probe::Timing,1039,938,50,20,14,"U8",{},true}
    };
void drawChips(QPainter& p)
{
    for (const auto& chip : chips) dip(p,chip);
    squareChip(p,{132,203,50,50},25,QStringLiteral("MAX II"),{},QColor("#282e31"));
    ref(p,{127,263},"EPM240T100",8);
    squareChip(p,{1034,515,111,110},21,QStringLiteral("DVCC"),QStringLiteral("Cjh 2012"),QColor("#776144"));
    squareChip(p,{1205,659,79,73},11,QStringLiteral("Pass"),{},QColor("#856d50"));
    squareChip(p,{1085,805,78,75},11,QStringLiteral("Pass"),{},QColor("#876c48"));
    ref(p,{1204,741},"U48");
}

void header(QPainter& p,QPointF pt,int count,double pitch,const QColor& plastic,bool vertical=false)
{
    p.save();
    p.translate(pt);
    if (vertical) p.rotate(90);
    const auto bed=centered({},count*pitch+3,10.2);
    p.setPen(QPen(QColor("#17252d"),.8));
    p.setBrush(plastic.darker(178));
    p.drawRoundedRect(bed.translated(.4,2),1.3,1.3);
    p.setBrush(plastic);
    p.drawRoundedRect(bed,1.3,1.3);
    for (int i=0;i<count;++i) {
        const double x=(i-(count-1)*.5)*pitch;
        p.setPen(Qt::NoPen);
        p.setBrush(plastic.darker(205));
        p.drawRoundedRect(centered({x,.2},4.1,4.6),.8,.8);
        p.setPen(QPen(QColor("#644e30"),2.9,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(x,-.4),QPointF(x-.8,-6));
        p.setPen(QPen(QColor("#ebd59c"),1.2,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(x-.45,-1),QPointF(x-1.15,-6.4));
    }
    p.restore();
}

void drawHeaders(QPainter& p)
{
    const QColor yellow("#e3bb3d"),red("#ca664d"),white("#c4c1a4"),black("#35464e");
    const auto jtag=centered({70,85},70,33);
    p.setPen(QPen(QColor("#65727b"),.8));
    p.setBrush(QColor("#172329"));
    p.drawRoundedRect(jtag,1.7,1.7);
    header(p,{70,79},7,8.3,black);
    header(p,{70,91},7,8.3,black);
    for (std::size_t i=0;i<externalPorts.size();++i) {
        header(p,externalPorts[i],8,8,yellow);
        header(p,internalPorts[i],8,8,yellow);
        label(p,externalPorts[i]+QPointF(38,0),QStringLiteral("EXJ%1").arg(i+1),9);
        label(p,internalPorts[i]+QPointF(38,0),QStringLiteral("BUS%1").arg(i+1),9);
    }
    for (std::size_t i=0;i<highPorts.size();++i) {
        header(p,highPorts[i],8,8,yellow);
        indexed(p,highPorts[i]+QPointF(1,13),"KBUS",static_cast<int>(i));
    }
    header(p,highOutput,8,8,yellow);
    label(p,highOutput+QPointF(1,13),QStringLiteral("ALUO1′"),9,Qt::AlignHCenter);
    header(p,{326,72},8,7.5,red);
    header(p,{337,101},5,7.1,red);
    ref(p,{366,72},"EXA",9);
    ref(p,{361,101},"KZ",9);
    for (const auto pt : {QPointF(83,145),QPointF(157,145),QPointF(234,145),
                          QPointF(85,316),QPointF(161,316),QPointF(236,316)})
        header(p,pt,8,7.8,white);
    for (const auto pt : {QPointF(70,193),QPointF(70,267),QPointF(241,192),QPointF(241,267)})
        header(p,pt,8,7.7,white,true);
    for (const auto pt : {QPointF(70,367),QPointF(73,451),QPointF(115,700),QPointF(214,700),
                          QPointF(118,792),QPointF(986,534),QPointF(986,583)})
        header(p,pt,pt.x()>90 && pt.x()<250?8:4,6.4,white);
    for (const auto pt : {QPointF(229,367),QPointF(233,452),QPointF(231,493)})
        header(p,pt,8,7.3,yellow);
    header(p,{152,367},8,7.4,red);
    header(p,{149,493},6,7.3,red);
    header(p,{83,495},6,6.6,black);
    for (const auto pt : {QPointF(600,646),QPointF(724,646),QPointF(864,646),
                          QPointF(1010,344),QPointF(1149,351),QPointF(1149,425),
                          QPointF(541,670),QPointF(707,670),QPointF(855,670),QPointF(992,698),
                          QPointF(544,925),QPointF(699,925),QPointF(867,925)})
        header(p,pt,8,7,black);
    for (const auto pt : {QPointF(69,541),QPointF(69,625),QPointF(69,651),QPointF(65,824),
                          QPointF(107,824),QPointF(60,972),QPointF(986,616),QPointF(1177,615),
                          QPointF(1342,625),QPointF(1342,653)})
        header(p,pt,2,5.6,white);
}

void socket(QPainter& p,QPointF center,const QString& name={},double radius=7.5)
{
    p.setPen(QPen(QColor("#786840"),.7));
    QRadialGradient plate(center-QPointF(2.5,2),radius*1.4);
    plate.setColorAt(0,"#fff0af");
    plate.setColorAt(.64,"#daa449");
    plate.setColorAt(1,"#816132");
    p.setBrush(plate);
    p.drawEllipse(center,radius,radius);
    p.setPen(QPen(QColor("#ba924e"),.8));
    p.setBrush(QColor("#19293a"));
    p.drawEllipse(center,radius*.46,radius*.46);
    label(p,center+QPointF(0,radius+9),name,8,Qt::AlignHCenter);
}

void resistor(QPainter& p,QPointF pt,double length=19,bool vertical=false)
{
    p.save();
    p.translate(pt);
    if (vertical) p.rotate(90);
    p.setPen(QPen(QColor("#b0aa77"),1.1,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(-length/2,0),QPointF(length/2,0));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#d2b37a"));
    p.drawEllipse(QPointF(-length/2,0),1.5,1.5);
    p.drawEllipse(QPointF(length/2,0),1.5,1.5);
    p.setBrush(QColor("#3a8da8"));
    p.drawRoundedRect(centered({},length*.57,3.8),1.5,1.5);
    for (int i=-1;i<=1;++i) {
        p.setPen(QPen(i==1?QColor("#d8b178"):QColor("#214458"),1.05));
        p.drawLine(QPointF(i*2,-1.5),QPointF(i*2,1.5));
    }
    p.restore();
}

void capacitor(QPainter& p,QPointF pt)
{
    p.setPen(QPen(QColor("#b9c5a4"),.65));
    p.setBrush(Qt::NoBrush);
    p.drawRect(centered(pt,9,20));
    p.setPen(QPen(QColor("#a9a578"),1.2));
    p.drawLine(pt+QPointF(0,-8),pt+QPointF(0,8));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#74a867"));
    p.drawEllipse(pt+QPointF(.5,1),2.8,4.6);
    p.setBrush(QColor("#adc583"));
    p.drawEllipse(pt+QPointF(-.4,.2),1.5,3.4);
}

void transistor(QPainter& p,QPointF pt)
{
    p.setPen(QPen(QColor("#b9c5af"),.68));
    p.setBrush(Qt::NoBrush);
    p.drawArc(centered(pt,20,19),-12*16,205*16);
    p.setPen(QPen(QColor("#c1b184"),1.15));
    for (int i=-1;i<=1;++i)
        p.drawLine(pt+QPointF(i*3.6,2),pt+QPointF(i*5,7));
    p.setPen(QPen(QColor("#181f23"),.65));
    p.setBrush(QColor("#293338"));
    p.drawRoundedRect(centered(pt-QPointF(0,2),10,9),2,2);
}

void dialBase(QPainter& p,QPointF pt,const QString& id)
{
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(4,13,25,120));
    p.drawEllipse(pt+QPointF(2,5),30,25);
    QRadialGradient grip(pt-QPointF(9,9),38);
    grip.setColorAt(0,"#fff5da");
    grip.setColorAt(.75,"#ddd2af");
    grip.setColorAt(1,"#93896d");
    p.setPen(QPen(QColor("#877e62"),1.2));
    p.setBrush(grip);
    p.drawEllipse(pt,29,24);
    p.setPen(QPen(QColor("#b6ad93"),2));
    p.setBrush(QColor("#2d5891"));
    p.drawEllipse(pt-QPointF(0,3),19,16.5);
    label(p,pt+QPointF(0,31),id,9,Qt::AlignHCenter);
}

QSizeF slideSize(SlideBody type)
{
    switch (type) {
    case SlideBody::Micro: return {15.3,41};
    case SlideBody::Data: return {17.5,42};
    case SlideBody::Narrow: return {19,49};
    case SlideBody::Program: return {22,57};
    case SlideBody::Large: return {31.5,73};
    }
    return {};
}

void slideBase(QPainter& p,QPointF pt,SlideBody type)
{
    const auto size=slideSize(type);
    const auto face=centered(pt,size.width(),size.height());
    const bool large=type==SlideBody::Large;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#192127"));
    p.drawRoundedRect(face.adjusted(-2.1,-2,3.4,4.6),2,2);
    p.setBrush(QColor("#795733"));
    p.drawRoundedRect(QRectF(face.left()+2,face.bottom()-1,face.width()-3,5),1,1);
    QLinearGradient metal(face.topLeft(),face.topRight());
    metal.setColorAt(0,"#8a8069");
    metal.setColorAt(.17,"#c8b995");
    metal.setColorAt(.38,"#e4d7b7");
    metal.setColorAt(.81,"#b6a687");
    metal.setColorAt(1,"#817861");
    p.setPen(QPen(QColor("#7f7662"),.8));
    p.setBrush(metal);
    p.drawRoundedRect(face,large?2.1:1.35,large?2.1:1.35);
    p.setPen(QPen(QColor("#f0dec0"),.65));
    p.drawLine(face.topLeft()+QPointF(2,1),face.topRight()+QPointF(-2,1));
    const auto slot=centered(pt,size.width()*.56,size.height()*(type==SlideBody::Program?.7:.52));
    p.setPen(QPen(QColor("#786c51"),.65));
    p.setBrush(QColor("#171b1c"));
    p.drawRoundedRect(slot,1.4,1.4);
    if (large) {
        for (double y : {face.top()+9,face.bottom()-9}) {
            p.setPen(QPen(QColor("#e2d0aa"),.85));
            p.setBrush(QColor("#494135"));
            p.drawEllipse(QPointF(pt.x(),y),3.5,3.5);
        }
    } else {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#806f53"));
        p.drawEllipse(QPointF(pt.x(),face.top()+5),1.8,1.8);
    }
}

void passiveParts(QPainter& p)
{
    static constexpr QPointF caps[]{
        {119,98},{170,101},{190,101},{269,405},{253,742},{252,846},{254,895},
        {289,184},{345,286},{350,384},{460,447},{448,606},{449,637},{367,614},
        {286,731},{289,762},{461,813},{607,245},{604,349},{720,346},{721,390},
        {599,444},{721,442},{600,487},{721,490},{838,370},{828,487},{932,486},
        {578,606},{680,602},{895,577},{566,732},{746,734},{936,736},{594,781},
        {637,782},{598,840},{772,843},{931,842},{589,902},{755,902},{917,904},
        {940,248},{1065,377},{1200,382},{1203,456},{1203,493},{1055,729},
        {1165,662},{1193,696},{1049,834},{1048,878},{1429,689},{1382,758},
        {1383,773},{1366,652},{1171,855}
    };
    for (const auto pt : caps) capacitor(p,pt);
    for (const auto& sw : controls) {
        for (int i=-1;i<=1;++i) resistor(p,{sw.lamp().x()+i*6.3,277},23,true);
        transistor(p,{sw.lamp().x(),306});
    }
    for (double x : kdSwitches) {
        for (int i=-1;i<=1;++i) resistor(p,{x+i*5,430},20,true);
        transistor(p,{x,460});
    }
    for (std::size_t i=0;i<uaSwitches.size();++i) {
        const QPointF pt(307.3+25.45*i,883);
        transistor(p,pt);
        for (int j=-1;j<=1;++j) resistor(p,pt+QPointF(j*5.4,23),23,true);
    }
    for (int i=0;i<7;++i) {
        resistor(p,{1253,350.+8*i},22);
        resistor(p,{1431,350.+8*i},21);
        if (i<5) {
            resistor(p,{411,720.+11*i},15);
            resistor(p,{425,720.+11*i},14);
        }
    }
    for (const auto pt : {QPointF(754,174),QPointF(753,190),QPointF(795,173),QPointF(797,190),
                          QPointF(1145,689),QPointF(1147,703),QPointF(1169,885),QPointF(1181,885),
                          QPointF(1409,932),QPointF(1415,954),QPointF(1417,974),QPointF(962,950),
                          QPointF(1050,945),QPointF(1051,968),QPointF(1128,938),QPointF(1129,949)})
        resistor(p,pt,17);
    transistor(p,{867,161});
    transistor(p,{912,161});
    for (const auto& knob : dials) dialBase(p,knob.center,q(knob.marking));
    socket(p,{309,297},QStringLiteral("GND"));
    socket(p,{309,388},QStringLiteral("VCC"));
    socket(p,{1366,615},QStringLiteral("GND"));
    socket(p,{1366,649},QStringLiteral("VCC"));
    socket(p,{1277,858});
    socket(p,{1353,858});
    label(p,{1277,875},QStringLiteral("示波器通道 1"),10,Qt::AlignHCenter,true);
    label(p,{1353,875},QStringLiteral("示波器通道 2"),10,Qt::AlignHCenter,true);

    const QRectF uart(1400,480,42,95);
    p.setPen(QPen(softSilk,.85));
    p.setBrush(Qt::NoBrush);
    p.drawRect(uart);
    socket(p,{1422,491},{},4.5);
    socket(p,{1422,567},{},4.5);
    for (int i=0;i<9;++i) socket(p,{1417.+(i%2)*7,510.+(i/2)*7},{},2);
    label(p,{1421,587},QStringLiteral("串行通信口"),9,Qt::AlignHCenter,true);
    const QRectF crystal(1098,885,43,10);
    QLinearGradient metal(crystal.topLeft(),crystal.bottomLeft());
    metal.setColorAt(0,"#f0dfad");
    metal.setColorAt(1,"#a68e5c");
    p.setPen(QPen(QColor("#736342"),1));
    p.setBrush(metal);
    p.drawRoundedRect(crystal,4,4);
    ref(p,{1102,903},"XTAL1");
    ref(p,{1399,660},"POWER");

    const QRectF clock(205,88,22,19);
    p.setPen(QPen(QColor("#736342"),.75));
    p.setBrush(QColor("#d2c19d"));
    p.drawRoundedRect(clock,2,2);
    p.fillRect(clock.adjusted(4,3,-4,-3),QColor("#e6d6b4"));
    ref(p,{199,118},"50.0MHz",7);
    for (const auto pt : {QPointF(142,99),QPointF(177,100)}) {
        p.setPen(QPen(QColor("#a5915c"),.7));
        p.setBrush(QColor("#d9aa45"));
        p.drawRoundedRect(centered(pt,11,14),1.8,1.8);
        p.fillRect(centered(pt-QPointF(1.5,2),4,6),QColor("#e3c171"));
    }
    for (const auto pt : extensionSlides) slideBase(p,pt,SlideBody::Data);
}

void brand(QPainter& p)
{
    const QPointF at(1001,113);
    p.setPen(QPen(silk,1.65));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(at,18,18);
    p.drawPolygon(QPolygonF(QList<QPointF>{at+QPointF(0,-16),at+QPointF(16,0),
        at+QPointF(0,16),at+QPointF(-16,0)}));
    label(p,at,QStringLiteral("H"),16,Qt::AlignHCenter);
    for (const auto& [y,text] : std::array{
            std::pair{83,QStringLiteral("焊")},std::pair{111,QStringLiteral("调")},std::pair{137,QStringLiteral("检")}}) {
        label(p,{1074.,double(y)},text,12,Qt::AlignLeft,true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#dddabe"));
        p.drawRoundedRect(QRectF(1094,y-4,34,9),4,4);
    }
    label(p,{1141,84},QStringLiteral("计算机组成与系统结构"),15,Qt::AlignLeft,true);
    label(p,{1141,110},QStringLiteral("启东计算机厂有限公司"),19,Qt::AlignLeft,true);
    label(p,{1141,137},QStringLiteral("www.dvcc.com.cn"),15);
}

void silkscreen(QPainter& p)
{
    brand(p);
    label(p,{107,25},QStringLiteral("作者："),16,Qt::AlignLeft,true);
    label(p,{159,25},QStringLiteral("XvChenCheng"),17,Qt::AlignLeft);
    p.setPen(silk);
    QFont noticeFont(QStringLiteral("Microsoft YaHei UI"));
    noticeFont.setPixelSize(15);
    noticeFont.setWeight(QFont::DemiBold);
    p.setFont(noticeFont);
    p.drawText(QRectF(340,12,361,26),Qt::AlignLeft|Qt::AlignVCenter,
               QStringLiteral("非盈利开源教学项目，杜绝二次贩卖销售"));
    noticeFont.setPixelSize(16);
    p.setFont(noticeFont);
    p.drawText(projectLinkArea,Qt::AlignLeft|Qt::AlignVCenter,QStringLiteral("源代码："));
    p.drawText(QRectF(107,1027,510,26),Qt::AlignLeft|Qt::AlignVCenter,
               QStringLiteral("作者b站UID：698197394"));
    p.drawText(QRectF(projectLinkArea.left(),1027,projectLinkArea.width(),26),Qt::AlignLeft|Qt::AlignVCenter,
               QStringLiteral("作者邮箱：hellocheng46@gmail.com"));

    const auto urlArea=projectLinkArea.adjusted(64,0,0,0);
    const auto url=q(projectReadme);
    p.setFont(mono(14,true));
    p.save();
    p.translate(urlArea.topLeft());
    p.scale(std::min(1.,urlArea.width()/QFontMetricsF(p.font()).horizontalAdvance(url)),1.);
    p.drawText(QPointF(0,(urlArea.height()+p.fontMetrics().ascent()-p.fontMetrics().descent())/2),url);
    p.restore();
    for (const auto pt : extensionSlides) label(p,pt+QPointF(-13,-17),QStringLiteral("开"),8,Qt::AlignRight,true);
    section(p,{41,1013},QStringLiteral("外部扩展区"));
    section(p,{83,281},QStringLiteral("CPLD 大规模可编程区"));
    section(p,{284,149},QStringLiteral("外部总线"));
    section(p,{563,149},QStringLiteral("内部总线"));
    section(p,{284,268},QStringLiteral("扩展数据输出显示"));
    section(p,{284,359},QStringLiteral("总线数据指示"));
    section(p,{284,578},QStringLiteral("数据输入并显示"));
    section(p,{480,405},QStringLiteral("低 8 位运算器"));
    section(p,{746,405},QStringLiteral("高 8 位运算器"));
    section(p,{481,518},QStringLiteral("寄存器组"));
    section(p,{746,518},QStringLiteral("PC 计数器"));
    section(p,{481,633},QStringLiteral("地址锁存器"));
    section(p,{715,632},QStringLiteral("RAM 程序存储器"));
    label(p,{960,402},QStringLiteral("指令寄存器"),10,Qt::AlignLeft,true);
    section(p,{1219,460},QStringLiteral("数据输出显示"));
    section(p,{284,673},QStringLiteral("微地址控制"));
    section(p,{284,837},QStringLiteral("微地址显示"));
    section(p,{284,1015},QStringLiteral("微地址输入"));
    section(p,{476,1015},QStringLiteral("微程序"));
    section(p,{162,583},QStringLiteral("8259 中断"));
    section(p,{162,685},QStringLiteral("8253 定时 / 计数器"));
    section(p,{157,926},QStringLiteral("0809 模数转换"));
    section(p,{164,999},QStringLiteral("0832 数模转换"));
    ref(p,{115,440},"IDT  DUAL PORT");
    ref(p,{142,798},"PC7—PC0");
    ref(p,{106,709},"PA7—PA0");
    ref(p,{185,709},"PB7—PB0");

    for (const auto& control : controls) {
        label(p,{control.slide.x(),250},q(control.silk),9,Qt::AlignHCenter);
        label(p,{control.slide.x(),259},q(control.secondary),7,Qt::AlignHCenter);
        label(p,control.lamp()+QPointF(0,11),QStringLiteral("L")+q(control.silk),7,Qt::AlignHCenter);
    }
    label(p,{757,133},QStringLiteral("LDDR4"),8,Qt::AlignHCenter);
    label(p,{796,133},QStringLiteral("LDDR3"),8,Qt::AlignHCenter);
    for (std::size_t i=0;i<kdSwitches.size();++i) {
        const int bit=7-static_cast<int>(i);
        indexed(p,{kdSwitches[i],565},"KD",bit,7);
        indexed(p,{kdSwitches[i],493},"LD",bit,7);
        indexed(p,busLamp(bit)+QPointF(0,12),"LZD",bit,7);
        indexed(p,busLamp(bit+8)+QPointF(0,13),"LZD",bit+8,7);
        indexed(p,{514+20.72*i,573},"LAD",bit,7);
    }
    for (std::size_t i=0;i<uaSwitches.size();++i) {
        const int bit=5-static_cast<int>(i);
        indexed(p,{uaSwitches[i],1002},"uA",bit);
        label(p,{uaSwitches[i],1011},q(switchName(static_cast<Switch>(i))),7,Qt::AlignHCenter);
        indexed(p,{307.3+25.45*i,871},"LK",bit);
        indexed(p,{314.5+25.1*i,705},"LuA",bit,7);
    }
    for (std::size_t i=0;i<microSwitches.size();++i) {
        const int bit=24-static_cast<int>(i);
        indexed(p,{microSwitches[i],1000},"MK",bit,7);
        indexed(p,{microLamps[i],i%2==0?706.:680.},"LMD",bit,6);
    }
    ref(p,{457,522},"1",11);
    ref(p,{457,552},"0",11);
    ref(p,{451,955},"1",11);
    ref(p,{451,989},"0",11);
    constexpr std::array<QPointF,8> jaReferences{{
        {490,459},{775,449},{500,207},{500,161},{1071,453},{1072,492},{},{447,774}
    }};
    for (std::size_t i=0;i<jaReferences.size();++i) {
        if (!jaReferences[i].isNull()) indexed(p,jaReferences[i],"JA",static_cast<int>(i)+1,10);
    }
    static constexpr std::array<std::array<std::string_view,2>,10> jumperSilk{{
        {"TS1 / T1",{}},{"TS2 / T2",{}},{"TS3 / T3",{}},{"TS4 / SD",{}},{"H24 / SP","H23"},
        {"W/R","OUTW/R"},{"Y2","LEDB"},{"16BIT","ZID / 8BIT"},{"16BIT","CN4 / 8BIT"},{"SP / SD",{}}
    }};
    for (std::size_t i=0;i<jPositions.size();++i) {
        const auto at=jPositions[i];
        indexed(p,at+QPointF(0,-10),"J",20+static_cast<int>(i));
        label(p,at+QPointF(0,11),q(jumperSilk[i][0]),7,Qt::AlignHCenter);
        label(p,at+QPointF(0,19),q(jumperSilk[i][1]),7,Qt::AlignHCenter);
    }
    const std::array pinNames{"ZI2","CN4","CN0"};
    for (std::size_t i=0;i<carryJumpers.size();++i)
        label(p,carryJumpers[i]+QPointF(0,12),q(pinNames[i]),7,Qt::AlignHCenter);
    ref(p,{1225,616},"CY",8);
    ref(p,{1225,632},"ZI",8);
    label(p,{resetButton.x(),891},QStringLiteral("复位"),10,Qt::AlignHCenter,true);
    label(p,{startLever.x(),1007},QStringLiteral("启动运行"),10,Qt::AlignHCenter,true);
    label(p,{manualPulse.x(),1007},QStringLiteral("手动脉冲"),10,Qt::AlignHCenter,true);
    label(p,{programming.x(),1007},QStringLiteral("编程"),10,Qt::AlignHCenter,true);
    const std::array programLabels{"写","读","运行"};
    for (int i=0;i<3;++i) label(p,{1129.,948.+19*i},q(programLabels[i]),8,Qt::AlignLeft,true);
    label(p,{runSlides[0].x(),915},QStringLiteral("运行"),10,Qt::AlignHCenter,true);
    label(p,{runSlides[1].x(),915},QStringLiteral("连续"),10,Qt::AlignHCenter,true);
    label(p,{runSlides[0].x(),1007},QStringLiteral("停止"),9,Qt::AlignHCenter,true);
    label(p,{runSlides[1].x(),1007},QStringLiteral("单步"),9,Qt::AlignHCenter,true);
    label(p,{runSlides[0].x(),1017},QStringLiteral("运行控制"),9,Qt::AlignHCenter,true);
    label(p,{runSlides[1].x(),1017},QStringLiteral("运行方式"),9,Qt::AlignHCenter,true);
    label(p,{runSlides[2].x(),1006},QStringLiteral("SWC"),9,Qt::AlignHCenter);
    label(p,{runSlides[3].x(),1006},QStringLiteral("SWA"),9,Qt::AlignHCenter);
    label(p,{runSlides[4].x(),1006},QStringLiteral("总清"),10,Qt::AlignHCenter,true);
}
} // namespace

const std::vector<ChipSite>& chipSites()
{
    static const auto sites=[] {
        std::vector<ChipSite> result;
        for (const auto& chip : chips) {
            const QRectF box=chip.vertical ? QRectF(chip.x-chip.h,chip.y,chip.h,chip.w) : QRectF(chip.x,chip.y,chip.w,chip.h);
            auto name=q(chip.id);
            if (!chip.part.empty()) name+="  "+q(chip.part);
            if (name.isEmpty()) name=QStringLiteral("指令寄存器区");
            result.push_back({box,name,chip.probe});
        }
        result.push_back({{132,203,50,50},"EPM240T100",Probe::Cpld});
        result.push_back({{1034,515,111,110},"DVCC  Cjh 2012",Probe::Timing});
        result.push_back({{1205,659,79,73},"U48  Pass",Probe::Flags});
        result.push_back({{1085,805,78,75},"Pass",Probe::Timing});
        return result;
    }();
    return sites;
}

void drawDialPointer(QPainter& p,QPointF center,double position,bool adjusting)
{
    const double angle=(135.+270.*position)*std::numbers::pi/180.;
    const QPointF cap=center-QPointF(0,3);
    const QPointF unit(std::cos(angle),std::sin(angle));
    p.setPen(QPen(QColor(adjusting?"#baf3ff":"#f5ead1"),3.5,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(cap+QPointF(unit.x()*5,unit.y()*4),cap+QPointF(unit.x()*16,unit.y()*14));
    if (adjusting) {
        p.setPen(QPen(QColor("#a7e2eb"),1.2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(center,30,25);
    }
}

void drawThumb(QPainter& p,QPointF center,SlideBody type,double position)
{
    const auto size=slideSize(type);
    const bool large=type==SlideBody::Large;
    const auto travel=type==SlideBody::Program?15.:size.height()*.138;
    const QPointF knob=center+QPointF(large?.5:0,(position-1)*travel);
    const auto stem=centered(knob,size.width()*.5,large?15:9);
    const auto tip=stem.translated(large?4.6:.9,-1.75);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(5,8,11,160));
    p.drawRoundedRect(stem.translated(1.8,2.1),1.25,1.25);
    p.setBrush(QColor("#171b1c"));
    p.drawPolygon(QPolygonF(QList<QPointF>{stem.topLeft(),tip.topLeft(),tip.topRight(),tip.bottomRight(),
                                          stem.bottomRight(),stem.bottomLeft()}));
    QLinearGradient plastic(tip.topLeft(),tip.bottomLeft());
    plastic.setColorAt(0,"#515852");
    plastic.setColorAt(.23,"#353b37");
    plastic.setColorAt(1,"#151b1d");
    p.setPen(QPen(QColor("#111819"),.7));
    p.setBrush(plastic);
    p.drawRoundedRect(tip,1.2,1.2);
    p.setPen(QPen(QColor("#11181a"),.78));
    for (int i=1;i<4;++i) {
        const double y=tip.top()+tip.height()*i/4;
        p.drawLine(QPointF(tip.left()+.9,y),QPointF(tip.right()-.9,y));
    }
    p.setPen(QPen(QColor("#62665c"),.65));
    p.drawLine(tip.topLeft()+QPointF(1,1.2),tip.topRight()+QPointF(-1,1.2));
}

void drawButton(QPainter& p,QPointF center,bool pressed)
{
    const auto base=centered(center,41,34);
    p.setPen(QPen(QColor("#6d6551"),.85));
    p.setBrush(QColor("#c4b997"));
    p.drawRoundedRect(base,2.5,2.5);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#59574e"));
    for (double x : {-15.,15.}) for (double y : {-11.,11.}) p.drawEllipse(center+QPointF(x,y),1.75,1.75);
    const QPointF cap=center+QPointF(0,pressed?1:-1);
    QRadialGradient cream(cap-QPointF(5,5),21);
    cream.setColorAt(0,pressed?"#e3dac5":"#fff9e8");
    cream.setColorAt(1,pressed?"#a69c83":"#c0b492");
    p.setPen(QPen(QColor("#8a826f"),.85));
    p.setBrush(cream);
    p.drawEllipse(cap,14.8,12.8);
}

void drawMomentarySwitch(QPainter& p,QPointF center,bool pressed)
{
    const auto base=centered(center,30,67);
    p.setPen(QPen(QColor("#778486"),.7));
    p.setBrush(housing);
    p.drawRoundedRect(base,2,2);
    const auto face=base.adjusted(5,5,-5,-6).translated(0,pressed?2:0);
    QLinearGradient polymer(face.topLeft(),face.bottomRight());
    polymer.setColorAt(0,pressed?"#313a3d":"#535b58");
    polymer.setColorAt(1,"#1a2428");
    p.setPen(QPen(QColor("#151d21"),.9));
    p.setBrush(polymer);
    p.drawRoundedRect(face,1.8,1.8);
    p.setPen(QPen(QColor("#111b20"),1.2));
    p.drawLine(face.topLeft()+QPointF(4,13),face.topRight()+QPointF(-4,13));
    p.drawLine(face.center()+QPointF(-7,-4),face.center()+QPointF(7,-4));
}


void drawFixedPanel(QPainter& p)
{
    p.save();
    boardSurface(p);
    boardTraces(p);
    drawHeaders(p);
    drawChips(p);
    passiveParts(p);
    for (const auto& control : controls) slideBase(p,control.slide,SlideBody::Large);
    for (const auto pt : runSlides) slideBase(p,pt,SlideBody::Large);
    for (double x : kdSwitches) slideBase(p,{x,533},SlideBody::Data);
    for (double x : uaSwitches) slideBase(p,{x,976},SlideBody::Data);
    for (std::size_t i=0;i<microSwitches.size();++i)
        slideBase(p,{microSwitches[i],975-i*.12},SlideBody::Micro);
    slideBase(p,{757,102},SlideBody::Narrow);
    slideBase(p,{796,102},SlideBody::Narrow);
    slideBase(p,programming,SlideBody::Program);
    for (std::size_t i=0;i<outputDigits.size();++i) {
        const auto pos=outputDigits[i];
        p.setPen(QPen(QColor("#918362"),1));
        p.setBrush(QColor("#d8ca9f"));
        p.drawRoundedRect(QRectF(pos-QPointF(8,2),QSizeF(49,61)),2,2);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#4d4634"));
        p.drawRect(QRectF(pos-QPointF(0,1),QSizeF(39,55)));
        indexed(p,pos+QPointF(18,65),"LED",static_cast<int>(i)+1);
    }
    silkscreen(p);
    p.restore();
}
} // namespace c8jh::ui::panel
