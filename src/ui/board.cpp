#include "ui/board.hpp"
#include "ui/panel_layout.hpp"

#include <QDesktopServices>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QUrl>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace c8jh::ui {
namespace {
using namespace panel;
constexpr int annotationScale=2;

QRectF around(QPointF center,double width,double height)
{
    return {center.x()-width/2,center.y()-height/2,width,height};
}

void lamp(QPainter& p,QPointF center,Level value,bool red,double radius=6)
{
    const bool lit=value==Level::High;
    const QColor accent=red?QColor("#ff5544"):QColor("#7cf84b");
    if (lit) {
        QColor glow=accent;
        glow.setAlpha(83);
        QRadialGradient halo(center,radius*2.25);
        halo.setColorAt(0,glow);
        halo.setColorAt(.39,glow);
        halo.setColorAt(1,Qt::transparent);
        p.setPen(Qt::NoPen);
        p.setBrush(halo);
        p.drawEllipse(center,radius*2.25,radius*2.25);
    }
    p.setPen(QPen(QColor("#9eaa9b"),.63));
    p.setBrush(QColor("#213344"));
    p.drawEllipse(center,radius+1.05,radius+.85);
    p.setPen(Qt::NoPen);
    if (lit) {
        QRadialGradient lens(center-QPointF(1.6,2.25),radius*1.5);
        lens.setColorAt(0,accent.lighter(200));
        lens.setColorAt(.46,accent.lighter(128));
        lens.setColorAt(.73,accent);
        lens.setColorAt(1,accent.darker(183));
        p.setBrush(lens);
    } else {
        p.setBrush(red ? QColor("#713234") : QColor("#346747"));
    }
    p.drawEllipse(center,radius,radius*.96);
    p.setBrush(lit ? QColor(255,255,224,190) : red ? QColor("#a0524e") : QColor("#678c69"));
    p.drawEllipse(center-QPointF(1.5,1.9),radius*.29,radius*.19);
}

void shunt(QPainter& p,QPointF center,int position,bool vertical=false,double pitch=8)
{
    p.save();
    p.translate(center);
    if (vertical) p.rotate(90);
    const QRectF header(-pitch*1.62,-4.7,pitch*3.24,9.4);
    p.setPen(QPen(QColor("#c9bd94"),.6));
    p.setBrush(vertical ? QColor("#a75b4f") : QColor("#d7d0ad"));
    p.drawRoundedRect(header,1,1);
    for (int i=-1;i<=1;++i) {
        p.setPen(QPen(QColor("#584b32"),.8));
        p.setBrush(QColor("#d5b783"));
        p.drawRect(around({i*pitch,0},3.2,3.2));
    }
    if (position!=0) {
        const auto cap=around({position*pitch*.54,0},pitch*1.9,9.1);
        p.setPen(QPen(QColor("#171410"),.8));
        p.setBrush(QColor("#2f2b21"));
        p.drawRoundedRect(cap,.8,.8);
        p.setPen(QPen(QColor("#bbaa83"),1));
        p.drawLine(cap.topLeft()+QPointF(2,1.3),cap.topRight()+QPointF(-2,1.3));
        p.setBrush(QColor("#cdbc8a"));
        p.drawRect(around(cap.center(),4.2,2.6));
    }
    p.restore();
}

void digit(QPainter& p, QPointF origin, QChar value)
{
    constexpr std::array<unsigned,16> masks{0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,
        0x7f,0x6f,0x77,0x7c,0x39,0x5e,0x79,0x71};
    constexpr std::array<QLineF,7> strokes{{{15,11,32,11},{34,14,32,26},{31,30,28,44},
        {25,47,7,47},{5,44,8,30},{9,26,12,14},{11,29,29,29}}};
    const auto nibble=QStringLiteral("0123456789ABCDEF").indexOf(value.toUpper());
    const unsigned mask=value.isSpace() ? 0 : nibble<0 ? 0x40 : masks[nibble];
    p.save();
    p.translate(origin);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#222326"));
    p.drawRect(QRectF(0,2,39,51));
    for (int i=0; i<7; ++i) {
        const auto& line=strokes[i];
        const auto parallel=line.unitVector().p2()-line.p1();
        const QPointF side(-parallel.y()*2,parallel.x()*2);
        const QPolygonF segment(QList<QPointF>{line.p1(),line.p1()+parallel*2.2+side,line.p2()-parallel*2.2+side,
                               line.p2(),line.p2()-parallel*2.2-side,line.p1()+parallel*2.2-side});
        p.setBrush(mask&(1u<<i) ? QColor("#ff6a31") : QColor("#645642"));
        p.drawPolygon(segment);
    }
    p.setBrush(QColor("#645642"));
    p.drawEllipse(QPointF(34,47),2.2,2.2);
    p.restore();
}

void ribbon(QPainter& p, QPointF first, QPointF second, double bow)
{
    const std::array<QColor,8> colors{QColor("#724533"),QColor("#ae3324"),QColor("#c76a28"),
        QColor("#ddae35"),QColor("#347348"),QColor("#3272a0"),QColor("#69517b"),QColor("#95948d")};
    const auto strand=[&](double dx) {
        QPainterPath path(first+QPointF(dx,0));
        const double pull=(second.x()-first.x())*.09;
        path.cubicTo(first+QPointF(dx+pull,bow),second+QPointF(dx-pull,bow),second+QPointF(dx,0));
        return path;
    };
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(15,13,14,100),22,Qt::SolidLine,Qt::RoundCap));
    p.drawPath(strand(0).translated(1,3));
    for (std::size_t i=0; i<colors.size(); ++i) {
        const auto path=strand((i-3.5)*6.7);
        p.setPen(QPen(colors[i].darker(134),2.45,Qt::SolidLine,Qt::RoundCap));
        p.drawPath(path);
        p.setPen(QPen(colors[i].lighter(117),1.1,Qt::SolidLine,Qt::RoundCap));
        p.drawPath(path.translated(-.3,-.32));
    }
    for (const auto end : {first,second}) {
        const auto fitting=around(end,61,12);
        QLinearGradient plastic(fitting.topLeft(),fitting.bottomLeft());
        plastic.setColorAt(0,"#58524a");
        plastic.setColorAt(.36,"#252421");
        plastic.setColorAt(1,"#121314");
        p.setPen(QPen(QColor("#1b1a17"),1));
        p.setBrush(plastic);
        p.drawRoundedRect(fitting,1.5,1.5);
        for (int i=0; i<8; ++i) {
            p.setPen(QPen(QColor("#827967"),1));
            const double x=end.x()+(i-3.5)*6.7;
            p.drawLine(QPointF(x,end.y()+2.0),QPointF(x,end.y()+4.2));
        }
    }
}
}

QFont mono(int pixels,bool bold)
{
    QFont font(QStringLiteral("Cascadia Mono"));
    font.setStyleHint(QFont::Monospace);
    font.setPixelSize(pixels);
    font.setBold(bold);
    return font;
}

using namespace panel;

Board::Board(Machine& machine,QWidget* parent) : QWidget(parent),machine_(machine)
{
    for (std::size_t i=0;i<dials.size();++i) dialPositions_[i]=dials[i].initial;
    buildHitRegions();
    motion_.setUpdateInterval(16);
    connect(&motion_,&QTimeLine::valueChanged,this,[this]{update();});
    setMouseTracking(true);
    setMinimumSize(470,365);
    setAccessibleName(QStringLiteral("DVCC-C8JH 实物接线与开关面板"));
}

void Board::animateSwitches()
{
    previousSwitches_=machine_.state().panel;
    previousInput_=machine_.state().kd;
    motion_.stop();
    motion_.start();
}

void Board::showGuideFocus(const QList<QRectF>& regions, bool closeUp, bool pressed)
{
    guideRegions_=regions;
    closeUp_=closeUp;
    guidePressed_=pressed;
    update();
}

QTransform Board::transform() const
{
    if (closeUp_ && !guideRegions_.isEmpty()) {
        const auto region=guideRegions_.first();
        const auto scale=std::min({width()/(region.width()+32.),height()/(region.height()+53.),2.3});
        const auto center=region.center();
        const auto left=std::clamp(center.x()-width()/(2*scale),0.,std::max(0.,dimensions.width()-width()/scale));
        const auto top=std::clamp(center.y()-height()/(2*scale),0.,std::max(0.,dimensions.height()-height()/scale));
        return QTransform().scale(scale,scale).translate(-left,-top);
    }
    const auto scale=std::min(width()/dimensions.width(),height()/dimensions.height())*zoom_;
    return QTransform().translate(width()/2.0+offset_.x(),height()/2.0+offset_.y()).scale(scale,scale)
        .translate(-dimensions.width()/2,-dimensions.height()/2);
}

QPoint Board::displayPoint(QPointF boardPoint) const { return transform().map(boardPoint).toPoint(); }

void Board::zoomAt(double factor,QPointF anchor)
{
    const auto old=transform().inverted().map(anchor);
    zoom_=std::clamp(zoom_*factor,1.,5.);
    if (zoom_==1) offset_={};
    else offset_+=anchor-transform().map(old);
    updateHover(cursor_);
    update();
}

void Board::zoom(double factor) { zoomAt(factor,rect().center()); }

void Board::fit()
{
    zoom_=1;
    offset_={};
    updateHover(cursor_);
    update();
}

void Board::setTool(Tool tool)
{
    tool_=tool;
    annotating_=false;
    hovered_=nullptr;
    hoveredDial_.reset();
    setCursor(Qt::OpenHandCursor);
    updateHover(cursor_);
    update();
}

void Board::paintAnnotation(Tool tool,const QPointF* points,int count)
{
    if (annotations_.isNull()) {
        annotations_=QImage(dimensions.toSize()*annotationScale,QImage::Format_ARGB32_Premultiplied);
        annotations_.fill(Qt::transparent);
    }
    QPainter painter(&annotations_);
    painter.scale(annotationScale,annotationScale);
    painter.setRenderHint(QPainter::Antialiasing);
    if (tool==Tool::Eraser) painter.setCompositionMode(QPainter::CompositionMode_Clear);
    const double thickness=tool==Tool::Marker?7.:29.;
    const QColor ink("#ffd45a");
    if (count==1) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        painter.drawEllipse(points[0],thickness/2,thickness/2);
    } else {
        painter.setPen(QPen(ink,thickness,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        painter.drawPolyline(points,count);
    }
}

void Board::appendAnnotationPoint(QPointF point)
{
    auto& stroke=strokes_.back();
    auto& points=stroke.points;
    if (points.isEmpty()) {
        points.append(point);
        paintAnnotation(stroke.tool,&point,1);
    } else if (points.last()!=point) {
        const QPointF segment[]{points.last(),point};
        points.append(point);
        paintAnnotation(stroke.tool,segment,2);
    }
    update();
}

void Board::undoAnnotation()
{
    if (strokes_.empty()) return;
    annotating_=false;
    strokes_.pop_back();
    annotations_.fill(Qt::transparent);
    for (const auto& stroke:strokes_)
        paintAnnotation(stroke.tool,stroke.points.constData(),static_cast<int>(stroke.points.size()));
    if (canUndoAnnotationChanged) canUndoAnnotationChanged(!strokes_.empty());
    update();
}

void Board::target(QRectF area,QString description,std::function<void()> activate)
{
    hits_.push_back({area,std::move(description),std::move(activate)});
}

const Board::Hit* Board::at(QPointF screenPoint) const
{
    const auto where=transform().inverted().map(screenPoint);
    for (const auto& hit : hits_) if (hit.rect.contains(where)) return &hit;
    return nullptr;
}

void Board::connectPort(Port port)
{
    auto wiring=machine_.state().wiring;
    const bool low=port.group==PortGroup::External || port.group==PortGroup::Internal;
    const auto counterpart=[](PortGroup group) {
        switch (group) {
        case PortGroup::External: return PortGroup::Internal;
        case PortGroup::Internal: return PortGroup::External;
        case PortGroup::AluHigh: return PortGroup::HighBus;
        case PortGroup::HighBus: return PortGroup::AluHigh;
        }
        return PortGroup::External;
    };
    if (selectedPort_ && selectedPort_->group==counterpart(port.group)) {
        if (low) {
            wiring.ribbon=true;
            wiring.externalSocket=port.group==PortGroup::External ? port.index : selectedPort_->index;
            wiring.internalSocket=port.group==PortGroup::Internal ? port.index : selectedPort_->index;
        } else {
            wiring.highRibbon=true;
            wiring.highSocket=port.group==PortGroup::HighBus ? port.index : selectedPort_->index;
        }
        selectedPort_.reset();
        machine_.setWiring(wiring);
        if (message) message(QStringLiteral("排线已接通"));
        return;
    }
    const bool plugged=low
        ? wiring.ribbon && port.index==(port.group==PortGroup::External ? wiring.externalSocket : wiring.internalSocket)
        : wiring.highRibbon && (port.group==PortGroup::AluHigh || port.index==wiring.highSocket);
    if (plugged) {
        if (low) wiring.ribbon=false;
        else wiring.highRibbon=false;
        selectedPort_.reset();
        machine_.setWiring(wiring);
        if (message) message(QStringLiteral("已拔下排线"));
    } else if (selectedPort_==port) {
        selectedPort_.reset();
        if (message) message(QStringLiteral("已取消接线"));
    } else {
        selectedPort_=port;
        if (message) message(low ? QStringLiteral("请选择另一侧的总线插座完成接线")
                                 : QStringLiteral("请选择 ALUO1′ 或另一端的 KBUS 插座"));
    }
}

void Board::buildHitRegions()
{
    hits_.reserve(100);
    const auto flip=[this](QPointF position,Switch signal,bool large=false) {
        target(around(position,large?39:20,large?77:54),
            q(switchName(signal))+QStringLiteral(" · 上拨为 1，下拨为 0"),
            [this,signal]{machine_.setSwitch(signal,!machine_.state().switchValue(signal));});
    };
    for (std::size_t i=0;i<kdSwitches.size();++i) {
        const int n=7-static_cast<int>(i);
        const auto mask=static_cast<uint8_t>(1u<<n);
        target(around({kdSwitches[i],533},20,54),QStringLiteral("KD%1 · 数据输入").arg(n),
            [this,mask]{machine_.setInput(machine_.state().kd^mask);});
    }
    for (std::size_t i=0;i<uaSwitches.size();++i) {
        const int n=5-static_cast<int>(i);
        const auto mask=static_cast<uint8_t>(1u<<n);
        target(around({uaSwitches[i],976},24,50),
               QStringLiteral("uA%1 / %2").arg(n).arg(q(switchName(static_cast<Switch>(i)))),
               [this,mask]{machine_.setPanelAddress(machine_.state().uaSwitch^mask);});
    }
    for (std::size_t i=0;i<microSwitches.size();++i) {
        const int n=23-static_cast<int>(i);
        const auto mask=1u<<n;
        target(around({microSwitches[i],975-i*.12},18.7,49),QStringLiteral("MK%1 · 微指令输入").arg(n+1),
               [this,mask]{machine_.setPanelWord(machine_.state().mkSwitch^mask);});
    }
    for (const auto& control : controls) flip(control.slide,control.signal,true);
    flip({757,102},Switch::LDDR4);
    flip({796,102},Switch::LDDR3);
    flip(runSlides[2],Switch::SWC,true);
    flip(runSlides[3],Switch::SWA,true);

    for (std::size_t i=0;i<jaJumpers.size();++i) {
        const auto& jumper=jaJumpers[i];
        if (jumper.center.isNull()) continue;
        const auto name=QStringLiteral("JA%1").arg(i+1);
        const auto first=q(jumper.first.text);
        const auto second=q(jumper.second.text);
        const auto detail=(jumper.vertical ? QStringLiteral("%1 · 上：%2　下：%3")
                                           : QStringLiteral("%1 · 左：%2　右：%3")).arg(name,first,second);
        const auto setPosition=[this,i,name](bool value){
            const auto& jumper=jaJumpers[i];
            auto wiring=machine_.state().wiring;
            if (wiring.ja[i]!=value) {
                wiring.ja[i]=value;
                const auto mode=machine_.state().mode;
                if (i==5 && (mode==Mode::Manual || mode==Mode::Run)) {
                    if (action) action(PanelAction::Stop);
                    machine_.setMode(value ? Mode::Manual : Mode::Run);
                }
                machine_.setWiring(wiring);
            }
            if (message) {
                auto status=name+QStringLiteral(" · ")+q(value==jumper.firstValue?jumper.first.text:jumper.second.text);
                if (i==0 || i==1 || i==4) status+=QStringLiteral(" · 已记录跳帽位置");
                message(status);
            }
        };
        target(jumper.first.label,detail,[setPosition,value=jumper.firstValue]{setPosition(value);});
        target(jumper.second.label,detail,[setPosition,value=!jumper.firstValue]{setPosition(value);});
        target(around(jumper.center,jumper.vertical?20:31,jumper.vertical?31:19),detail,
            [this,i,setPosition]{setPosition(!machine_.state().wiring.ja[i]);});
    }
    for (std::size_t i=0;i<jPositions.size();++i) {
        target(around(jPositions[i],34,20),QStringLiteral("J%1 · %2").arg(i+20).arg(q(jNames[i]))+
               ((i>=4 && i<=6) || i==9 ? QStringLiteral(" · 仅记录跳帽位置") : QString{}),
            [this,i]{
                auto wiring=machine_.state().wiring;
                wiring.j[i]=!wiring.j[i];
                machine_.setWiring(wiring);
            });
    }

    target(around(carryJumpers[0],20,17),QStringLiteral("ZI2 · 跳帽"),[this]{
        auto wiring=machine_.state().wiring;
        wiring.ziLink=!wiring.ziLink;
        machine_.setWiring(wiring);
    });
    for (std::size_t i=1;i<carryJumpers.size();++i) {
        target(around(carryJumpers[i],20,17),QStringLiteral("CN4 / CN0 · 成对短接"),[this]{
            auto wiring=machine_.state().wiring;
            wiring.cnLink=!wiring.cnLink;
            machine_.setWiring(wiring);
        });
    }

    const auto port=[this](QPointF point,Port endpoint,QString name) {
        target(around(point,72,19),name+QStringLiteral(" · 接线 / 拔线"),[this,endpoint]{connectPort(endpoint);});
    };
    for (uint8_t i=0;i<3;++i) {
        port(externalPorts[i],{PortGroup::External,i},QStringLiteral("EXJ%1").arg(i+1));
        port(internalPorts[i],{PortGroup::Internal,i},QStringLiteral("BUS%1").arg(i+1));
    }
    for (uint8_t i=0;i<2;++i) port(highPorts[i],{PortGroup::HighBus,i},QStringLiteral("KBUS%1").arg(i));
    port(highOutput,{PortGroup::AluHigh,0},QStringLiteral("ALUO1′"));

    const std::array names{"写","读","运行"};
    for (int i=0;i<3;++i) {
        target({1102,937.+i*19,47,19},QStringLiteral("编程 · %1").arg(q(names[i])),[this,i] {
            if (action) action(PanelAction::Stop);
            const auto mode=i==0 ? Mode::Write : i==1 ? Mode::Read
                : machine_.state().wiring.ja[5] ? Mode::Manual : Mode::Run;
            machine_.setMode(mode);
        });
    }
    target(around(runSlides[0],44,79),QStringLiteral("运行控制 · 运行 / 停止"),[this]{
        const bool enabled=!machine_.state().switchValue(Switch::RunEnable);
        machine_.setSwitch(Switch::RunEnable,enabled);
        if (!enabled && action) action(PanelAction::Stop);
    });
    target(around(runSlides[1],44,79),QStringLiteral("运行方式 · 连续：反复发出时序；单步：每次只发一个周期"),[this]{
        const bool continuous=!machine_.state().switchValue(Switch::Continuous);
        machine_.setSwitch(Switch::Continuous,continuous);
        if (!continuous && action) action(PanelAction::Stop);
    });
    target(around(runSlides[4],45,79),QStringLiteral("总清 · 拨向上方执行总清"),[this]{
        const bool clear=!machine_.state().switchValue(Switch::Clear);
        machine_.setSwitch(Switch::Clear,clear);
        if (clear && action) action(PanelAction::Reset);
    });
    target(around(startLever,35,75),QStringLiteral("启动运行 · 运行控制置「运行」后，按所选方式发出 TS1～TS4"),[this]{
        if (action) action(PanelAction::Start);
    });
    target(around(manualPulse,34,72),QStringLiteral("手动脉冲 · J23 拨至 SD 后发出 T4"),[this]{
        if (action) action(PanelAction::ManualPulse);
    });
    target(around(resetButton,42,40),QStringLiteral("复位"),[this]{
        if (action) action(PanelAction::Reset);
    });
    for (std::size_t i=0;i<extensionSlides.size();++i) {
        const QString name=i==0?QStringLiteral("CPLD 区开关"):QStringLiteral("外设区开关");
        target(around(extensionSlides[i],27,51),name,[this,i,name]{
            auto wiring=machine_.state().wiring;
            auto& enabled=i==0?wiring.cpldEnabled:wiring.peripheralEnabled;
            enabled=!enabled;
            machine_.setWiring(wiring);
            if (message) message(name+(enabled?QStringLiteral(" · 已接通"):QStringLiteral(" · 已断开")));
        });
    }
    target(projectLinkArea,QStringLiteral("在浏览器中查看 GitHub 项目说明与程序下载"),[this]{
        if (!QDesktopServices::openUrl(QUrl(q(projectReadme))) && message)
            message(QStringLiteral("请在浏览器中打开 ")+q(projectReadme));
    });
    for (int bit=0;bit<16;++bit) {
        const ChipSite indicator{around(busLamp(bit),17,18),QStringLiteral("LZD%1").arg(bit),
            bit<8?Probe::Internal:Probe::HighBus,bit};
        target(indicator.bounds,indicator.name+QStringLiteral(" · 查看总线位电平和驱动"),[this,indicator]{
            selectedChip_=indicator.bounds;
            if (chipSelected) chipSelected(indicator);
        });
    }
    for (const auto& chip : chipSites()) {
        target(chip.bounds.adjusted(-1,-2,1,2),chip.name+QStringLiteral(" · 查看模块状态"),[this,chip]{
            selectedChip_=chip.bounds;
            if (chipSelected) chipSelected(chip);
        });
    }
}

void Board::drawPanel(QPainter& painter)
{
    const auto scale=closeUp_ ? 2. : std::clamp(std::ceil(painter.transform().m11()*devicePixelRatioF()),1.,4.);
    const auto size=(dimensions*scale).toSize();
    if (panelCache_.size()!=size) {
        panelCache_=QImage(size,QImage::Format_ARGB32_Premultiplied);
        panelCache_.fill(Qt::transparent);
        QPainter cachePainter(&panelCache_);
        cachePainter.setRenderHint(QPainter::Antialiasing);
        cachePainter.scale(scale,scale);
        drawFixedPanel(cachePainter);
    }
    painter.drawImage(bounds,panelCache_);
}

void Board::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.setTransform(transform());
    drawPanel(p);
    p.setClipRect(pcb);

    const auto& s=machine_.state();
    const auto bit=[&](bool high) { return level(s.power && high); };
    const auto powered=[&](Level value) { return s.power ? value : Level::Low; };
    const auto bank=[&](double first,double y,double step,Byte value) {
        for (int i=0;i<8;++i) lamp(p,{first+step*i,y},powered(value.bit(7-i)),i<4);
    };
    const auto progress=motion_.state()==QTimeLine::Running?motion_.currentValue():1.;
    const auto position=[progress](bool before,bool after) {
        return std::lerp(before?0.:2.,after?0.:2.,progress);
    };
    const auto flip=[&](QPointF pos,Switch signal,SlideBody body) {
        drawThumb(p,pos,body,position(previousSwitches_[size_t(signal)],s.switchValue(signal)));
    };

    for (std::size_t i=0;i<extensionSlides.size();++i) {
        const bool on=i==0?s.wiring.cpldEnabled:s.wiring.peripheralEnabled;
        drawThumb(p,extensionSlides[i],SlideBody::Data,on?0:2);
        lamp(p,extensionLamps[i],bit(on),true);
    }
    if (!selectedChip_.isNull()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#9af3db"),2.2));
        p.drawRoundedRect(selectedChip_.adjusted(-3,-3,3,3),3,3);
    }
    for (int busBit=0;busBit<16;++busBit) {
        const auto& bus=busBit<8?s.bus:s.highBus;
        lamp(p,busLamp(busBit),powered(bus.value.bit(busBit%8)),busBit%8>=4);
    }
    bank(514,560.5,20.72,s.address.q);
    for (std::size_t i=0;i<kdSwitches.size();++i) {
        const bool high=s.kd&(0x80u>>i);
        lamp(p,{kdSwitches[i],482},bit(high),i<4);
        const bool previous=previousInput_&(0x80u>>i);
        drawThumb(p,{kdSwitches[i],533},SlideBody::Data,position(previous,high));
    }

    const uint8_t address=s.wiring.ja[7] ? s.uaSwitch : s.microAddress;
    for (std::size_t i=0;i<uaSwitches.size();++i) {
        const auto mask=0x20u>>i;
        const bool high=s.uaSwitch&mask;
        lamp(p,{314.5+25.1*i,692.4},bit(address&mask),i<3);
        lamp(p,{307.3+25.45*i,858.8},bit(high),i<3);
        drawThumb(p,{uaSwitches[i],976},SlideBody::Data,position(previousSwitches_[i],high));
    }

    const uint32_t word=s.mode==Mode::Read || s.mode==Mode::Run ? s.instruction : s.mkSwitch;
    for (std::size_t i=0;i<microSwitches.size();++i) {
        const auto mask=0x800000u>>i;
        lamp(p,{microLamps[i],694},bit(word&mask),i%8<4);
        drawThumb(p,{microSwitches[i],975-i*.12},SlideBody::Micro,s.mkSwitch&mask?0:2);
    }

    for (const auto& control : controls) {
        const bool high=s.switchValue(control.signal);
        flip(control.slide,control.signal,SlideBody::Large);
        lamp(p,control.lamp(),bit(high),control.red,6.5);
    }
    flip({757,102},Switch::LDDR4,SlideBody::Narrow);
    flip({796,102},Switch::LDDR3,SlideBody::Narrow);
    lamp(p,{757,147},bit(s.switchValue(Switch::LDDR4)),true,6.1);
    lamp(p,{796,147},bit(s.switchValue(Switch::LDDR3)),false,6.1);
    for (std::size_t i=0;i<dials.size();++i)
        drawDialPointer(p,dials[i].center,dialPositions_[i],draggedDial_==i || hoveredDial_==i);
    lamp(p,{1214,616},powered(s.carry.q),true);
    lamp(p,{1215,632},powered(s.zero.q),false);
    lamp(p,{1272,914},bit(s.switchValue(Switch::SWC)),true,6.3);
    lamp(p,{1327,914},bit(s.switchValue(Switch::SWA)),false,6.3);
    lamp(p,{1377,913},bit(s.switchValue(Switch::Clear)),true,6.3);

    const QString digits=s.power ? q(s.output.q.hex()) : QStringLiteral("  ");
    digit(p,outputDigits[0],digits.at(0));
    digit(p,outputDigits[1],digits.at(1));

    QFont jumperFont(QStringLiteral("Microsoft YaHei UI"));
    jumperFont.setPixelSize(10);
    jumperFont.setWeight(QFont::DemiBold);
    p.setFont(jumperFont);
    const auto drawOption=[&p](const JumperOption& option,bool selected){
        p.setPen(Qt::NoPen);
        p.setBrush(selected ? QColor("#bce9db") : QColor("#153969"));
        p.drawRoundedRect(option.label,2,2);
        p.setPen(selected ? QColor("#153b45") : QColor("#e5edf4"));
        p.drawText(option.label,Qt::AlignCenter,q(option.text));
    };
    for (std::size_t i=0;i<jaJumpers.size();++i) {
        const auto& jumper=jaJumpers[i];
        if (jumper.center.isNull()) continue;
        const bool first=s.wiring.ja[i]==jumper.firstValue;
        shunt(p,jumper.center,first?-1:1,jumper.vertical,6.1);
        drawOption(jumper.first,first);
        drawOption(jumper.second,!first);
    }
    for (std::size_t i=0;i<jPositions.size();++i) {
        const int open=i<3 || i==9 ? 0 : -1;
        shunt(p,jPositions[i],s.wiring.j[i]?1:open);
    }
    shunt(p,carryJumpers[0],s.wiring.ziLink?1:0,false,4.5);
    shunt(p,carryJumpers[1],s.wiring.cnLink?1:0,false,4.5);
    shunt(p,carryJumpers[2],s.wiring.cnLink?1:0,false,4.5);

    if (s.wiring.ribbon) ribbon(p,externalPorts[s.wiring.externalSocket],internalPorts[s.wiring.internalSocket],-48);
    if (s.wiring.highRibbon) ribbon(p,highPorts[s.wiring.highSocket],highOutput,-102);
    if (selectedPort_) {
        const auto& port=*selectedPort_;
        QPointF selected;
        switch (port.group) {
        case PortGroup::External: selected=externalPorts[port.index]; break;
        case PortGroup::Internal: selected=internalPorts[port.index]; break;
        case PortGroup::AluHigh: selected=highOutput; break;
        case PortGroup::HighBus: selected=highPorts[port.index]; break;
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#ffe17e"),1.8));
        p.drawRoundedRect(around(selected,72,19),2,2);
        const QPointF pointer=transform().inverted().map(cursor_);
        if (!dragging_ && pcb.contains(pointer)) {
            QPainterPath guide(selected);
            guide.cubicTo(selected+QPointF(0,-26),pointer+QPointF(0,-16),pointer);
            p.setPen(QPen(QColor("#e6c87e"),1.45,Qt::DashLine,Qt::RoundCap));
            p.drawPath(guide);
        }
    }

    drawThumb(p,programming,SlideBody::Program,s.mode==Mode::Write ? 0 : s.mode==Mode::Read ? 1 : 2);
    flip(runSlides[0],Switch::RunEnable,SlideBody::Large);
    flip(runSlides[1],Switch::Continuous,SlideBody::Large);
    flip(runSlides[2],Switch::SWC,SlideBody::Large);
    flip(runSlides[3],Switch::SWA,SlideBody::Large);
    flip(runSlides[4],Switch::Clear,SlideBody::Large);
    const auto pressed=[this](QPointF pt) {
        return (pressed_ && pressed_->rect.contains(pt)) ||
               (guidePressed_ && !guideRegions_.isEmpty() && guideRegions_.first().contains(pt));
    };
    drawMomentarySwitch(p,startLever,pressed(startLever));
    drawMomentarySwitch(p,manualPulse,pressed(manualPulse));
    drawButton(p,resetButton,pressed(resetButton));

    if (!guideRegions_.isEmpty()) {
        p.save();
        const auto view=p.transform();
        p.resetTransform();
        QPainterPath shade;
        shade.addRect(view.mapRect(pcb));
        const auto outline=[&](const QRectF& area) {
            return view.mapRect(area).adjusted(-3,-3,3,3);
        };
        for (const auto& area:guideRegions_) shade.addRoundedRect(outline(area),5,5);
        p.fillPath(shade,QColor(3,15,34,closeUp_?45:72));
        p.setBrush(Qt::NoBrush);
        for (const auto& area:guideRegions_) {
            const auto frame=outline(area);
            p.setPen(QPen(QColor(5,23,43,190),4.5));
            p.drawRoundedRect(frame,5,5);
            p.setPen(QPen(QColor("#ffda57"),2.4));
            p.drawRoundedRect(frame,5,5);
            if (!closeUp_) {
                const bool below=frame.top()<28;
                const auto point=QPointF(frame.center().x(),below?frame.bottom()+3:frame.top()-3);
                const double dy=below?11.:-11.;
                p.setBrush(QColor("#ffda57"));
                p.setPen(QPen(QColor("#172f45"),1));
                p.drawPolygon(QPolygonF{point, point+QPointF(-7,dy), point+QPointF(7,dy)});
                p.setBrush(Qt::NoBrush);
            }
        }
        p.restore();
    }
    if (hovered_ && hovered_->activate && !dragging_) {
        p.setBrush(QColor(155,226,238,17));
        p.setPen(QPen(QColor("#a7e2eb"),1.15));
        p.drawRoundedRect(hovered_->rect,2.5,2.5);
        for (const auto& control : controls) {
            if (hovered_->rect.contains(control.slide))
                p.drawEllipse(control.lamp(),9,9);
        }
    }
    if (!strokes_.empty()) {
        p.setOpacity(.92);
        p.drawImage(bounds,annotations_);
    }
    const auto pointer=transform().inverted().map(cursor_);
    if (tool_==Tool::Eraser && !dragging_ && pcb.contains(pointer)) {
        p.setOpacity(1);
        p.setPen(QPen(QColor("#fff"),1.15));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(pointer,14.5,14.5);
    }
}

std::optional<std::size_t> Board::dialAt(QPointF position) const
{
    const auto boardPoint=transform().inverted().map(position);
    for (std::size_t i=0;i<dials.size();++i) {
        const auto relative=boardPoint-dials[i].center;
        const double x=relative.x()/31.;
        const double y=relative.y()/26.;
        if (x*x+y*y<=1.) return i;
    }
    return std::nullopt;
}

QString Board::dialStatus(std::size_t index) const
{
    return QStringLiteral("%1 · 旋钮位置 %2%").arg(q(dials[index].name)).arg(std::lround(dialPositions_[index]*100.));
}

void Board::adjustDial(std::size_t index,double amount)
{
    dialPositions_[index]=std::clamp(dialPositions_[index]+amount,0.,1.);
    const auto status=dialStatus(index);
    setToolTip(status+QStringLiteral(" · 拖动旋钮或用滚轮调节"));
    if (message) message(status);
    update();
}

void Board::moveDial(QPointF position)
{
    const auto index=*draggedDial_;
    const auto previous=std::exchange(lastDrag_,position);
    if (previous==position) return;
    if (!rotateByAngle_) {
        const auto delta=position-previous;
        adjustDial(index,(delta.x()-delta.y())/125.);
        return;
    }
    const auto center=transform().map(dials[index].center);
    const auto from=previous-center;
    const auto to=position-center;
    const auto minRadius=8.*transform().m11();
    if (QPointF::dotProduct(from,from)<minRadius*minRadius ||
        QPointF::dotProduct(to,to)<minRadius*minRadius) return;
    const double angle=std::atan2(to.y(),to.x())-std::atan2(from.y(),from.x());
    adjustDial(index,std::remainder(angle,2.*std::numbers::pi)/(1.5*std::numbers::pi));
}

void Board::updateHover(QPointF position)
{
    if (tool_!=Tool::Operate) {
        setCursor(Qt::CrossCursor);
        setToolTip({});
        return;
    }
    const auto dial=dialAt(position);
    const auto* hit=dial ? nullptr : at(position);
    if (hit==hovered_ && dial==hoveredDial_) return;
    hovered_=hit;
    hoveredDial_=dial;
    if (dial) {
        setCursor(Qt::SizeVerCursor);
        setToolTip(dialStatus(*dial)+QStringLiteral(" · 拖动旋钮或用滚轮调节"));
        return;
    }
    setCursor(hit && hit->activate ? Qt::PointingHandCursor : Qt::OpenHandCursor);
    setToolTip(hit ? hit->description : QStringLiteral("滚轮缩放 · 按住空白处拖动"));
}

void Board::mousePressEvent(QMouseEvent* event)
{
    cursor_=event->position();
    if (event->button()==Qt::LeftButton) {
        if (tool_!=Tool::Operate) {
            const auto point=transform().inverted().map(cursor_);
            if (pcb.contains(point) && (tool_==Tool::Marker || !strokes_.empty())) {
                strokes_.push_back({tool_,{}});
                annotating_=true;
                appendAnnotationPoint(point);
                if (canUndoAnnotationChanged) canUndoAnnotationChanged(true);
            }
            return;
        }
        if (const auto dial=dialAt(cursor_)) {
            draggedDial_=dial;
            lastDrag_=cursor_;
            const auto delta=transform().inverted().map(cursor_)-dials[*dial].center;
            rotateByAngle_=QPointF::dotProduct(delta,delta)>14.*14.;
            updateHover(cursor_);
            if (message) message(dialStatus(*dial));
            update();
            return;
        }
        if (const auto* hit=at(cursor_); hit && hit->activate) {
            pressed_=hit;
            updateHover(cursor_);
            update();
            return;
        }
    }
    if (event->button()==Qt::LeftButton || event->button()==Qt::MiddleButton) {
        dragging_=true;
        lastDrag_=cursor_;
        setToolTip({});
        setCursor(Qt::ClosedHandCursor);
    }
}

void Board::mouseMoveEvent(QMouseEvent* event)
{
    cursor_=event->position();
    if (annotating_) {
        appendAnnotationPoint(transform().inverted().map(cursor_));
    } else if (draggedDial_) {
        moveDial(cursor_);
    } else if (dragging_ && zoom_>1) {
        offset_+=cursor_-lastDrag_;
        const double limit=std::max(width(),height())*zoom_*.55;
        offset_.setX(std::clamp(offset_.x(),-limit,limit));
        offset_.setY(std::clamp(offset_.y(),-limit,limit));
        lastDrag_=cursor_;
        update();
    } else if (!dragging_) {
        const auto* previous=hovered_;
        const auto previousDial=hoveredDial_;
        updateHover(cursor_);
        if (previous!=hovered_ || previousDial!=hoveredDial_ || selectedPort_ || tool_==Tool::Eraser) update();
    }
}

void Board::mouseReleaseEvent(QMouseEvent* event)
{
    cursor_=event->position();
    if (annotating_ && event->button()==Qt::LeftButton) {
        appendAnnotationPoint(transform().inverted().map(cursor_));
        annotating_=false;
        return;
    }
    if (draggedDial_) {
        if (event->button()==Qt::LeftButton) {
            moveDial(cursor_);
            draggedDial_.reset();
            updateHover(cursor_);
            update();
        }
        return;
    }
    const auto* pressed=std::exchange(pressed_,nullptr);
    if (pressed && event->button()==Qt::LeftButton && at(cursor_)==pressed) {
        pressed->activate();
        if (changed) changed();
    }
    if (std::exchange(dragging_,false)) {
        setCursor(Qt::OpenHandCursor);
        hovered_=nullptr;
    }
    updateHover(cursor_);
    update();
}

void Board::wheelEvent(QWheelEvent* event)
{
    cursor_=event->position();
    const auto delta=event->angleDelta().y();
    const double steps=delta!=0 ? delta/120. : event->pixelDelta().y()/90.;
    const auto dial=tool_==Tool::Operate?dialAt(cursor_):std::nullopt;
    if (annotating_) {
        event->accept();
        return;
    }
    if (steps!=0 && dial && !event->modifiers().testFlag(Qt::ControlModifier)) {
        updateHover(cursor_);
        adjustDial(*dial,steps*.04);
    } else if (steps!=0) {
        zoomAt(std::pow(1.2,steps),cursor_);
    }
    event->accept();
}

void Board::leaveEvent(QEvent*)
{
    hovered_=nullptr;
    hoveredDial_.reset();
    setToolTip({});
    cursor_={-1000,-1000};
    update();
}
} // namespace c8jh::ui
