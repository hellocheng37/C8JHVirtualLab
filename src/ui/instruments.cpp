#include "ui/instruments.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace c8jh::ui {
MemoryModel::MemoryModel(const Machine& machine,QObject* parent)
    :QAbstractTableModel(parent),machine_(machine),bytes_(static_cast<int>(machine.state().ram.size())) {}
int MemoryModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : bytes_/16; }
int MemoryModel::columnCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : 17; }
QVariant MemoryModel::data(const QModelIndex& cell,int role) const
{
    if(!cell.isValid() || (role!=Qt::DisplayRole && role!=Qt::TextAlignmentRole
       && role!=Qt::BackgroundRole && role!=Qt::FontRole && role!=Qt::ForegroundRole)) return {};
    if(role==Qt::TextAlignmentRole) return static_cast<int>(Qt::AlignCenter);
    if(role==Qt::FontRole) return mono(13);
    const auto& s=machine_.state();
    const auto address=static_cast<uint16_t>(cell.row()*16+cell.column());
    if(cell.column()==16) {
        if(role!=Qt::DisplayRole) return {};
        QString ascii;
        for(int i=0;i<16;++i) {
            const auto byte=s.ram.peek(static_cast<uint16_t>(cell.row()*16+i));
            ascii+=byte.valid()&&byte.value>=32&&byte.value<127 ? QChar(byte.value) : QChar('.');
        }
        return ascii;
    }
    if(role==Qt::BackgroundRole && s.address.q.valid() && s.ramAddress()==address) return QColor("#d8eee7");
    const auto byte=s.ram.peek(address);
    if(role==Qt::ForegroundRole) return QColor(byte.valid()&&byte.value ? "#165e55" : "#667585");
    return role==Qt::DisplayRole ? QVariant(q(byte.hex())) : QVariant{};
}
QVariant MemoryModel::headerData(int section,Qt::Orientation orientation,int role) const
{
    if(role!=Qt::DisplayRole) return {};
    if(orientation==Qt::Vertical) return hx(section*16,4);
    return section==16 ? QString("ASCII") : hx(section,1);
}
void MemoryModel::refresh()
{
    const auto count=static_cast<int>(machine_.state().ram.size());
    if(count!=bytes_) {
        beginResetModel();
        bytes_=count;
        endResetModel();
    } else emit dataChanged(index(0,0),index(rowCount()-1,16));
}

namespace {
constexpr QSizeF pathSize{1000,530};
QTransform pathTransform(QSize size)
{
    const auto scale=std::min(size.width()/pathSize.width(),size.height()/pathSize.height());
    return QTransform().translate((size.width()-pathSize.width()*scale)/2,(size.height()-pathSize.height()*scale)/2).scale(scale,scale);
}
bool drives(const Bus& bus,std::string_view name)
{
    return std::find(bus.sources.begin(),bus.sources.end(),name)!=bus.sources.end();
}
}
DataPath::DataPath(Machine& machine,QWidget* parent):QWidget(parent),machine_(machine)
{
    setMinimumSize(590,330);
    setAccessibleName(QStringLiteral("可交互的数据通路图"));
    setMouseTracking(true);
}
void DataPath::paintEvent(QPaintEvent*)
{
    nodes_.clear();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#dce3e9"),1)); p.setBrush(Qt::white);
    p.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1),11,11);
    p.setTransform(pathTransform(size()));
    const auto& s=machine_.state();
    const bool automatic=s.power && s.mode==Mode::Run && !s.wiring.ja[5];
    const bool joined=s.wiring.ribbon || automatic;
    const auto word=MicroWord::decode(s.instruction);
    const QColor dataInk("#087e73"),addr("#3973a8"),control("#805da7"),idle("#acb8c5"),fault("#bf5030");
    const auto text=[&](QRectF box,const QString& value,QColor color,int pixels,bool bold=false){
        auto f=font(); f.setPixelSize(pixels); f.setBold(bold); p.setFont(f); p.setPen(color);
        p.drawText(box,Qt::AlignLeft|Qt::AlignVCenter,value);
    };
    const auto link=[&](QPolygonF pts,bool on,QColor color,bool dashed=false,bool arrow=true){
        const QColor ink=s.power&&on?color:idle;
        p.setPen(QPen(ink,on?2.7:1.4,dashed?Qt::DashLine:Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.setBrush(Qt::NoBrush); p.drawPolyline(pts);
        if (!arrow) return;
        const auto end=pts.last();
        const auto v=QLineF(pts.at(pts.size()-2),end).unitVector();
        const auto dir=v.p2()-v.p1(), side=QPointF(-dir.y(),dir.x());
        p.setPen(Qt::NoPen); p.setBrush(ink);
        p.drawPolygon(QPolygonF{end,end-dir*8+side*4,end-dir*8-side*4});
    };
    const auto node=[&](QRectF box,Probe key,const QString& name,const QString& value){
        const bool selected=selected_==key;
        p.setPen(QPen(selected?dataInk:QColor("#cfdae2"),selected?2:1));
        p.setBrush(selected?QColor("#eaf7f3"):QColor("#f7f9fb"));
        p.drawRoundedRect(box,7,7);
        text({box.x()+10,box.y()+5,box.width()-14,20},name,QColor("#536779"),13);
        text({box.x()+10,box.y()+25,box.width()-14,23},s.power?value:QStringLiteral("断电"),QColor("#16384c"),17,true);
        nodes_.emplace_back(box,key);
    };
    const auto busInk=[&](const Bus& bus){return bus.contention?fault:dataInk;};
    const auto& ext=s.external;
    const auto& bus=s.bus;
    const bool read=drives(ext,"RAM");
    const bool write=s.power && !s.signal(Switch::CE) && s.signal(Switch::WE);
    const auto ram= s.address.q.valid()?q(s.ram.peek(s.ramAddress()).hex()):"XX";
    const auto alu=[&](bool high){return s.alu?hx((s.alu->value>>(high?8:0))&255):QString("XX");};
    text({24,10,210,24},QStringLiteral("外部数据与存储"),QColor("#536779"),15,true);
    text({286,10,580,24},QStringLiteral("运算器与内部总线"),QColor("#536779"),15,true);
    link({{251,14},{251,385}},false,idle,true,false);

    // Read and write have separate directions on RAM's bidirectional dataInk port.
    link({{69,181},{69,236}},drives(ext,"KD"),busInk(ext));
    link({{166,181},{166,236}},read,busInk(ext));
    link({{195,236},{195,181}},write,busInk(ext));
    link({{122,335},{13,335},{13,91},{181,91},{181,128}},s.address.q.valid(),addr);
    link({{268,236},{268,335},{231,335}},s.signal(Switch::LDAR),dataInk);
    link({{38,236},{224,236}},ext.value.driven,busInk(ext),false,false);
    if (joined) link({{224,236},{280,236}},true,dataInk,true,false);
    link({{280,236},{964,236}},bus.value.driven,busInk(bus),false,false);
    text({32,245,194,24},"EXD   "+q(ext.value.hex()),busInk(ext),15,true);
    text({226,201,98,23},joined?QStringLiteral("已连通"):QStringLiteral("断开"),joined?dataInk:idle,12,true);
    nodes_.emplace_back(QRectF(28,227,194,42),Probe::External);
    nodes_.emplace_back(QRectF(279,227,690,42),Probe::Internal);
    text({590,260,275,22},"BUSD   "+q(bus.value.hex())+
        (bus.contention?QStringLiteral("   争用"):bus.value.driven?QStringLiteral("   有驱动"):QStringLiteral("   高阻")),busInk(bus),14,true);

    link({{342,96},{342,128}},true,dataInk);
    link({{414,96},{414,128}},true,dataInk);
    link({{500,96},{500,128}},s.wide(),dataInk);
    link({{574,96},{574,128}},s.wide(),dataInk);
    link({{377,181},{377,236}},drives(bus,"ALU"),busInk(bus));
    link({{608,154},{648,154}},drives(s.highBus,"ALU-H"),dataInk);
    link({{300,236},{300,59},{309,59}},s.signal(Switch::LDDR1),dataInk);
    link({{453,236},{453,76},{448,76}},s.signal(Switch::LDDR2),dataInk);
    link({{459,236},{459,59},{465,59}},s.wide()&&s.signal(Switch::LDDR3),dataInk);
    link({{617,236},{617,76},{608,76}},s.wide()&&s.signal(Switch::LDDR4),dataInk);
    link({{841,181},{841,236}},drives(bus,"PC"),busInk(bus));
    link({{937,181},{937,236}},drives(bus,"74LS299"),busInk(bus));
    link({{954,236},{954,181}},s.signal(Switch::S0)&&s.signal(Switch::S1),dataInk);
    link({{868,236},{868,181}},automatic && word.a==5 && s.signal(Switch::LDPC),dataInk);
    link({{375,236},{375,308}},automatic && word.a==1,dataInk);
    link({{403,308},{403,236}},drives(bus,"R0–R2"),busInk(bus));
    link({{542,236},{542,308}},automatic && word.a==4,dataInk);
    link({{718,236},{718,308}},s.signal(Switch::LoadLed),dataInk);

    node({22,128,92,53},Probe::Input,"KD · 输入",hx(s.kd));
    node({122,128,109,53},Probe::Ram,"6264 · RAM",ram);
    node({122,308,109,53},Probe::Address,"地址 AR",s.address.q.valid()?hx(s.ramAddress(),4):"XXXX");
    node({309,43,65,53},Probe::Dr1,"DR1",q(s.dr[0].q.hex()));
    node({381,43,67,53},Probe::Dr2,"DR2",q(s.dr[1].q.hex()));
    node({465,43,69,53},Probe::Dr3,"DR3",q(s.dr[2].q.hex()));
    node({541,43,67,53},Probe::Dr4,"DR4",q(s.dr[3].q.hex()));
    node({309,128,139,53},Probe::Alu,"74LS181 · 低位",alu(false));
    node({465,128,143,53},Probe::HighAlu,"74LS181 · 高位",s.wide()?alu(true):QStringLiteral("8 位模式"));
    node({648,128,124,53},Probe::HighBus,"扩展 KBUS",q(s.highBus.value.hex()));
    node({794,128,88,53},Probe::Pc,"PC",q(s.pc().hex()));
    node({893,128,88,53},Probe::Shift,"74LS299",q(s.shift.q.hex()));
    node({300,308,157,53},Probe::Registers,"R0  /  R1  /  R2",q(s.r[0].q.hex())+" / "+q(s.r[1].q.hex())+" / "+q(s.r[2].q.hex()));
    node({484,308,118,53},Probe::Ir,"指令 IR",q(s.ir.q.hex()));
    node({641,308,148,53},Probe::Output,"输出锁存器",q(s.output.q.hex()));
    const auto flags=QString("CY %1   ZI %2").arg(s.carry.q==Level::X?"X":s.carry.q==Level::High?"1":"0",s.zero.q==Level::X?"X":s.zero.q==Level::High?"1":"0");
    node({814,308,160,53},Probe::Flags,"状态标志",flags);

    text({24,395,180,23},QStringLiteral("微程序控制"),QColor("#536779"),15,true);
    link({{542,361},{542,380},{190,380},{190,428}},automatic&&(word.c==1||word.c==2),control,true);
    link({{894,361},{894,389},{210,389},{210,428}},automatic&&word.c==3,control,true);
    link({{250,455},{306,455}},automatic,addr);
    link({{480,455},{533,455}},automatic,control,true);
    link({{838,455},{725,455}},automatic && s.phase==Clock::T2 && s.rising,control,true);
    node({76,428,174,53},Probe::MicroAddress,"微地址 · 当前 / 下一",hx(s.microAddress)+"  /  "+hx(s.nextAddress));
    node({306,428,174,53},Probe::Rom,"2816 × 3 · 控存",hx(s.rom(s.microAddress),6));
    node({533,428,192,53},Probe::MicroWord,"微命令寄存器",hx(s.instruction,6));
    node({838,428,136,53},Probe::Timing,"时序",q(clockName(s.phase)));
    text({24,493,222,26},QStringLiteral("实线  数据"),dataInk,13,true);
    text({246,493,222,26},QStringLiteral("蓝线  地址"),addr,13,true);
    text({468,493,222,26},QStringLiteral("紫色虚线  控制"),control,13,true);
    text({738,493,236,26},QStringLiteral("灰线  当前未使能"),QColor("#657889"),13,true);
}
void DataPath::selectProbe(Probe key)
{
    selected_=key;
    if (selection) selection(key);
    update();
}
void DataPath::mouseMoveEvent(QMouseEvent* event)
{
    const auto pos=pathTransform(size()).inverted().map(event->position());
    const bool hit=std::any_of(nodes_.begin(),nodes_.end(),[&](const auto& n){return n.first.contains(pos);});
    setCursor(hit?Qt::PointingHandCursor:Qt::ArrowCursor);
}
void DataPath::mousePressEvent(QMouseEvent* event)
{
    if (event->button()!=Qt::LeftButton) return;
    const auto point=pathTransform(size()).inverted().map(event->position());
    for(const auto& [box,key]:nodes_) {
        if(!box.contains(point)) continue;
        selectProbe(key);
        return;
    }
}
namespace {
struct Lane { QString name; Clock clock; std::optional<Switch> control; };
const std::array<Lane,21> lanes{{
    {"SP",Clock::SP,{}},{"TS1",Clock::TS1,{}},{"TS2",Clock::TS2,{}},{"TS3",Clock::TS3,{}},
    {"TS4",Clock::TS4,{}},{"T1",Clock::T1,{}},{"T2",Clock::T2,{}},{"T3",Clock::T3,{}},{"T4",Clock::T4,{}},
    {"CY",Clock::None,{}},{"ZI",Clock::None,{}},{"CN",Clock::None,Switch::CN},
    {"AR",Clock::None,Switch::AR},{"ALUB",Clock::None,Switch::ALUB},{"SWB",Clock::None,Switch::SWB},
    {"LDDR1",Clock::None,Switch::LDDR1},{"LDDR2",Clock::None,Switch::LDDR2},
    {"LDDR3",Clock::None,Switch::LDDR3},{"LDDR4",Clock::None,Switch::LDDR4},
    {"BUSD",Clock::None,{}},{"ADDR",Clock::None,{}}
}};
constexpr int nameWidth=94;
}
Waveform::Waveform(Machine& machine,QWidget* parent):QWidget(parent),machine_(machine)
{
    setMinimumSize(550,620);
    setCursor(Qt::CrossCursor);
}
void Waveform::setSpan(int count) { span_=std::clamp(count,12,480); update(); }
void Waveform::setOffset(int offset) { offset_=std::max(0,offset); update(); }
void Waveform::follow(bool on) { fixedEnd_=on?-1:static_cast<int>(machine_.history().size()); update(); }
int Waveform::end() const
{
    const int latest=static_cast<int>(machine_.history().size());
    return std::clamp((fixedEnd_<0?latest:std::min(fixedEnd_,latest))-offset_,1,latest);
}
int Waveform::start() const { return std::max(0,end()-span_); }
void Waveform::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(),QColor("#132530"));
    p.fillRect(0,0,nameWidth,height(),QColor("#1a3342"));
    const int first=start(), last=end(), count=last-first;
    const double dx=static_cast<double>(width()-nameWidth-16)/std::max(count,span_);
    const double rowHeight=(height()-42.0)/lanes.size();
    const auto& history=machine_.history();
    p.setFont(mono(12));
    for(int i=0;i<count;++i) {
        const double x=nameWidth+i*dx;
        if(i%std::max(1,static_cast<int>(std::ceil(45/dx)))!=0) continue;
        p.setPen(QColor("#2f4859")); p.drawLine(QPointF(x,29),QPointF(x,height()-4));
        p.setPen(QColor("#a1b6c2")); p.drawText(QRectF(x+3,5,48,20),Qt::AlignVCenter,QString::number(history[first+i].tick));
    }
    for(int row=0;row<static_cast<int>(lanes.size());++row) {
        const double y=34+row*rowHeight;
        p.setPen(QColor("#2e4858")); p.drawLine(QPointF(0,y+rowHeight),QPointF(width(),y+rowHeight));
        p.setPen(QColor("#b8d4dc")); p.drawText(QRectF(16,y,nameWidth-20,rowHeight),Qt::AlignVCenter,lanes[row].name);
        QPainterPath wave;
        for(int i=0;i<count;++i) {
            const auto& sample=history[first+i];
            const double x=nameWidth+i*dx;
            if(row>=19) {
                const auto byte=row==19?sample.bus:sample.address;
                p.setPen(QPen(byte.valid()?QColor("#63d6b6"):QColor("#ba8b63"),1.1));
                p.drawLine(QPointF(x,y+7),QPointF(x+dx,y+7));
                p.drawLine(QPointF(x,y+rowHeight-6),QPointF(x+dx,y+rowHeight-6));
                if(dx>25) p.drawText(QRectF(x,y,dx,rowHeight),Qt::AlignCenter,q(byte.hex()));
                continue;
            }
            const auto& lane=lanes[row];
            Level current=level(sample.phase==lane.clock&&sample.rising);
            if(row==9) current=sample.cy;
            if(row==10) current=sample.zi;
            if(lane.control) current=level(sample.controls[static_cast<std::size_t>(*lane.control)]);
            const double signalY=y+(current==Level::High?6:current==Level::Low?rowHeight-6:rowHeight*.5);
            if(i==0) wave.moveTo(x,signalY);
            else wave.lineTo(x,signalY);
            wave.lineTo(x+dx,signalY);
        }
        p.setPen(QPen(row<9?QColor("#76d7c7"):QColor("#e4ba78"),1.6));
        p.drawPath(wave);
    }
    const int marker=static_cast<int>(machine_.cursor())-first;
    if(marker>=0&&marker<count) {
        const double x=nameWidth+marker*dx;
        p.setPen(QPen(QColor("#f1ca8e"),1.4));
        p.drawLine(QPointF(x,26),QPointF(x,height()-4));
    }
}
void Waveform::wheelEvent(QWheelEvent* event)
{
    const int direction=event->angleDelta().y()>0?1:-1;
    if(event->modifiers().testFlag(Qt::ControlModifier)) setSpan(span_-direction*12);
    else {
        setOffset(std::clamp(offset_+direction*static_cast<int>(span_*.25),0,
                             static_cast<int>(machine_.history().size())-1));
        if(offsetChanged) offsetChanged(offset_);
    }
    event->accept();
}
void Waveform::mousePressEvent(QMouseEvent* event)
{
    const auto dx=static_cast<double>(width()-nameWidth-16)/span_;
    const auto which=start()+static_cast<int>((event->position().x()-nameWidth)/dx);
    if(event->position().x()>=nameWidth && which<end() && selected) selected(which);
}

}
