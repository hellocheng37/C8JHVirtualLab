#include "ui/workbench.hpp"
#include "ui/help_window.hpp"
#include "ui/toolbar_ui.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDialog>
#include <QScreen>
#include <QUrl>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QRegularExpressionValidator>
#include <QSaveFile>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyleFactory>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTextStream>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace c8jh::ui {
namespace {
using S = Switch;
constexpr std::array navCaptions{"硬件面板","实验中心","数据通路","微码编辑器","存储器","逻辑分析仪","调试器"};
constexpr std::array navHints{
    "拨码、接线、查看芯片和总线灯。滚轮缩放，拖动旋钮可调节。",
    "按指导书逐步接线、操作并核对实验读数。",
    "点击部件，沿数据总线和地址总线查看实时信号。",
    "编辑 24 位微指令。F6 微指令单步，F7 机器指令单步。",
    "选择单元格查看字节，或按地址读写 6264 SRAM。",
    "点击波形回看信号。滚轮平移，Ctrl + 滚轮缩放。",
    "逐条回看微指令、时钟边沿和总线事件。"
};
constexpr std::array<std::string_view,8> registerNames{"DR1","DR2","DR3","DR4","AR","IR","PC","µADDR"};

QLabel* label(const QString& value,const char* id=nullptr,QWidget* parent=nullptr)
{
    auto* l=new QLabel(value,parent);
    if(id) l->setObjectName(id);
    return l;
}
QLabel* wrapped(const QString& value,const char* id=nullptr)
{
    auto* l=label(value,id);
    l->setWordWrap(true);
    return l;
}
QPushButton* button(const QString& title,const char* className=nullptr)
{
    auto* b=new QPushButton(title);
    if(className) b->setObjectName(className);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
QFrame* card(const char* name="card")
{
    auto* frame=new QFrame;
    frame->setObjectName(name);
    return frame;
}
QVBoxLayout* column(QWidget* owner,int padding=16,int gap=10)
{
    auto* layout=new QVBoxLayout(owner);
    layout->setContentsMargins(padding,padding,padding,padding);
    layout->setSpacing(gap);
    return layout;
}
QHBoxLayout* row(QWidget* owner=nullptr,int padding=0,int gap=8)
{
    auto* layout=owner?new QHBoxLayout(owner):new QHBoxLayout;
    layout->setContentsMargins(padding,padding,padding,padding);
    layout->setSpacing(gap);
    return layout;
}

// Keep both selectors and all four actions on one row at the minimum window width.
class GuideToolbar final : public QFrame {
public:
    GuideToolbar()
    {
        setObjectName("card");
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QFrame::resizeEvent(event);
        const bool showCaptions=width()>=1080;
        for (auto* caption:findChildren<QLabel*>(QString(),Qt::FindDirectChildrenOnly))
            caption->setVisible(showCaptions);
    }
};

QFrame* line()
{
    auto* divider=new QFrame;
    divider->setObjectName("line");
    divider->setFixedHeight(1);
    return divider;
}
QLineEdit* input(const QString& value,const QString& pattern,int width=0)
{
    auto* edit=new QLineEdit(value);
    edit->setValidator(new QRegularExpressionValidator(QRegularExpression(pattern),edit));
    edit->setFont(mono(14,true));
    if(width) edit->setFixedWidth(width);
    return edit;
}
QPlainTextEdit* logBox(int minimum=85)
{
    auto* edit=new QPlainTextEdit;
    edit->setObjectName("log");
    edit->setReadOnly(true);
    edit->setMinimumHeight(minimum);
    edit->setMaximumBlockCount(768);
    return edit;
}
void updateLog(QPlainTextEdit* edit,const QString& content)
{
    if(edit->toPlainText()==content) return;
    edit->setPlainText(content);
    edit->moveCursor(QTextCursor::End);
}
QComboBox* combo(const QStringList& choices={})
{
    auto* cb=new QComboBox;
    auto* view=cb->view();
    cb->setItemDelegate(new QStyledItemDelegate(view));
    auto colors=cb->palette();
    colors.setColor(QPalette::Window,Qt::white);
    colors.setColor(QPalette::Button,Qt::white);
    colors.setColor(QPalette::Base,Qt::white);
    colors.setColor(QPalette::Text,QColor("#161b22"));
    colors.setColor(QPalette::Highlight,QColor("#e2eefb"));
    colors.setColor(QPalette::HighlightedText,QColor("#161b22"));
    cb->setPalette(colors);
    view->setPalette(colors);
    cb->addItems(choices);
    return cb;
}
QString pad(QString value,int size, QChar ch='0') { return value.rightJustified(size,ch); }
QString bits(uint32_t v,int width) { return pad(QString::number(v,2),width); }
QString levelName(Level l) { return QString("01ZX").mid(static_cast<int>(l),1); }
QString drivers(const State& s)
{
    QStringList names;
    for(const auto name:s.bus.sources) names.append(q(name));
    return names.isEmpty()?QStringLiteral("高阻 · 无活动驱动"):names.join(" + ");
}
QIcon navIcon(int kind,QColor c)
{
    QPixmap buf(32,32);
    buf.fill(Qt::transparent);
    QPainter p(&buf);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(1.45,1.45);
    p.setPen(QPen(c,1.35,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    switch(kind) {
    case 0:
        p.drawRoundedRect(QRectF(5,5,12,12),2,2);
        p.drawRoundedRect(QRectF(8,8,6,6),1,1);
        for(int x=7;x<=15;x+=4) {p.drawLine(x,2,x,5);p.drawLine(x,17,x,20);p.drawLine(2,x,5,x);p.drawLine(17,x,20,x);}
        break;
    case 1:
        p.drawPolyline(QPolygonF{{8,3},{14,3},{14,8},{18,16},{18,19},{4,19},{4,16},{8,8},{8,3}});
        p.drawLine(6,13,16,13);p.drawLine(10,16,11,16);break;
    case 2:
        p.drawRoundedRect(QRectF(7,2,8,6),1,1);p.drawRoundedRect(QRectF(2,14,7,6),1,1);
        p.drawRoundedRect(QRectF(13,14,7,6),1,1);p.drawPolyline(QPolygonF{{5,14},{5,11},{17,11},{17,14}});
        p.drawLine(11,8,11,11);break;
    case 3:
        p.drawRoundedRect(QRectF(4,2,14,18),2,2);p.drawPolyline(QPolygonF{{9,8},{7,11},{9,14}});
        p.drawPolyline(QPolygonF{{13,8},{15,11},{13,14}});break;
    case 4:
        p.drawEllipse(QRectF(4,3,14,6));p.drawLine(4,6,4,17);p.drawLine(18,6,18,17);
        p.drawArc(QRectF(4,8,14,6),180*16,180*16);p.drawArc(QRectF(4,14,14,6),180*16,180*16);break;
    case 5:
        p.drawRoundedRect(QRectF(2,3,18,16),2,2);
        p.drawPolyline(QPolygonF{{4,13},{7,13},{7,8},{11,8},{11,14},{15,14},{15,10},{18,10}});break;
    case 6:
        p.drawEllipse(QRectF(4,3,11,11));p.drawLine(13,13,19,19);p.drawLine(7,8,12,8);p.drawLine(9,6,9,11);break;
    case 7: case 8:
        p.drawRoundedRect(QRectF(3,4,16,14),2,2);
        p.drawLine(kind==7?8:14,4,kind==7?8:14,18);
        break;
    case 9:
        p.drawArc(QRectF(4,5,14,14),122*16,296*16);
        p.drawLine(11,2,11,10);
        break;
    }
    return QIcon(buf);
}

const char* modeText(Mode mode)
{
    constexpr std::array names{"手动模式","EEPROM 写入","EEPROM 读出","微程序运行"};
    return names[static_cast<int>(mode)];
}
void keepDialogLocal(QWidget* owner,const QString& title,const QString& detail)
{
    QMessageBox::information(owner,title,detail);
}
}
void setAppearance()
{
    qApp->setStyle(QStyleFactory::create("Fusion"));
    QFont font("Microsoft YaHei UI");
    font.setPixelSize(13);
    qApp->setFont(font);
    qApp->setStyleSheet(QString::fromUtf8(R"QSS(
        QWidget { color:#20313f; }
        QMainWindow, QWidget#workArea { background:#edf1f4; }
        QWidget#sidebar { background:#151f2a; }
        QFrame#sideRule { background:#2a3945; }
        QLabel#sideModel { color:#d7e6e9; font-size:13px; font-weight:700; }
        QLabel#sideDetail { color:#95aab7; font-size:11px; }
        QPushButton {
            background:#fff; border:1px solid #d7e0e7; border-radius:6px;
            min-height:31px; padding:2px 11px; color:#263b4a; font-weight:600;
        }
        QPushButton:hover { border-color:#77a9ac; background:#f1f8f7; }
        QPushButton:pressed { background:#dfebe9; }
        QPushButton:disabled { color:#75838e; background:#edf1f3; border-color:#dce3e7; }
        QPushButton:focus { border:1px solid #369d90; }
        QPushButton#primary { background:#256a62; border-color:#256a62; color:#fff; }
        QPushButton#primary:hover { background:#317d73; }
        QPushButton#resetMachine { color:#fff; background:#b92e38; border-color:#a62731; }
        QPushButton#resetMachine:hover { background:#a62530; }
        QPushButton#resetMachine:pressed { background:#88202a; }
        QPushButton#resetMachine:focus { border:2px solid #631622; }
        QPushButton:checked { background:#e0efeb; border-color:#9dc7bf; }
        QPushButton#primary:disabled { background:#a8b9b6; border-color:#a8b9b6; }
        QPushButton#nav {
            border:1px solid transparent; background:transparent; color:#b3c2cd; text-align:left;
            padding:4px 11px; min-height:34px; border-radius:7px; font-weight:500;
        }
        QPushButton#nav:hover { background:#223341; color:#eaf4f3; }
        QPushButton#nav:checked { background:#284453; color:#d8fbef; border:1px solid #385969; font-weight:700; }
        QPushButton#sideLink { color:#aeccd4; background:#202f3b; border:1px solid #2d424e; text-align:left; font-weight:400; }
        QPushButton#sideLink:hover { background:#2b4251; color:white; }
        QPushButton#compact { min-height:26px; padding:1px 9px; font-weight:500; }
        QFrame#topbar { background:#f8fafb; border-bottom:1px solid #dce4e9; }
        QLabel#subtitle, QLabel#muted { color:#536a7a; }
        QPushButton#power, QPushButton#resetMachine { min-height:0; padding:0; border-radius:8px; }
        QPushButton#power { background:#f0f3f5; border-color:#d6e1e5; }
        QPushButton#power:checked { background:#e4f0ec; border-color:#c3e0d3; }
        QPushButton#power:hover { background:#d2e9de; border-color:#95c5ac; }
        QLabel#footer { color:#657885; font-size:11px; }
        QLabel#notice { color:#315666; font-size:12px; }
        QFrame#card { background:#fff; border:1px solid #dbe4ea; border-radius:9px; }
        QFrame#boardFrame { background:#e1e8ed; border:1px solid #d4dfe6; border-radius:8px; }
        QFrame#panelSidebar { background:#eef2f6; border:1px solid #d8e1e8; border-radius:9px; }
        QPushButton#navToggle, QPushButton#panelSidebarToggle { color:#355774; min-height:0; padding:0; }
        QPushButton#navToggle:checked, QPushButton#panelSidebarToggle:checked { background:#e7eff7; border-color:#c9d9e7; }
        QPushButton#navToggle:hover, QPushButton#panelSidebarToggle:hover { background:#dbe9f6; border-color:#92afc7; }
        QFrame#line { background:#e8edf0; }
        QLabel#section { font-size:15px; font-weight:700; color:#1b3342; }
        QLabel#sectionBig { font-size:22px; font-weight:700; color:#183242; }
        QFrame#scopeCard { background:#192f3e; border:1px solid #263f50; border-radius:8px; }
        QLabel#scopeLabel { color:#a5c5cf; font-size:11px; font-weight:700; }
        QLabel#scopeValue { color:#a3f0d4; }
        QLabel#scopeUnit { color:#9ec7c8; font-size:12px; }
        QLabel#scopeBinary { color:#bfdbdc; }
        QLabel#scopeStatus { color:#d6e9e7; }
        QLabel#badge { background:#e6f1ef; color:#2f6d63; border-radius:5px; padding:6px 9px; font-weight:600; }
        QLabel#diagram { background:#e9f2f2; border:1px solid #d1e5e4; border-radius:6px; color:#275660; padding:12px; }
        QLabel#guideResult { font-size:13px; font-weight:600; color:#204b54; }
        QLabel#guideAction { font-size:17px; font-weight:700; color:#15334a; }
        QLabel#guideReadings { background:#eaf3f3; color:#194d51; border-radius:7px; padding:9px 10px; }
        QLabel#guideNext { background:#eef4f9; color:#264961; border-radius:7px; padding:8px; }
        QProgressBar#guideProgress { background:#e7edef; border:0; border-radius:3px; }
        QProgressBar#guideProgress::chunk { background:#288278; border-radius:3px; }
        QListWidget#guideHistory { background:transparent; border:0; outline:0; }
        QListWidget#guideHistory::item { padding:5px 2px; border:0; color:#506477; }
        QListWidget#guideHistory::item:selected { background:#e5f2ee; color:#1d6257; border-radius:5px; }
        QLineEdit, QComboBox, QSpinBox { background:#fff; border:1px solid #cedce4; border-radius:5px; padding:5px 8px; min-height:24px; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border-color:#4e9d93; }
        QComboBox { color:#161b22; padding-right:23px; }
        QComboBox::drop-down { border:0; width:22px; }
        QComboBox QAbstractItemView {
            background:#fff; color:#161b22; border:1px solid #c6d3e0;
            selection-background-color:#e2eefb; selection-color:#161b22; outline:0;
        }
        QComboBox QAbstractItemView::item { min-height:26px; padding:2px 8px; }
        QComboBox QAbstractItemView::item:selected, QComboBox QAbstractItemView::item:hover {
            background:#e2eefb; color:#161b22;
        }
        QListWidget, QTableView, QPlainTextEdit { background:#fff; border:1px solid #dbe4ea; border-radius:6px; alternate-background-color:#f5f8fa; }
        QTableCornerButton::section { background:#e9f0f3; border:0; border-bottom:1px solid #dce7e9; }
        QTableView { gridline-color:#e5edf1; selection-background-color:#dcefeb; selection-color:#133b43; }
        QHeaderView::section { background:#e9f0f3; color:#40596b; border:0; border-bottom:1px solid #dce7e9; padding:6px; font-weight:600; }
        QListWidget::item { padding:7px 10px; border-bottom:1px solid #eef2f5; }
        QListWidget::item:selected { background:#dcedea; color:#143f3a; }
        QPlainTextEdit#log { background:#f3f7f9; padding:6px; color:#415664; }
        QWidget#sidebar { background:#eef1f5; border-right:1px solid #d5dbe3; }
        QLabel#sideModel { color:#202b3a; }
        QLabel#sideDetail { color:#566679; }
        QPushButton#nav { color:#364457; }
        QPushButton#nav:hover,QPushButton#sideLink:hover { background:#e0e7ed; color:#203448; }
        QPushButton#nav:checked { background:#d7e7f5; color:#184b78; border:1px solid transparent; }
        QPushButton#sideLink { color:#3d566d; background:#e6ebf0; border:0; }
        QFrame#sideRule { background:#d8dfe6; }
        QWidget#workArea { background:#f6f7f9; }
        QFrame#card { border-color:#dee3e9; border-radius:10px; }
        QDialog#chipDialog { background:#fafbfc; }
        QDialog#guideNotes { background:#fff; }
        QDialog#guideNotes QLabel { color:#253949; font-size:14px; }
        QDialog#guideNotes QLabel#section { color:#112d41; font-size:16px; font-weight:700; }
        QDialog#guideNotes QLabel#diagram { background:#eaf4f2; color:#164d49; border:1px solid #cfe4df; padding:10px; }
        QDialog#guideNotes QLabel#stepHeading { color:#20665d; font-weight:700; }
        QLabel#chipSymbol { background:#e0f1ec; border-radius:10px; }
        QLabel#chipTitle { font-size:23px; color:#152e40; font-weight:700; }
        QLabel#chipData { font-size:15px; padding:7px; background:#eaf2f7; color:#174c70; border-radius:7px; }
        QLabel#chipExplanation { font-size:14px; color:#374c5b; }
        QLabel#scopeHeading { color:#e0eeef; font-size:14px; font-weight:600; }
        QPushButton#disclosure { min-height:23px; padding:0 4px; color:#2c675e; background:transparent; border:none; }
        QPushButton#disclosure:hover { background:#e9f3f0; }
        QToolTip { background:#fff; color:#171717; border:1px solid #dbe2e9; padding:3px 5px; }
        QDialog#helpWindow { background:#f6f7f9; }
        QWidget#helpSidebar { background:#eef1f5; border-right:1px solid #d5dbe3; }
        QTreeWidget#helpLibrary { color:#243747; background:#fff; border:1px solid #dbe4ea; border-radius:7px; outline:0; }
        QTreeWidget#helpLibrary::item { padding:5px 2px; }
        QTreeWidget#helpLibrary::item:hover { background:#edf4fa; }
        QTreeWidget#helpLibrary::item:selected { background:#d7e7f5; color:#184b78; }
        QTextBrowser#helpGuide { background:#fff; border:1px solid #dbe4ea; border-radius:7px; }
        QScrollArea#helpPdfViewport { background:#e7edf2; border:1px solid #dbe4ea; border-radius:7px; padding:8px; }
        QLabel#helpPdfPage { background:#fff; }
        QPushButton#helpPdfTool { min-height:0; padding:0; }
        QMenu#helpJumpMenu { background:#fff; border:1px solid #d7e0e7; border-radius:7px; }
        QFrame#hoverHint { background:#fff; border:1px solid #dbe2e9; border-radius:9px; }
        QFrame#hoverHint QLabel { background:transparent; color:#171717; font-size:12px; }
        QFrame#hoverHint QLabel#hoverHintTitle { font-weight:700; }
        QPushButton#boardTool { min-height:0; padding:0; background:transparent; border-color:transparent; }
        QPushButton#boardTool:hover { background:#edf4fa; border-color:#ccdeec; }
        QPushButton#boardTool:checked { background:#dfeaf7; border-color:#b7ccdf; }
        QPushButton#boardTool:focus { border-color:#7699b4; }
        QPushButton#boardTool:disabled { background:transparent; border-color:transparent; }
        QScrollBar:vertical { background:#edf2f3; border:0; width:10px; }
        QScrollBar::handle:vertical { background:#b4c4cc; min-height:18px; border-radius:4px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
    )QSS"));
}

Workbench::Workbench()
{
    setWindowTitle("C8JH Virtual Lab  ·  DVCC-C8JH");
    setWindowIcon(navIcon(0,QColor("#64cbb3")));
    resize(1500,930);
    setMinimumSize(1160,720);
    connect(&timer_,&QTimer::timeout,this,[this]{
        const auto& state=machine_.state();
        if (!state.power || !state.switchValue(S::RunEnable) || !state.switchValue(S::Continuous))
            timer_.stop();
        else if (state.mode==Mode::Manual)
            machine_.start();
        else if (state.mode!=Mode::Run || !machine_.microStep())
            timer_.stop();
        refresh();
    });
    timer_.setInterval(180);
    connect(&demoTimer_,&QTimer::timeout,this,&Workbench::applyStep);
    pressTimer_.setSingleShot(true);
    pressTimer_.setInterval(380);
    connect(&pressTimer_,&QTimer::timeout,this,&Workbench::updateFocus);
    auto* step=new QShortcut(QKeySequence(Qt::Key_F6),this);
    connect(step,&QShortcut::activated,this,[this]{runStep(false);});
    auto* instruction=new QShortcut(QKeySequence(Qt::Key_F7),this);
    connect(instruction,&QShortcut::activated,this,[this]{runStep(true);});
    buildSession();
}

void Workbench::resetSession()
{
    timer_.stop();
    demoTimer_.stop();
    pressTimer_.stop();
    if (chipDialog_) {
        chipDialog_->close();
        chipDialog_->deleteLater();
        chipDialog_=nullptr;
    }
    if (helpWindow_) {
        helpWindow_->close();
        helpWindow_->deleteLater();
        helpWindow_=nullptr;
    }
    selectedChip_.reset();
    pathProbe_.reset();
    programLabel_.clear();
    const int experiment=page_==1?selectedExperiment_:0;
    const int variant=page_==1?variants_->currentIndex():0;
    // Defer deletion until the reset button has finished dispatching its click.
    auto* previous=takeCentralWidget();
    previous->hide();
    previous->deleteLater();
    machine_=Machine{};
    buildSession(experiment,variant);
    for (const auto* name:{"navToggle","panelSidebarToggle"}) {
        const auto* oldToggle=previous->findChild<QPushButton*>(name);
        centralWidget()->findChild<QPushButton*>(name)->setChecked(oldToggle->isChecked());
    }
}

void Workbench::buildSession(int experiment,int variant)
{
    auto* root=new QWidget;
    setCentralWidget(root);
    auto* shell=row(root,0,0);
    auto* hint=new HoverHint(root);

    auto* sidebar=new QWidget;
    sidebar->setObjectName("sidebar");
    shell->addWidget(sidebar);
    auto* sidebarLayout=column(sidebar,0,0);
    auto* navHeader=row(nullptr,0,0);
    navHeader->setContentsMargins(13,7,0,0);
    auto* navToggle=button({},"navToggle");
    navToggle->setIcon(navIcon(7,QColor("#355774")));
    navToggle->setIconSize(QSize(20,20));
    navToggle->setFixedSize(32,30);
    navToggle->setCheckable(true);
    navToggle->installEventFilter(hint);
    navHeader->addWidget(navToggle);
    navHeader->addStretch();
    sidebarLayout->addLayout(navHeader);
    auto* navBody=new QWidget;
    auto* side=column(navBody,15,7);
    sidebarLayout->addWidget(navBody,1);
    for(int i=0;i<static_cast<int>(navigation_.size());++i) {
        auto* b=button(q(navCaptions[i]),"nav");
        b->setIcon(navIcon(i,QColor("#52718a")));
        b->setIconSize(QSize(19,19));
        b->setAccessibleName(q(navCaptions[i]));
        b->setAccessibleDescription(q(navHints[i]));
        b->installEventFilter(hint);
        b->setCheckable(true);
        navigation_[i]=b;
        connect(b,&QPushButton::clicked,this,[this,i]{changePage(i);});
        side->addWidget(b);
    }
    side->addStretch();
    auto* divider=line(); divider->setObjectName("sideRule"); side->addWidget(divider);
    side->addSpacing(7);
    auto* model=label("DVCC-C8JH","sideModel");
    auto* detail=label(QStringLiteral("8 / 16 位  ·  74LS TTL"),"sideDetail");
    side->addWidget(model);
    side->addWidget(detail);
    auto* guideButton=button({},"sideLink");
    guideButton->setIcon(navIcon(3,QColor("#52718a")));
    guideButton->setAccessibleName(QStringLiteral("帮助"));
    guideButton->setAccessibleDescription(QStringLiteral("查看离线器件手册和实验箱操作知识册。"));
    guideButton->installEventFilter(hint);
    side->addWidget(guideButton);
    connect(guideButton,&QPushButton::clicked,this,&Workbench::openHelp);
    connect(navToggle,&QPushButton::toggled,sidebar,[this,sidebar,side,navToggle,model,detail,guideButton](bool expanded){
        sidebar->setFixedWidth(expanded?176:58);
        side->setContentsMargins(expanded?14:8,13,expanded?14:8,16);
        model->setVisible(expanded);
        detail->setVisible(expanded);
        for (std::size_t i=0;i<navigation_.size();++i)
            navigation_[i]->setText(expanded?q(navCaptions[i]):QString{});
        guideButton->setText(expanded?QStringLiteral("  帮助"):QString{});
        navToggle->setAccessibleName(expanded?QStringLiteral("收起导航栏"):QStringLiteral("展开导航栏"));
    });
    navToggle->setChecked(true);

    auto* work=new QWidget;
    work->setObjectName("workArea");
    shell->addWidget(work,1);
    auto* right=column(work,0,0);
    machineBar_=card("topbar");
    machineBar_->setFixedHeight(44);
    auto* topRow=row(machineBar_,22,9);
    topRow->setContentsMargins(15,5,23,5);
    topRow->addStretch();
    power_=button({},"power");
    power_->setIcon(navIcon(9,QColor("#246657")));
    power_->setIconSize(QSize(19,19));
    power_->setFixedSize(34,32);
    power_->setCheckable(true);
    power_->setProperty("hintBelow",true);
    power_->installEventFilter(hint);
    topRow->addWidget(power_);
    connect(power_,&QPushButton::clicked,this,[this]{dispatch(PanelAction::Power);});
    auto* restart=button({},"resetMachine");
    restart->setIcon(toolIcon(ToolIcon::Reset,Qt::white));
    restart->setIconSize(QSize(19,19));
    restart->setFixedSize(34,32);
    restart->setAccessibleName(QStringLiteral("重置实验机"));
    restart->setAccessibleDescription(QStringLiteral("恢复开机状态，清除实验内容和标注。"));
    restart->setProperty("hintBelow",true);
    restart->installEventFilter(hint);
    topRow->addWidget(restart);
    connect(restart,&QPushButton::clicked,this,&Workbench::resetSession);
    right->addWidget(machineBar_);
    auto* body=new QWidget;
    auto* bodyLayout=column(body,22,9);
    bodyLayout->setContentsMargins(23,14,23,6);
    stack_=new QStackedWidget;
    stack_->addWidget(makeBoard(hint));
    stack_->addWidget(makeGuides());
    stack_->addWidget(makeDataPath());
    stack_->addWidget(makeRom());
    stack_->addWidget(makeRam());
    stack_->addWidget(makeAnalyzer());
    stack_->addWidget(makeDebugger());
    bodyLayout->addWidget(stack_,1);
    auto* foot=row(nullptr,0,10);
    notice_=label({},"notice");
    footer_=label({},"footer");
    foot->addWidget(notice_,1);
    foot->addWidget(footer_);
    bodyLayout->addLayout(foot);
    right->addWidget(body,1);
    selectExperiment(experiment);
    variants_->setCurrentIndex(variant);
    changePage(page_);
}
namespace {
QString observationPrompt(Probe probe)
{
    switch (probe) {
    case Probe::Dr1: case Probe::Dr2: case Probe::Dr3: case Probe::Dr4:
        return QStringLiteral("先改变总线输入，比较 D 和 Q。再使能装载并发出 T4 脉冲，观察 Q 在哪个时刻改变。");
    case Probe::Alu: case Probe::HighAlu: case Probe::Flags:
        return QStringLiteral("在运算实验中记下两个操作数，先预测结果，再比较组合输出与 T4 之后的标志位。");
    case Probe::Input: case Probe::External: case Probe::Internal: case Probe::HighBus:
        return QStringLiteral("观察驱动器和总线读数。手动模式下改变输出使能或拔下排线，比较哪一侧出现高阻 Z。");
    case Probe::Ram: case Probe::Address:
        return QStringLiteral("运行存储器实验，跟踪地址 44H。比较写入 66H 前后的单元值，再切换到读出，核对总线读数。");
    case Probe::Shift:
        return QStringLiteral("在移位实验中先预测哪一位会移出，再发一次 T4，对照前后两次的 Q。");
    case Probe::Pc: case Probe::Ir: case Probe::Registers: case Probe::R0: case Probe::R1: case Probe::R2:
        return QStringLiteral("加载教学程序并微指令单步，观察取指时 PC 与 IR 的先后变化，以及哪一次写入通用寄存器。");
    case Probe::Output:
        return QStringLiteral("记下锁存的字节。改变总线输入，比较发出 T4 前后显示的数据。");
    case Probe::MicroAddress: case Probe::Rom: case Probe::MicroWord: case Probe::Timing:
        return QStringLiteral("在微码编辑器中单步，依次核对当前微地址、该地址的存储字和译码后的控制信号。");
    default: return {};
    }
}
QString chipReadout(const QString& values)
{
    QString html=QStringLiteral("<table width='100%' cellspacing='0' cellpadding='5'>");
    for (const auto& line:values.split('\n',Qt::SkipEmptyParts)) {
        const auto fields=line.split(QStringLiteral("  ·  "),Qt::SkipEmptyParts);
        if (fields.size()==1) {
            html+="<tr><td colspan='2'>"+line.toHtmlEscaped()+"</td></tr>";
            continue;
        }
        for (qsizetype i=0;i<fields.size();++i) {
            if (i%2==0) html+="<tr>";
            const auto& field=fields[i];
            const auto space=field.lastIndexOf(' ');
            html+=QString("<td width='50%'><span style='color:#52677b'>%1</span>&nbsp; "
                          "<b style='color:#113e58'>%2</b></td>")
                .arg(field.left(space).toHtmlEscaped(),field.mid(space+1).toHtmlEscaped());
            if (i%2 || i+1==fields.size()) html+="</tr>";
        }
    }
    return html+"</table>";
}
}
void Workbench::makeChipDialog()
{
    chipDialog_=new QDialog(this,Qt::Dialog|Qt::WindowTitleHint|Qt::WindowSystemMenuHint|Qt::WindowCloseButtonHint);
    chipDialog_->setObjectName("chipDialog");
    chipDialog_->setSizeGripEnabled(true);
    auto* content=column(chipDialog_,22,12);
    auto* identity=row(nullptr,0,12);
    auto* symbol=label({},"chipSymbol");
    symbol->setFixedSize(44,44);
    symbol->setAlignment(Qt::AlignCenter);
    symbol->setPixmap(navIcon(0,QColor("#13655e")).pixmap(29,29));
    identity->addWidget(symbol);
    auto* titleBlock=column(nullptr,0,2);
    chipModel_=wrapped({},"chipTitle");
    chipTitle_=wrapped({},"muted");
    titleBlock->addWidget(chipModel_);
    titleBlock->addWidget(chipTitle_);
    identity->addLayout(titleBlock,1);
    content->addLayout(identity);
    content->addSpacing(3);
    content->addWidget(label(QStringLiteral("实时信号"),"section"));
    chipValues_=wrapped({},"chipData");
    chipValues_->setTextFormat(Qt::RichText);
    chipValues_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    content->addWidget(chipValues_);
    content->addWidget(label(QStringLiteral("工作原理"),"section"));
    chipExplanation_=wrapped({},"chipExplanation");
    chipExplanation_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    content->addWidget(chipExplanation_);
    chipPromptHeading_=label(QStringLiteral("观察方法"),"section");
    chipPrompt_=wrapped({},"chipExplanation");
    chipPrompt_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    content->addWidget(chipPromptHeading_);
    content->addWidget(chipPrompt_);
    content->addStretch();
    content->addWidget(line());
    auto* actions=row();
    locateChip_=button(QStringLiteral("在数据通路中查看"),"compact");
    actions->addWidget(locateChip_);
    actions->addStretch();
    auto* close=button(QStringLiteral("关闭"),"compact");
    actions->addWidget(close);
    content->addLayout(actions);
    connect(close,&QPushButton::clicked,chipDialog_,&QDialog::reject);
    connect(chipDialog_,&QDialog::finished,this,[this]{
        selectedChip_.reset();
        board_->clearSelection();
    });
    connect(locateChip_,&QPushButton::clicked,this,[this]{
        if (!selectedChip_) return;
        const auto probe=selectedChip_->probe;
        chipDialog_->accept();
        changePage(2);
        dataPath_->selectProbe(probe);
    });
}
void Workbench::showChip(const ChipSite& chip)
{
    const bool first=!chipDialog_;
    if (first) makeChipDialog();
    selectedChip_=chip;
    const auto prompt=chip.busBit<0?observationPrompt(chip.probe)
        :chip.busBit<8?QStringLiteral("将 ALUB、PCB、CE、299B 置 1，SWB 置 0，接好 EXJ1 与 BUS3。拨动对应的 KD 位，观察这盏灯随总线变化。")
                      :QStringLiteral("按 16 位运算实验接好 ALUO1′ 与 KBUS，观察高八位输出。");
    chipPrompt_->setText(prompt);
    chipPromptHeading_->setVisible(!prompt.isEmpty());
    chipPrompt_->setVisible(!prompt.isEmpty());
    locateChip_->setVisible(chip.probe!=Probe::Cpld && chip.probe!=Probe::Expansion);
    chipDialog_->setWindowTitle((chip.busBit<0?QStringLiteral("芯片观察 · "):QStringLiteral("总线指示灯 · "))+chip.name.simplified());
    refreshInspector();
    if (first) {
        chipDialog_->resize(466,345);
        const auto area=screen()->availableGeometry();
        const auto owner=frameGeometry();
        const auto clicked=board_->mapToGlobal(board_->displayPoint(chip.bounds.center()));
        const int x=clicked.x()<owner.center().x()?owner.right()-chipDialog_->width()-26:owner.left()+26;
        chipDialog_->move(std::clamp(x,area.left(),std::max(area.left(),area.right()-chipDialog_->width()-12)),
                          std::clamp(owner.top()+115,area.top(),std::max(area.top(),area.bottom()-chipDialog_->height()-40)));
    }
    chipDialog_->show();
    chipDialog_->raise();
    chipDialog_->activateWindow();
}

void Workbench::refreshInspector()
{
    const auto& s=machine_.state();
    if (selectedChip_) {
        const auto reading=inspectChip(s,*selectedChip_);
        chipModel_->setText(selectedChip_->name.simplified());
        chipTitle_->setText(reading.title);
        chipValues_->setText(s.power?chipReadout(reading.values):QStringLiteral("面板电源已关闭"));
        chipExplanation_->setText(reading.explanation);
    }
    if (page_==2 && pathProbe_) {
        const auto reading=inspect(s,*pathProbe_);
        nodeInfo_->setText(reading.title+"   ·   "+(s.power?QString(reading.values).replace('\n',"   "):QStringLiteral("已断电"))+"\n"+reading.explanation);
    }
}

QWidget* Workbench::makeBoard(QObject* hint)
{
    auto* page=new QWidget;
    auto* layout=row(page,0,13);
    auto* left=new QWidget;
    auto* leftColumn=column(left,0,8);
    auto* tools=card();
    auto* controls=row(tools);
    controls->setContentsMargins(11,6,11,6);
    controls->setSpacing(6);
    const auto addTool=[&](ToolIcon icon,const QString& title,const QString& description) {
        auto* item=button({},"boardTool");
        item->setIcon(toolIcon(icon));
        item->setIconSize(QSize(20,20));
        item->setFixedSize(32,30);
        item->setAccessibleName(title);
        item->setAccessibleDescription(description);
        item->setProperty("hintBelow",true);
        item->installEventFilter(hint);
        controls->addWidget(item);
        return item;
    };
    auto* pointer=addTool(ToolIcon::Pointer,QStringLiteral("操作面板"),QStringLiteral("拨动开关、接线或查看芯片。"));
    auto* marker=addTool(ToolIcon::Marker,QStringLiteral("记号笔"),QStringLiteral("在面板上按住鼠标左键拖动，画黄色标记。"));
    auto* eraser=addTool(ToolIcon::Eraser,QStringLiteral("橡皮擦"),QStringLiteral("拖过要擦掉的标记。"));
    auto* undo=addTool(ToolIcon::Undo,QStringLiteral("撤销标注"),QStringLiteral("撤销上一笔绘制或擦除。"));
    undo->setEnabled(false);
    controls->addStretch();
    auto* minus=addTool(ToolIcon::ZoomOut,QStringLiteral("缩小"),QStringLiteral("缩小面板视图。"));
    auto* plus=addTool(ToolIcon::ZoomIn,QStringLiteral("放大"),QStringLiteral("放大面板视图。"));
    auto* fit=addTool(ToolIcon::Fit,QStringLiteral("适应窗口"),QStringLiteral("恢复整板视图。"));
    leftColumn->addWidget(tools);
    auto* boardFrame=card("boardFrame");
    auto* boardLayout=column(boardFrame,5,0);
    board_=new Board(machine_);
    board_->changed=[this]{refresh();};
    board_->action=[this](PanelAction a){dispatch(a);};
    board_->message=[this](const QString& text){setMessage(text);};
    boardLayout->addWidget(board_);
    leftColumn->addWidget(boardFrame,1);
    layout->addWidget(left,1);
    auto* modes=new QButtonGroup(tools);
    for (const auto& [item,tool]:std::array{std::pair{pointer,Board::Tool::Operate},
                                          std::pair{marker,Board::Tool::Marker},std::pair{eraser,Board::Tool::Eraser}}) {
        item->setCheckable(true);
        modes->addButton(item);
        connect(item,&QPushButton::toggled,board_,[this,tool](bool checked){if (checked) board_->setTool(tool);});
    }
    pointer->setChecked(true);
    board_->canUndoAnnotationChanged=[undo](bool available){undo->setEnabled(available);};
    connect(undo,&QPushButton::clicked,board_,&Board::undoAnnotation);
    connect(minus,&QPushButton::clicked,this,[this]{board_->zoom(1/1.22);});
    connect(plus,&QPushButton::clicked,this,[this]{board_->zoom(1.22);});
    connect(fit,&QPushButton::clicked,this,[this]{board_->fit();});

    auto* sidebar=card("panelSidebar");
    auto* sidebarLayout=column(sidebar,7,8);
    auto* sidebarTitle=label(QStringLiteral("实验工作台"),"section");
    sidebarTitle->setContentsMargins(5,0,0,0);
    auto* toggle=button({},"panelSidebarToggle");
    toggle->setIcon(navIcon(8,QColor("#355774")));
    toggle->setIconSize(QSize(20,20));
    toggle->setFixedSize(32,30);
    toggle->setCheckable(true);
    toggle->setProperty("hintBelow",true);
    toggle->installEventFilter(hint);
    auto* header=row(nullptr,0,0);
    header->addWidget(sidebarTitle);
    header->addStretch();
    header->addWidget(toggle);
    sidebarLayout->addLayout(header);

    auto* monitorArea=new QScrollArea;
    monitorArea->setObjectName("panelMonitor");
    monitorArea->setFrameShape(QFrame::NoFrame);
    monitorArea->setWidgetResizable(true);
    monitorArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* monitor=new QWidget;
    auto* monitorColumn=column(monitor,0,10);
    monitorColumn->setSizeConstraint(QLayout::SetMinimumSize);
    board_->chipSelected=[this](const ChipSite& chip){showChip(chip);};
    auto* live=card("scopeCard");
    auto* scope=column(live,14,4);
    auto* busRow=row();
    busRow->addWidget(label(QStringLiteral("数据总线  BUSD"),"scopeHeading"));
    busRow->addStretch();
    clock_=label({},"scopeLabel");
    busRow->addWidget(clock_);
    scope->addLayout(busRow);
    auto* busValueRow=row(nullptr,0,5);
    bus_=label({},"scopeValue");
    bus_->setFont(mono(35,true));
    busValueRow->addWidget(bus_);
    auto* unit=label("HEX","scopeUnit");
    unit->setAlignment(Qt::AlignBottom);
    unit->setContentsMargins(0,0,0,5);
    busValueRow->addWidget(unit);
    busValueRow->addStretch();
    scope->addLayout(busValueRow);
    busBinary_=label({},"scopeBinary");
    busBinary_->setFont(mono(12));
    scope->addWidget(busBinary_);
    sources_=wrapped({},"scopeStatus");
    scope->addWidget(sources_);
    busStatus_=wrapped({},"scopeStatus");
    scope->addWidget(busStatus_);
    monitorColumn->addWidget(live);
    auto* stateFrame=card();
    auto* registers=column(stateFrame,14,8);
    auto* regHeader=row();
    regHeader->addWidget(label(QStringLiteral("寄存器"),"section"));
    regHeader->addStretch();
    regHeader->addWidget(label("HEX","muted"));
    registers->addLayout(regHeader);
    auto* registerGrid=new QGridLayout;
    registerGrid->setHorizontalSpacing(6);
    registerGrid->setVerticalSpacing(4);
    for(int i=0;i<8;++i) {
        const int col=(i%2)*3;
        auto* name=label(q(registerNames[i]),"muted");
        name->setFont(mono(12));
        registers_[i]=label({});
        registers_[i]->setFont(mono(16,true));
        registers_[i]->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        registerGrid->addWidget(name,i/2,col);
        registerGrid->addWidget(registers_[i],i/2,col+1);
    }
    registerGrid->setColumnMinimumWidth(2,14);
    registerGrid->setColumnStretch(1,1);
    registerGrid->setColumnStretch(4,1);
    registers->addLayout(registerGrid);
    registers->addWidget(line());
    auto* inputRow=row();
    inputRow->addWidget(label(QStringLiteral("输入 KD"),"muted"));
    kdEdit_=input("00","[0-9a-fA-F]{1,2}",47);
    kdEdit_->setAccessibleName(QStringLiteral("KD 十六进制输入"));
    inputRow->addWidget(kdEdit_);
    inputRow->addStretch();
    auto* kdSet=button(QStringLiteral("置数"),"compact");
    inputRow->addWidget(kdSet);
    registers->addLayout(inputRow);
    monitorColumn->addWidget(stateFrame);
    const auto setKD=[this]{
        if(const auto value=parseNumber(kdEdit_->text().toStdString(),16,2)) {
            machine_.setInput(static_cast<uint8_t>(*value));
            refresh();
        }
    };
    connect(kdSet,&QPushButton::clicked,this,setKD);
    connect(kdEdit_,&QLineEdit::returnPressed,this,setKD);
    auto* recent=card();
    auto* rec=column(recent,12,5);
    auto* historyHeader=row();
    historyHeader->addWidget(label(QStringLiteral("最近事件"),"section"));
    historyHeader->addStretch();
    eventHistory_=button(QStringLiteral("展开"),"disclosure");
    eventHistory_->setCheckable(true);
    historyHeader->addWidget(eventHistory_);
    rec->addLayout(historyHeader);
    connect(eventHistory_,&QPushButton::toggled,this,[this](bool expanded){
        eventHistory_->setText(expanded?QStringLiteral("收起"):QStringLiteral("展开"));
        refreshLive();
    });
    latestEvents_=wrapped({},"muted"); latestEvents_->setTextFormat(Qt::PlainText);
    rec->addWidget(latestEvents_);
    monitorColumn->addWidget(recent);
    monitorColumn->addStretch();
    monitorArea->setWidget(monitor);
    monitorArea->viewport()->setAutoFillBackground(false);
    monitor->setAutoFillBackground(false);
    sidebarLayout->addWidget(monitorArea,1);
    layout->addWidget(sidebar);
    sidebarLayout->addStretch();
    connect(toggle,&QPushButton::toggled,sidebar,[sidebar,sidebarTitle,monitorArea,toggle](bool expanded){
        sidebarTitle->setVisible(expanded);
        monitorArea->setVisible(expanded);
        sidebar->setFixedWidth(expanded?268:48);
        toggle->setAccessibleName(expanded?QStringLiteral("收起工作台"):QStringLiteral("展开工作台"));
    });
    toggle->setChecked(true);
    return page;
}


QWidget* Workbench::makeGuides()
{
    auto* page=new QWidget;
    auto* layout=column(page,0,10);
    auto* settings=new GuideToolbar;
    auto* selection=row(settings,10,8);
    selection->addWidget(label(QStringLiteral("实验项目"),"section"));
    experiments_=combo();
    experiments_->setAccessibleName(QStringLiteral("实验项目"));
    for(int i=0;i<6;++i)
        experiments_->addItem(QString("%1   %2").arg(i+1,2,10,QLatin1Char('0')).arg(q(guide(static_cast<Experiment>(i)).title)));
    selection->addWidget(experiments_);
    selection->addSpacing(2);
    selection->addWidget(label(QStringLiteral("实验数据"),"section"));
    variants_=combo();
    variants_->setAccessibleName(QStringLiteral("实验数据"));
    variants_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    selection->addWidget(variants_);
    selection->addStretch();
    auto* inspect=button(QStringLiteral("在硬件面板检查"),"compact");
    auto* notes=button(QStringLiteral("接线与原理"),"compact");
    auto* table=button(QStringLiteral("74LS181 功能表"),"compact");
    guideReference_=button({},"compact");
    for (auto* item:{inspect,notes,table,guideReference_}) selection->addWidget(item);
    layout->addWidget(settings);

    auto* body=row(nullptr,0,10);
    auto* panel=card();
    auto* view=column(panel,12,8);
    const auto preview=[this](const QString& name) {
        auto* board=new Board(machine_);
        board->setMinimumSize(0,0);
        board->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        board->setAttribute(Qt::WA_TransparentForMouseEvents);
        board->setAccessibleName(name);
        return board;
    };
    guideBoard_=preview(QStringLiteral("实验操作全景"));
    view->addWidget(guideBoard_,1);
    guideReadings_=wrapped({},"guideReadings");
    guideReadings_->setFont(mono(14,true));
    guideReadings_->setAlignment(Qt::AlignCenter);
    view->addWidget(guideReadings_);
    body->addWidget(panel,1);

    auto* activity=card();
    activity->setFixedWidth(324);
    auto* main=column(activity,14,9);
    auto* status=row();
    guidePhase_=label({},"section");
    status->addWidget(guidePhase_,1);
    guideCounter_=label({},"muted");
    status->addWidget(guideCounter_);
    main->addLayout(status);
    guideProgress_=new QProgressBar;
    guideProgress_->setObjectName("guideProgress");
    guideProgress_->setTextVisible(false);
    guideProgress_->setFixedHeight(6);
    main->addWidget(guideProgress_);
    guideTitle_=wrapped({},"guideAction");
    main->addWidget(guideTitle_);
    guideDetail_=preview(QStringLiteral("当前操作局部放大"));
    guideDetail_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    guideDetail_->setMinimumHeight(104);
    guideDetail_->setMaximumHeight(146);
    main->addWidget(guideDetail_,2);
    guideObjective_=wrapped({},"subtitle");
    guideObjective_->setMinimumHeight(44);
    main->addWidget(guideObjective_);
    main->addWidget(line());
    historyTitle_=label({},"section");
    main->addWidget(historyTitle_);
    stageOverview_=wrapped({},"subtitle");
    stageOverview_->setAlignment(Qt::AlignLeft|Qt::AlignTop);
    stageOverview_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
    main->addWidget(stageOverview_,1);
    guideHistory_=new QListWidget;
    guideHistory_->setObjectName("guideHistory");
    guideHistory_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    guideHistory_->setWordWrap(true);
    guideHistory_->setMinimumHeight(52);
    guideHistory_->setSelectionMode(QAbstractItemView::NoSelection);
    guideHistory_->setFocusPolicy(Qt::NoFocus);
    main->addWidget(guideHistory_,1);
    guideNext_=wrapped({},"guideNext");
    main->addWidget(guideNext_);
    body->addWidget(activity);
    layout->addLayout(body,1);

    auto* controls=card();
    auto* actions=row(controls,10,8);
    guideResult_=wrapped({},"guideResult");
    actions->addWidget(guideResult_,1);
    demoSpeed_=combo({"0.5×","1×","2×"});
    demoSpeed_->setAccessibleName(QStringLiteral("演示速度"));
    demoSpeed_->setCurrentIndex(1);
    demoTimer_.setInterval(1700);
    actions->addWidget(demoSpeed_);
    previousStep_=button(QStringLiteral("上一步"));
    nextStep_=button(QStringLiteral("执行下一步"));
    playDemo_=button(QStringLiteral("演示完整流程"),"primary");
    playDemo_->setMinimumWidth(124);
    for (auto* item:{previousStep_,nextStep_,playDemo_}) actions->addWidget(item);
    layout->addWidget(controls);

    connect(experiments_,&QComboBox::currentIndexChanged,this,&Workbench::selectExperiment);
    connect(variants_,&QComboBox::currentIndexChanged,this,[this]{prepareDemo();refreshGuide();});
    connect(demoSpeed_,&QComboBox::currentIndexChanged,this,[this](int i){
        constexpr std::array intervals{3400,1700,850};
        demoTimer_.setInterval(intervals.at(i));
    });
    connect(previousStep_,&QPushButton::clicked,this,&Workbench::previousAction);
    connect(nextStep_,&QPushButton::clicked,this,&Workbench::applyStep);
    connect(playDemo_,&QPushButton::clicked,this,&Workbench::toggleDemo);
    connect(inspect,&QPushButton::clicked,this,[this]{changePage(0);});
    connect(guideReference_,&QPushButton::clicked,this,[this]{pauseDemo();openManual();});
    connect(notes,&QPushButton::clicked,this,[this]{
        pauseDemo();
        const auto& info=guide(static_cast<Experiment>(selectedExperiment_));
        QDialog dialog(this);
        dialog.setObjectName("guideNotes");
        dialog.setWindowTitle(QStringLiteral("接线与原理 · ")+q(info.title));
        dialog.resize(650,510);
        auto* content=column(&dialog,22,9);
        content->addWidget(wrapped(q(info.objective)));
        content->addSpacing(3);
        content->addWidget(label(QStringLiteral("数据与信号流向"),"section"));
        content->addWidget(wrapped(q(info.diagram),"diagram"));
        content->addSpacing(3);
        content->addWidget(label(QStringLiteral("面板接线"),"section"));
        content->addWidget(wrapped(q(info.wiring)));
        content->addSpacing(3);
        content->addWidget(label(QStringLiteral("操作步骤"),"section"));
        int number=0;
        for (const auto& step:info.steps) {
            auto* text=wrapped(q(step.instructions));
            text->setTextFormat(Qt::PlainText);
            content->addWidget(label(QString("%1.  %2").arg(++number).arg(q(step.title)),"stepHeading"));
            content->addWidget(text);
        }
        content->addStretch();
        auto* close=button(QStringLiteral("关闭"));
        content->addWidget(close,0,Qt::AlignRight);
        connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
        dialog.exec();
    });
    connect(table,&QPushButton::clicked,this,[this]{
        pauseDemo();
        const QString detail=QStringLiteral(
            "S    M=0 / CN=1                  M=1\n"
            "0    A                            ¬A\n"
            "1    A|B                          ¬(A|B)\n"
            "2    A|¬B                         ¬A & B\n"
            "3    -1                           0\n"
            "4    A + (A & ¬B)                 ¬(A & B)\n"
            "5    (A|B) + (A & ¬B)             ¬B\n"
            "6    A − B − 1                    A XOR B\n"
            "7    (A & ¬B) − 1                 A & ¬B\n"
            "8    A + (A & B)                  ¬A|B\n"
            "9    A + B                        ¬(A XOR B)\n"
            "A    (A|¬B) + (A & B)             B\n"
            "B    (A & B) − 1                  A & B\n"
            "C    A + A                        全 1\n"
            "D    (A|B) + A                    A|¬B\n"
            "E    (A|¬B) + A                   A|B\n"
            "F    A − 1                        A\n\n"
            "M=0 且 CN=0 时，算术栏结果加 1。依据 TI 数据手册表 2。");
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("74LS181 正逻辑功能表"));
        dialog.resize(570,540);
        auto* layout=column(&dialog,14,8);
        auto* view=logBox(420); view->setPlainText(detail); view->setFont(mono(13));
        layout->addWidget(view);
        auto* close=button(QStringLiteral("关闭")); layout->addWidget(close);
        connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
        dialog.exec();
    });
    return page;
}

QWidget* Workbench::makeDataPath()
{
    auto* page=new QWidget;
    auto* layout=column(page,0,9);
    dataPath_=new DataPath(machine_);
    layout->addWidget(dataPath_,1);
    auto* strip=card();
    auto* bar=row(strip,11,9);
    bar->addWidget(label(QStringLiteral("路径检查"),"section"));
    nodeInfo_=wrapped(QStringLiteral("点选部件可查看信号、锁存条件和当前值。"),"muted");
    bar->addWidget(nodeInfo_,1);
    auto* step=button(QStringLiteral("执行单步"),"primary");
    bar->addWidget(step);
    connect(step,&QPushButton::clicked,this,[this]{runStep(false);});
    layout->addWidget(strip);
    dataPath_->selection=[this](Probe probe) { pathProbe_=probe; refreshInspector(); };
    return page;
}

QWidget* Workbench::makeRom()
{
    auto* page=new QWidget;
    auto* layout=column(page,0,9);
    auto* toolbar=card();
    auto* tools=row(toolbar,8,7);
    romMode_=combo({QStringLiteral("手动"),QStringLiteral("EEPROM 写入"),QStringLiteral("EEPROM 读出"),QStringLiteral("微程序运行")});
    tools->addWidget(romMode_);
    auto* original=button(QStringLiteral("加载原表"));
    auto* sample=button(QStringLiteral("加载校订示例"),"primary");
    auto* read=button(QStringLiteral("导入 TXT"));
    auto* save=button(QStringLiteral("导出 TXT"));
    auto* flow=button(QStringLiteral("流程图"));
    for(auto* b:{original,sample,read,save,flow}) tools->addWidget(b);
    tools->addStretch();
    auto* micro=button(QStringLiteral("微指令单步"));
    auto* cpu=button(QStringLiteral("机器指令单步"));
    for(auto* b:{micro,cpu}) tools->addWidget(b);
    layout->addWidget(toolbar);
    auto* workspace=row(nullptr,0,10);
    romTable_=new QTableWidget(64,7);
    romTable_->setHorizontalHeaderLabels({QStringLiteral("地址"),QStringLiteral("微指令"),"A","B","C","UA",QStringLiteral("状态")});
    romTable_->setFont(mono(13));
    romTable_->verticalHeader()->hide();
    romTable_->verticalHeader()->setDefaultSectionSize(29);
    romTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    romTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    romTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    romTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    romTable_->setAlternatingRowColors(true);
    workspace->addWidget(romTable_,3);

    auto* editor=card();
    auto* fields=column(editor,13,9);
    fields->addWidget(label(QStringLiteral("微指令编辑"),"section"));
    romInfo_=wrapped({},"muted");
    fields->addWidget(romInfo_);
    auto* form=new QFormLayout;
    form->setSpacing(8);
    microAddress_=input("00","[0-9a-fA-F]{1,2}",70);
    microHex_=input("000000","[0-9a-fA-F]{1,6}");
    microBinary_=input("000000000000000000000000","[01]{1,24}");
    microBinary_->setFont(mono(12));
    form->addRow(QStringLiteral("微地址"),microAddress_);
    form->addRow(QStringLiteral("十六进制"),microHex_);
    form->addRow(QStringLiteral("二进制"),microBinary_);
    fields->addLayout(form);
    microDecode_=wrapped({},"diagram");
    fields->addWidget(microDecode_);
    auto* programRow=row();
    programButton_=button(QStringLiteral("启动写入"),"primary");
    auto* readButton=button(QStringLiteral("读取地址"));
    auto* force=button(QStringLiteral("SE 强置"));
    programRow->addWidget(programButton_,1);
    programRow->addWidget(readButton);
    programRow->addWidget(force);
    fields->addLayout(programRow);
    fields->addWidget(label(QStringLiteral("执行轨迹"),"section"));
    romTrace_=logBox(100);
    fields->addWidget(romTrace_,1);
    workspace->addWidget(editor,2);
    layout->addLayout(workspace,1);
    connect(romTable_,&QTableWidget::cellClicked,this,[this](int address,int){
        microAddress_->setText(hx(address));
        microHex_->setText(hx(machine_.state().rom(static_cast<uint8_t>(address)),6));
        microBinary_->setText(bits(machine_.state().rom(static_cast<uint8_t>(address)),24));
        refreshMicroDecode();
    });
    connect(microHex_,&QLineEdit::textEdited,this,[this](const QString& text){
        if(const auto number=parseNumber(text.toStdString(),16,6)) microBinary_->setText(bits(*number,24));
        refreshMicroDecode();
    });
    connect(microBinary_,&QLineEdit::textEdited,this,[this](const QString& text){
        if(const auto number=parseNumber(text.toStdString(),2,24)) microHex_->setText(hx(*number,6));
        refreshMicroDecode();
    });
    connect(microAddress_,&QLineEdit::textEdited,this,[this]{refreshMicroDecode();});
    connect(romMode_,&QComboBox::currentIndexChanged,this,[this](int index){
        timer_.stop();
        machine_.setMode(static_cast<Mode>(index));
        refresh();
    });
    connect(programButton_,&QPushButton::clicked,this,[this]{
        const auto address=parseNumber(microAddress_->text().toStdString(),16,2);
        const auto word=parseNumber(microHex_->text().toStdString(),16,6);
        if(!address||*address>=64||!word||machine_.state().mode!=Mode::Write) return;
        machine_.setPanelAddress(static_cast<uint8_t>(*address));
        machine_.setPanelWord(*word);
        machine_.start(); programLabel_=QStringLiteral("当前 EEPROM");
        refresh();
    });
    connect(readButton,&QPushButton::clicked,this,[this]{
        const auto address=parseNumber(microAddress_->text().toStdString(),16,2);
        if(!address||*address>=64) {setMessage(QStringLiteral("微地址范围 00H–3FH"));return;}
        if(!machine_.state().power) {setMessage(QStringLiteral("请先接通电源"));return;}
        timer_.stop();
        machine_.setMode(Mode::Read);
        machine_.setPanelAddress(static_cast<uint8_t>(*address));
        machine_.start();
        microHex_->setText(hx(machine_.state().instruction,6));
        microBinary_->setText(bits(machine_.state().instruction,24));
        refresh();
    });
    connect(force,&QPushButton::clicked,this,[this]{
        const auto address=parseNumber(microAddress_->text().toStdString(),16,2);
        if(!address||*address>=64) {setMessage(QStringLiteral("微地址范围 00H–3FH"));return;}
        if(machine_.state().mode!=Mode::Run||!machine_.state().power) {
            setMessage(QStringLiteral("接通电源并选择微程序运行模式"));return;
        }
        timer_.stop();
        const auto next=machine_.state().nextAddress;
        if((next&*address)!=next) {
            setMessage(QStringLiteral("SE 只将位强置为 1。可总清后再设置入口。")); return;
        }
        auto w=machine_.state().wiring; w.forceLink=true; machine_.setWiring(w);
        machine_.setPanelAddress(static_cast<uint8_t>(~*address));
        refresh();
    });
    connect(original,&QPushButton::clicked,this,[this]{loadImage(true);});
    connect(sample,&QPushButton::clicked,this,[this]{loadImage(false);});
    connect(read,&QPushButton::clicked,this,[this]{importFile();});
    connect(save,&QPushButton::clicked,this,[this]{exportFile();});
    connect(micro,&QPushButton::clicked,this,[this]{runStep(false);});
    connect(cpu,&QPushButton::clicked,this,[this]{runStep(true);});
    connect(flow,&QPushButton::clicked,this,[this]{
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("微程序流程"));
        dialog.resize(680,455);
        auto* pane=column(&dialog,16,8);
        auto* trace=logBox(250);
        trace->setPlainText(QStringLiteral(
            "图 6.2 录入的地址路径（十六进制）\n\n"
            "控制入口 00 → P4 → 10 / 11 / 12 / 13（SWC/SWA）\n"
            "运行 RP  00 → 13 → 01（取指）→ 02（RAM→IR，P1）\n\n"
            "IN       08 → 01\n"
            "ADD      09 → 03 → 04 → 05 → 06 → 01\n"
            "STA      0A → 07 → 0D → 01\n"
            "OUT      0B → 0E → 0F → 15 → 01\n"
            "JMP      0C → 16 → 01\n"
            "SUB 练习 19 → 1A → 1B → 1C → 1D → 01（校订示例扩展）\n\n"
            "0DH 在原表 WE=0。校订示例按图 6.2 的写入动作将 WE 置 1。\n"
            "SUB 入口由 SE 强置，进入前 PC 指向操作数地址字节。"));
        trace->setFont(mono(13));
        pane->addWidget(trace,1);
        auto* open=button(QStringLiteral("查看原始指导书"));
        pane->addWidget(open);
        connect(open,&QPushButton::clicked,this,[this]{openManual();});
        dialog.exec();
    });
    return page;
}


QWidget* Workbench::makeRam()
{
    auto* page=new QWidget;
    auto* layout=column(page,0,9);
    auto* config=card();
    auto* configRow=row(config,9,11);
    configRow->addWidget(label(QStringLiteral("寻址配置"),"section"));
    ramProfile_=combo({QStringLiteral("C8JH 实验 · 256 B"),QStringLiteral("6264 全地址 · 8 KB")});
    configRow->addWidget(ramProfile_);
    configRow->addStretch();
    configRow->addWidget(label("A12…A8","muted"));
    addressHigh_=new QSpinBox;
    addressHigh_->setRange(0,31);
    addressHigh_->setDisplayIntegerBase(16);
    configRow->addWidget(addressHigh_);
    layout->addWidget(config);
    auto* view=row(nullptr,0,10);
    ramModel_=new MemoryModel(machine_,page);
    ramTable_=new QTableView;
    ramTable_->setModel(ramModel_);
    ramTable_->setAlternatingRowColors(true);
    ramTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ramTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    ramTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ramTable_->horizontalHeader()->setMinimumSectionSize(24);
    ramTable_->horizontalHeader()->setSectionResizeMode(16,QHeaderView::ResizeToContents);
    ramTable_->verticalHeader()->setDefaultSectionSize(28);
    ramTable_->verticalHeader()->setStyleSheet("QHeaderView { background:#f3f7f9; }");
    view->addWidget(ramTable_,1);
    auto* tools=card();
    tools->setFixedWidth(252);
    auto* toolColumn=column(tools,12,9);
    toolColumn->addWidget(label(QStringLiteral("存储器监视器"),"section"));
    auto* entry=new QFormLayout;
    ramAddress_=input("0044","[0-9a-fA-F]{1,4}");
    ramData_=input("66","[0-9a-fA-F]{1,2}");
    entry->addRow(QStringLiteral("地址"),ramAddress_);
    entry->addRow(QStringLiteral("数据"),ramData_);
    toolColumn->addLayout(entry);
    auto* actions=row();
    auto* read=button(QStringLiteral("读取"));
    auto* write=button(QStringLiteral("写入"),"primary");
    actions->addWidget(read,1); actions->addWidget(write,1);
    toolColumn->addLayout(actions);
    ramSelection_=wrapped({},"diagram");
    toolColumn->addWidget(ramSelection_);
    toolColumn->addWidget(wrapped(QStringLiteral("监视器直接读写内存。验证 CE、WE 和 T3 时，请使用面板或存储器实验。"),"muted"));
    toolColumn->addWidget(label(QStringLiteral("写入记录"),"section"));
    ramHistory_=logBox(90);
    toolColumn->addWidget(ramHistory_,1);
    view->addWidget(tools);
    layout->addLayout(view,1);
    connect(ramProfile_,&QComboBox::currentIndexChanged,this,[this](int i){machine_.selectRAM(i?8192:256);refresh();});
    connect(addressHigh_,&QSpinBox::valueChanged,this,[this](int value){machine_.setHighAddress(static_cast<uint8_t>(value));refresh();});
    const auto inspect=[this]{
        const auto address=parseNumber(ramAddress_->text().toStdString(),16,4);
        if(!address||*address>=machine_.state().ram.size()) {
            setMessage(QStringLiteral("地址超出当前配置"));return;
        }
        const auto stored=machine_.state().ram.peek(static_cast<uint16_t>(*address));
        ramSelection_->setText(hx(*address,4)+"H  =  "+q(stored.hex())+"H\n"+q(stored.binary()));
        if(stored.valid()) ramData_->setText(q(stored.hex()));
        ramTable_->setCurrentIndex(ramModel_->index(static_cast<int>(*address)/16,static_cast<int>(*address)%16));
    };
    connect(read,&QPushButton::clicked,this,inspect);
    connect(ramAddress_,&QLineEdit::returnPressed,this,inspect);
    connect(write,&QPushButton::clicked,this,[this,inspect]{
        const auto address=parseNumber(ramAddress_->text().toStdString(),16,4);
        const auto value=parseNumber(ramData_->text().toStdString(),16,2);
        if(!address||!value||*address>=machine_.state().ram.size()) {
            setMessage(QStringLiteral("请输入当前配置内的十六进制地址和一个字节"));return;
        }
        machine_.deposit(static_cast<uint16_t>(*address),Byte::from(static_cast<uint8_t>(*value)));
        inspect();refresh();
    });
    connect(ramTable_,&QTableView::clicked,this,[this,inspect](const QModelIndex& cell){
        if(cell.column()>=16) return;
        ramAddress_->setText(hx(cell.row()*16+cell.column(),4)); inspect();
    });
    return page;
}

QWidget* Workbench::makeAnalyzer()
{
    auto* page=new QWidget;
    auto* layout=column(page,0,8);
    auto* tools=card();
    auto* toolbar=row(tools,8,7);
    auto* follow=button(QStringLiteral("跟踪最新"));
    follow->setCheckable(true); follow->setChecked(true);
    auto* single=button(QStringLiteral("发单步"));
    auto* pause=button(QStringLiteral("暂停仿真"));
    auto* csv=button(QStringLiteral("导出 CSV"),"primary");
    auto* span=combo({QStringLiteral("24 个事件"),QStringLiteral("72 个事件"),
                      QStringLiteral("144 个事件"),QStringLiteral("288 个事件")});
    span->setCurrentIndex(1);
    for(auto* b:{follow,single,pause}) toolbar->addWidget(b);
    toolbar->addWidget(span);
    toolbar->addStretch();
    toolbar->addWidget(csv);
    layout->addWidget(tools);
    auto* scope=new QScrollArea;
    scope->setFrameShape(QFrame::NoFrame);
    scope->setWidgetResizable(true);
    waveform_=new Waveform(machine_);
    scope->setWidget(waveform_);
    layout->addWidget(scope,1);
    auto* bottom=row();
    bottom->addWidget(label(QStringLiteral("较新"),"muted"));
    waveOffset_=new QSlider(Qt::Horizontal);
    bottom->addWidget(waveOffset_,1);
    bottom->addWidget(label(QStringLiteral("较早"),"muted"));
    layout->addLayout(bottom);
    connect(follow,&QPushButton::toggled,this,[this](bool followNew){
        waveform_->follow(followNew);
        if(followNew) waveOffset_->setValue(0);
    });
    connect(single,&QPushButton::clicked,this,[this]{runStep(false);});
    connect(pause,&QPushButton::clicked,this,[this]{timer_.stop();});
    connect(span,&QComboBox::currentIndexChanged,this,[this](int i){waveform_->setSpan(std::array{24,72,144,288}[i]);});
    connect(csv,&QPushButton::clicked,this,[this]{exportWaveform();});
    connect(waveOffset_,&QSlider::valueChanged,this,[this](int i){waveform_->setOffset(i);});
    waveform_->offsetChanged=[this](int i){waveOffset_->setValue(i);};
    waveform_->selected=[this](int i){timer_.stop();machine_.seek(static_cast<std::size_t>(i));refresh();};
    return page;
}

QWidget* Workbench::makeDebugger()
{
    auto* page=new QWidget;
    auto* layout=column(page,0,9);
    auto* box=card();
    auto* bar=row(box,10,9);
    auto* prev=button(QStringLiteral("上一个事件"));
    auto* next=button(QStringLiteral("下一个事件"));
    auto* last=button(QStringLiteral("跳到最新"));
    auto* step=button(QStringLiteral("执行新单步"),"primary");
    for(auto* b:{prev,next,last,step}) bar->addWidget(b);
    bar->addStretch();
    layout->addWidget(box);
    auto* main=row(nullptr,0,10);
    debugEvents_=new QListWidget;
    debugEvents_->setFont(mono(12));
    main->addWidget(debugEvents_,2);
    auto* description=card();
    auto* d=column(description,15,9);
    d->addWidget(label(QStringLiteral("事件快照"),"section"));
    debuggerStatus_=wrapped({},"diagram");
    debuggerStatus_->setTextFormat(Qt::PlainText);
    d->addWidget(debuggerStatus_);
    d->addStretch();
    main->addWidget(description,1);
    layout->addLayout(main,1);
    const auto seek=[this](std::size_t index){
        timer_.stop();machine_.seek(index);refresh();
    };
    connect(prev,&QPushButton::clicked,this,[this,seek]{seek(machine_.cursor()?machine_.cursor()-1:0);});
    connect(next,&QPushButton::clicked,this,[this,seek]{seek(machine_.cursor()+1);});
    connect(last,&QPushButton::clicked,this,[this,seek]{seek(machine_.history().size()-1);});
    connect(step,&QPushButton::clicked,this,[this]{runStep(false);});
    connect(debugEvents_,&QListWidget::currentRowChanged,this,[seek](int i){if(i>=0)seek(static_cast<std::size_t>(i));});
    return page;
}

void Workbench::setMessage(const QString& message) { notice_->setText(message); }

void Workbench::changePage(int page)
{
    if (page_==1 && page!=1) pauseDemo();
    if (page==1) timer_.stop();
    page_=page;
    machineBar_->setVisible(page==0 || page==1);
    stack_->setCurrentIndex(page);
    for(int i=0;i<static_cast<int>(navigation_.size());++i)
        navigation_[i]->setChecked(i==page);
    notice_->clear();
    refresh();
}
void Workbench::dispatch(PanelAction action)
{
    const auto& state=machine_.state();
    switch(action) {
    case PanelAction::Start:
        if (!state.power) setMessage(QStringLiteral("请先接通电源"));
        else if (!state.switchValue(S::RunEnable)) setMessage(QStringLiteral("请将板上的运行控制拨到「运行」"));
        else if (state.switchValue(S::Continuous) && (state.mode==Mode::Manual || state.mode==Mode::Run))
            timer_.start();
        else machine_.start();
        break;
    case PanelAction::ManualPulse:
        if (!state.power) setMessage(QStringLiteral("请先接通电源"));
        else if (!state.wiring.j[3]) setMessage(QStringLiteral("将 J23 接到 SD 后，手动脉冲可发出 T4。"));
        else machine_.pulse(Clock::T4);
        break;
    case PanelAction::Power:
        timer_.stop();
        machine_.power(!state.power);
        break;
    case PanelAction::Reset:
        timer_.stop();
        machine_.reset();
        setMessage(QStringLiteral("系统总清已执行"));
        break;
    case PanelAction::Stop:
        timer_.stop();
        break;
    }
    refresh();
}
void Workbench::runStep(bool instruction)
{
    timer_.stop();
    if(instruction) {
        if(machine_.state().mode==Mode::Run) machine_.instructionStep();
        else setMessage(QStringLiteral("先选择微程序运行模式"));
    } else machine_.start();
    refresh();
}

void Workbench::refresh()
{
    const auto& s=machine_.state();
    power_->setChecked(s.power);
    power_->setAccessibleName(s.power?QStringLiteral("电源接通"):QStringLiteral("电源关闭"));
    power_->setAccessibleDescription(s.power?QStringLiteral("点击关闭电源。"):QStringLiteral("点击接通电源。"));
    const auto status=timer_.isActive()?QStringLiteral(" · 连续运行"):QString{};
    footer_->setText(QStringLiteral("%1%2  ·  事件 %3")
        .arg(q(modeText(s.mode)),status).arg(machine_.history()[machine_.cursor()].tick));
    if(!s.fault.empty()) setMessage(q(s.fault));
    board_->update();
    refreshInspector();
    switch(page_) {
    case 0: refreshLive(); break;
    case 1: refreshGuide(); break;
    case 2: dataPath_->update(); break;
    case 3: refreshRom(); break;
    case 4: refreshMemory(); break;
    case 5: waveOffset_->setMaximum(static_cast<int>(machine_.history().size()-1));waveform_->update();break;
    case 6: refreshDebugger();break;
    }
}
void Workbench::refreshLive()
{
    const auto& s=machine_.state();
    bus_->setText((s.wide()?q(s.highBus.value.hex()):QString{})+q(s.bus.value.hex()));
    busBinary_->setText((s.wide()?q(s.highBus.value.binary())+" ":QString{})+q(s.bus.value.binary()));
    sources_->setText(s.power?QStringLiteral("驱动  %1").arg(drivers(s)):QStringLiteral("电源已关闭"));
    const auto flags=QStringLiteral("进位 CY  %1     零 ZI  %2").arg(levelName(s.carry.q),levelName(s.zero.q));
    busStatus_->setText(flags);
    busStatus_->setVisible(s.power);
    clock_->setText(q(clockName(s.phase))+(s.phase==Clock::None?QString{}:(s.rising?" ↑":" ↓")));
    for(int i=0;i<4;++i) registers_[i]->setText(q(s.dr[i].q.hex()));
    registers_[4]->setText(q(s.address.q.hex()));
    registers_[5]->setText(q(s.ir.q.hex()));
    registers_[6]->setText(q(s.pc().hex()));
    registers_[7]->setText(hx(s.microAddress));
    if(!kdEdit_->hasFocus()) kdEdit_->setText(hx(s.kd));
    QStringList events;
    const auto& history=machine_.history();
    const auto last=static_cast<int>(machine_.cursor());
    const int first=eventHistory_->isChecked()?std::max(0,last-4):last;
    for(int i=last;i>=first;--i)
        events<<QString("%1    %2").arg(history[i].tick,4,10,QLatin1Char('0')).arg(q(history[i].event));
    latestEvents_->setText(events.join('\n'));
}
void Workbench::selectExperiment(int index)
{
    selectedExperiment_=index;
    const QSignalBlocker a(experiments_),b(variants_);
    experiments_->setCurrentIndex(index);
    variants_->clear();
    switch(static_cast<Experiment>(index)) {
    case Experiment::Alu8: variants_->addItems({"读取 DR1 (35H)","读取 DR2 (48H)"});break;
    case Experiment::Carry: variants_->addItems({"CN=1 · 无初始进位","CN=0 · 有初始进位"});break;
    case Experiment::Alu16: variants_->addItems({"01FEH + 0102H","7C69H − 1234H","1234H − 7C69H"});break;
    case Experiment::Shifter: variants_->addItems({"保持","循环右移","循环左移","带进位右移 · CY=0","带进位左移 · CY=0","带进位右移 · CY=1","带进位左移 · CY=1"});break;
    case Experiment::Memory: variants_->addItem("44H 写入与读回 66H");break;
    case Experiment::Controller: variants_->addItem("IN / ADD / STA / OUT / JMP");break;
    }
    prepareDemo();
    refreshGuide();
}

void Workbench::prepareDemo()
{
    demoTimer_.stop();
    pressTimer_.stop();
    completed_.clear();
    guideHistory_->clear();
    guideBoard_->finishMotion();
    guideDetail_->finishMotion();
    nextGuideStep_=0;
    initialTick_=machine_.history()[machine_.cursor()].tick;
    initialProgram_=programLabel_;
    plan_=demonstration(static_cast<Experiment>(selectedExperiment_),variants_->currentIndex(),machine_.state());
}

void Workbench::updateFocus()
{
    if (plan_.empty()) return;
    const auto id=static_cast<Experiment>(selectedExperiment_);
    const auto& cue=completed_.empty()?guideCue(id,plan_.front().action,machine_.state()):completed_.back().cue;
    guideBoard_->showGuideFocus(cue.regions,false,pressTimer_.isActive());
    guideDetail_->showGuideFocus(cue.regions,true,pressTimer_.isActive());
}

void Workbench::refreshGuide()
{
    const auto expectedTick=completed_.empty()?initialTick_:completed_.back().tick;
    if (machine_.history()[machine_.cursor()].tick!=expectedTick) prepareDemo();
    const auto id=static_cast<Experiment>(selectedExperiment_);
    const auto& details=guide(id);
    const auto& state=machine_.state();
    const int count=int(plan_.size());
    const bool finished=nextGuideStep_==count;
    const bool running=demoTimer_.isActive();
    const auto& current=plan_.at(std::max(0,nextGuideStep_-1));
    const auto cue=completed_.empty()?guideCue(id,current.action,state):completed_.back().cue;
    guidePhase_->setText(q(details.steps.at(current.stage).title));
    historyTitle_->setText(completed_.empty()?QStringLiteral("实验流程"):QStringLiteral("操作记录"));
    guideHistory_->setVisible(!completed_.empty());
    stageOverview_->setVisible(completed_.empty());
    if (completed_.empty()) {
        QStringList phases;
        for (const auto& step:details.steps)
            phases<<QString("%1    %2").arg(phases.size()+1,2,10,QLatin1Char('0')).arg(q(step.title));
        stageOverview_->setText(phases.join("\n\n"));
    }
    guideCounter_->setText(QString("%1 / %2").arg(nextGuideStep_).arg(count));
    guideProgress_->setRange(0,count);
    guideProgress_->setValue(nextGuideStep_);
    guideTitle_->setText((completed_.empty()?QStringLiteral("准备  ·  "):QString{})+cue.title);
    guideObjective_->setText(cue.explanation);
    guideReference_->setText(q(details.reference));
    guideReadings_->setText(guideReadings(id,state));
    const auto result=observe(machine_,id,variants_->currentIndex());
    guideResult_->setText(QStringLiteral("预期  %1      当前  %2").arg(q(result.expected),q(result.actual)));
    if (finished)
        guideNext_->setText(result.match?QStringLiteral("演示完成，读数与预期一致。"):
                                        QStringLiteral("读数与预期不同，请检查接线和时序。"));
    else if (completed_.empty())
        guideNext_->setText(q(details.objective));
    else
        guideNext_->setText(QStringLiteral("下一步   ")+guideCue(id,plan_.at(nextGuideStep_).action,state).title);
    previousStep_->setEnabled(!completed_.empty() && !running);
    nextStep_->setEnabled(!running);
    nextStep_->setText(finished?QStringLiteral("重新开始"):QStringLiteral("执行下一步"));
    playDemo_->setText(running?QStringLiteral("暂停演示"):
                      !completed_.empty() && !finished?QStringLiteral("继续演示"):QStringLiteral("演示完整流程"));
    updateFocus();
}

void Workbench::applyStep()
{
    timer_.stop();
    if (nextGuideStep_==int(plan_.size())) {
        prepareDemo();
        refreshGuide();
        return;
    }
    const auto id=static_cast<Experiment>(selectedExperiment_);
    const auto& step=plan_.at(nextGuideStep_);
    const auto cue=guideCue(id,step.action,machine_.state());
    const auto op=step.action.op;
    if (op==GuideOp::Switch || op==GuideOp::Input || op==GuideOp::Function) {
        guideBoard_->animateSwitches();
        guideDetail_->animateSwitches();
    } else {
        guideBoard_->finishMotion();
        guideDetail_->finishMotion();
    }
    applyGuideAction(machine_,id,step.action);
    if (op==GuideOp::Install) programLabel_=QStringLiteral("表 6.2 校订示例");
    pressTimer_.stop();
    if (op==GuideOp::Start || op==GuideOp::Pulse || op==GuideOp::Reset) pressTimer_.start();
    ++nextGuideStep_;
    completed_.push_back({cue,machine_.history()[machine_.cursor()].tick,programLabel_});
    const auto& state=machine_.state();
    auto record=QString("%1    %2").arg(nextGuideStep_,2,10,QLatin1Char('0')).arg(cue.title);
    if (op==GuideOp::Pulse || op==GuideOp::Start || op==GuideOp::Instruction) {
        QString result;
        if (op==GuideOp::Instruction)
            result=QString("PC=%1H   R0=%2H   OUT=%3H").arg(q(state.pc().hex()),q(state.r[0].q.hex()),q(state.output.q.hex()));
        else if (op==GuideOp::Start)
            result=QString("AR=%1H   RAM[44H]=%2H").arg(q(state.address.q.hex()),q(state.ram.peek(0x44).hex()));
        else if (id==Experiment::Shifter || id==Experiment::Carry)
            result=q(observe(machine_,id,variants_->currentIndex()).actual);
        else
            result=QString("BUSD=%1H").arg(q(state.bus.value.hex()));
        record+="\n        "+result;
    }
    guideHistory_->addItem(record);
    guideHistory_->scrollToBottom();
    if (nextGuideStep_==int(plan_.size()) || (op==GuideOp::Instruction && !state.fault.empty()))
        demoTimer_.stop();
    refresh();
}

void Workbench::previousAction()
{
    if (completed_.empty()) return;
    const auto tick=completed_.size()==1?initialTick_:completed_[completed_.size()-2].tick;
    const auto& history=machine_.history();
    const auto pos=std::find_if(history.begin(),history.end(),[tick](const Sample& sample){return sample.tick==tick;});
    if (pos==history.end()) {
        setMessage(QStringLiteral("早期记录已移出历史范围，请重新演示。"));
        return;
    }
    demoTimer_.stop();
    pressTimer_.stop();
    guideBoard_->finishMotion();
    guideDetail_->finishMotion();
    machine_.seek(std::size_t(pos-history.begin()));
    completed_.pop_back();
    programLabel_=completed_.empty()?initialProgram_:completed_.back().program;
    delete guideHistory_->takeItem(--nextGuideStep_);
    guideHistory_->scrollToBottom();
    refresh();
}

void Workbench::pauseDemo()
{
    if (!demoTimer_.isActive()) return;
    demoTimer_.stop();
    refreshGuide();
}

void Workbench::toggleDemo()
{
    if (demoTimer_.isActive()) {
        pauseDemo();
        return;
    }
    if (nextGuideStep_==int(plan_.size())) prepareDemo();
    demoTimer_.start();
    applyStep();
}


void Workbench::refreshRom()
{
    const auto& s=machine_.state();
    const QSignalBlocker blocker(romMode_);
    romMode_->setCurrentIndex(static_cast<int>(s.mode));
    for(int row=0;row<64;++row) {
        const bool programmed=s.romSet[row];
        const auto raw=s.rom(static_cast<uint8_t>(row));
        const auto word=MicroWord::decode(raw);
        const std::array<QString,7> cells{
            hx(row),programmed?hx(raw,6):"······",programmed?q(aFields[word.a]):"—",
            programmed?q(bFields[word.b]):"—",programmed?q(cFields[word.c]):"—",
            programmed?hx(word.next):"—",row==s.microAddress?QStringLiteral("当前"):QString{}
        };
        for(int col=0;col<7;++col) {
            auto* cell=romTable_->item(row,col);
            if(!cell) {
                cell=new QTableWidgetItem;
                cell->setTextAlignment(Qt::AlignCenter);
                romTable_->setItem(row,col,cell);
            }
            if(cell->text()!=cells[col]) cell->setText(cells[col]);
            cell->setBackground(row==s.microAddress?QBrush(QColor("#dcefeb")):QBrush{});
        }
    }
    romInfo_->setText(QStringLiteral("%1 · 当前 %2H · 后继 %3H").arg(
        programLabel_.isEmpty()?QStringLiteral("EEPROM 64 × 24 位"):programLabel_,
        hx(s.microAddress),hx(s.nextAddress)));
    refreshMicroDecode();
    QStringList trace;
    const auto& history=machine_.history();
    const int current=static_cast<int>(machine_.cursor());
    for(int i=std::max(0,current-365);i<=current;++i) {
        const auto& event=history[i];
        if(event.mode!=Mode::Run||event.phase!=Clock::T4||!event.rising) continue;
        trace<<QString("%1   %2H   %3   BUS %4").arg(event.tick,4,10,QLatin1Char('0'))
            .arg(hx(event.microAddress),hx(event.instruction,6),q(event.bus.hex()));
    }
    updateLog(romTrace_,trace.join('\n'));
}
void Workbench::refreshMicroDecode()
{
    const auto number=parseNumber(microHex_->text().toStdString(),16,6);
    const auto address=parseNumber(microAddress_->text().toStdString(),16,2);
    programButton_->setEnabled(number&&address&&*address<64&&machine_.state().mode==Mode::Write&&machine_.state().power);
    if(!number) {microDecode_->setText(QStringLiteral("输入 24 位二进制或 6 位十六进制字"));return;}
    const auto word=MicroWord::decode(*number);
    microDecode_->setText(QString("S=%1  M=%2  CN=%3  WE=%4  B1B0=%5\nA  %6    B  %7    C  %8\nUA  %9H (%10)")
        .arg(hx(word.select,1)).arg(word.logic).arg(word.carryN).arg(word.we)
        .arg(bits(word.io,2),q(aFields[word.a]),q(bFields[word.b]),q(cFields[word.c]),hx(word.next),bits(word.next,6)));
}
void Workbench::refreshMemory()
{
    const auto& s=machine_.state();
    const QSignalBlocker profile(ramProfile_),address(addressHigh_);
    ramModel_->refresh();
    ramProfile_->setCurrentIndex(s.profile.ramSize==8192?1:0);
    addressHigh_->setEnabled(s.profile.ramSize==8192);
    addressHigh_->setValue(s.highAddress);
    if(ramSelection_->text().isEmpty()) ramSelection_->setText(QStringLiteral("选择一个地址查看十六进制和二进制数据。"));
    QStringList rows;
    for(const auto& entry:machine_.history()) {
        if(!entry.memoryWrite) continue;
        const auto& [where,byte]=*entry.memoryWrite;
        rows<<QString("%1  [%2]  %3").arg(entry.tick,4,10,QLatin1Char('0')).arg(hx(where,4),q(byte.hex()));
    }
    updateLog(ramHistory_,rows.join('\n'));
}
void Workbench::refreshDebugger()
{
    const auto& s=machine_.state();
    const auto& history=machine_.history();
    const QSignalBlocker block(debugEvents_);
    debugEvents_->clear();
    for(const auto& point:history) {
        debugEvents_->addItem(QString("%1    %2    BUS %3    UA %4")
            .arg(point.tick,5,10,QLatin1Char('0')).arg(q(point.event),q(point.bus.hex()),hx(point.microAddress)));
    }
    debugEvents_->setCurrentRow(static_cast<int>(machine_.cursor()));
    debugEvents_->scrollToItem(debugEvents_->currentItem());
    QStringList enabled;
    constexpr std::array lowActive{S::ALUB,S::SWB,S::AR,S::CE,S::B299};
    for(int i=0;i<static_cast<int>(S::Count);++i) {
        const auto id=static_cast<S>(i);
        const bool activeLow=std::find(lowActive.begin(),lowActive.end(),id)!=lowActive.end();
        if(s.signal(id)!=activeLow) enabled<<q(switchName(id))+(activeLow?"=0":"=1");
    }
    auto details=QStringLiteral("时钟  %1%2\n微地址  %3H    后继  %4H\n微指令  %5H\n\n"
                               "PC  %6    IR  %7    AR  %8\nDR1  %9    DR2  %10\nDR3  %11    DR4  %12\n"
                               "R0  %13    R1  %14    R2  %15\n\n"
                               "内部总线  %16\n活动驱动  %17\n争用位掩码  %18H\n"
                               "外部总线  %19\nRAM[%20]  %21\n\n有效控制  %22")
        .arg(q(clockName(s.phase)),s.rising?" ↑":" ↓",hx(s.microAddress),hx(s.nextAddress),hx(s.instruction,6),
             q(s.pc().hex()),q(s.ir.q.hex()),q(s.address.q.hex()),q(s.dr[0].q.hex()))
        .arg(q(s.dr[1].q.hex()),q(s.dr[2].q.hex()),q(s.dr[3].q.hex()),q(s.r[0].q.hex()),q(s.r[1].q.hex()),
             q(s.r[2].q.hex()),q(s.bus.value.binary()),drivers(s),hx(s.bus.contention),q(s.external.value.binary()),
             s.address.q.valid()?hx(s.ramAddress(),4):QString("XXXX"),
             s.address.q.valid()?q(s.ram.peek(s.ramAddress()).hex()):QString("XX"),enabled.join(", "));
    debuggerStatus_->setText(details);
}
void Workbench::loadImage(bool raw)
{
    timer_.stop();
    configure(machine_,Experiment::Controller);
    machine_.install(raw?manualProgram():teachingProgram());
    programLabel_=raw?QStringLiteral("指导书原表 6.2"):QStringLiteral("表 6.2 校订示例");
    setMessage(raw?QStringLiteral("已加载 00H–18H 原表。0DH 保留原 WE=0。"):
                     QStringLiteral("已加载示例 RAM 和校订微码。F7 可逐条执行。"));
    refresh();
}
void Workbench::importFile()
{
    const auto path=QFileDialog::getOpenFileName(this,QStringLiteral("导入微码和 RAM"),{},QStringLiteral("微码文本 (*.txt);;所有文件 (*)"));
    if(path.isEmpty()) return;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)||file.size()>1024*1024) {
        keepDialogLocal(this,QStringLiteral("无法导入"),QStringLiteral("请检查文件可读性，微码文本上限为 1 MB。"));return;
    }
    const auto parsed=loadMicrocode(file.readAll().toStdString());
    if(!parsed) {
        keepDialogLocal(this,QStringLiteral("格式错误"),QStringLiteral("第 %1 行 · %2").arg(parsed.errorLine).arg(q(parsed.error)));return;
    }
    timer_.stop();
    if(!machine_.install(parsed.image)) {
        keepDialogLocal(this,QStringLiteral("地址超出配置"),QStringLiteral("如需导入 0100H 以上的 RAM，请在存储器页切换到 8 KB。"));return;
    }
    programLabel_=QFileInfo(path).fileName();
    setMessage(QStringLiteral("已导入 %1 条 ROM 记录及 %2 条 RAM 记录")
        .arg(parsed.image.rom.size()).arg(parsed.image.ram.size()));
    refresh();
}
void Workbench::exportFile()
{
    const auto program=machine_.program();
    if(program.ram.empty()&&program.rom.empty()) {setMessage(QStringLiteral("当前没有可导出的记录"));return;}
    const auto path=QFileDialog::getSaveFileName(this,QStringLiteral("导出微码和 RAM"),"C8JH_Microcode.txt","TXT (*.txt)");
    if(path.isEmpty()) return;
    QSaveFile file(path);
    const auto bytes=QByteArray::fromStdString(saveMicrocode(program));
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit()) {
        setMessage(QStringLiteral("写入文件失败"));return;
    }
    setMessage(QStringLiteral("已导出微码和已知 RAM 记录"));
}
void Workbench::exportWaveform()
{
    const auto path=QFileDialog::getSaveFileName(this,QStringLiteral("导出逻辑分析记录"),"C8JH_Logic_Trace.csv","CSV (*.csv)");
    if(path.isEmpty()) return;
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)) {setMessage(QStringLiteral("无法写入 CSV"));return;}
    QTextStream out(&file);
    constexpr std::array clockLanes{Clock::SP,Clock::TS1,Clock::TS2,Clock::TS3,Clock::TS4,Clock::T1,Clock::T2,Clock::T3,Clock::T4};
    constexpr std::array switchLanes{S::CN,S::AR,S::ALUB,S::SWB,S::LDDR1,S::LDDR2,S::LDDR3,S::LDDR4};
    out<<"tick,phase,high,SP,TS1,TS2,TS3,TS4,T1,T2,T3,T4,CY,ZI,CN,AR,ALUB,SWB,LDDR1,LDDR2,LDDR3,LDDR4,BUSD,ADDR,UA,contention\n";
    for(const auto& event:machine_.history()) {
        out<<event.tick<<','<<q(clockName(event.phase))<<','<<event.rising;
        for(const auto clock:clockLanes) out<<','<<(event.rising&&event.phase==clock);
        out<<','<<levelName(event.cy)<<','<<levelName(event.zi);
        for(const auto control:switchLanes) out<<','<<event.controls[static_cast<std::size_t>(control)];
        out<<','<<q(event.bus.binary())<<','<<q(event.address.binary())<<','<<hx(event.microAddress)<<','<<hx(event.contention)<<'\n';
    }
    out.flush();
    setMessage(out.status()==QTextStream::Ok&&file.commit()?QStringLiteral("已导出当前事件缓存"):
                  QStringLiteral("CSV 写入失败"));
}
void Workbench::openHelp()
{
    pauseDemo();
    if (!helpWindow_) helpWindow_=makeHelpWindow(this);
    helpWindow_->show();
    helpWindow_->raise();
    helpWindow_->activateWindow();
}

void Workbench::openManual()
{
    const auto app=QCoreApplication::applicationDirPath();
    for(const QString& relative:{"../references/manuals/C8JH_Experiment_Manual.pdf","../Resources/C8JH_Experiment_Manual.pdf","C8JH_Experiment_Manual.pdf"}) {
        const QFileInfo file(QDir(app).filePath(relative));
        if(file.isFile() && QDesktopServices::openUrl(QUrl::fromLocalFile(file.absoluteFilePath()))) return;
    }
    keepDialogLocal(this,QStringLiteral("实验指导书"),
        QStringLiteral("请在完整项目的 references/manuals 目录打开 C8JH_Experiment_Manual.pdf。"));
}
int Workbench::smokeTest(const QString& directory)
{
    if(!QDir().mkpath(directory)) return 2;
    const QDir dest(directory);
    QApplication::processEvents();
    if(!grab().save(dest.filePath("Board_Startup.png"))) return 5;
    const auto mouseEvent=[&](QEvent::Type type,QPointF pos,Qt::MouseButton button,Qt::MouseButtons held){
        QMouseEvent event(type,pos,board_->mapToGlobal(pos.toPoint()),button,held,Qt::NoModifier);
        QApplication::sendEvent(board_,&event);
    };
    const auto click=[&](QPointF boardPoint){
        const QPointF pos=board_->displayPoint(boardPoint);
        mouseEvent(QEvent::MouseButtonPress,pos,Qt::LeftButton,Qt::LeftButton);
        mouseEvent(QEvent::MouseButtonRelease,pos,Qt::LeftButton,Qt::NoButton);
        QApplication::processEvents();
    };
    const auto rotaryPatch=[&](QPointF boardPoint){
        const auto capture=board_->grab();
        const auto scale=capture.devicePixelRatio();
        const auto topLeft=board_->displayPoint(boardPoint-QPointF(18,18))*scale;
        const auto bottomRight=board_->displayPoint(boardPoint+QPointF(18,18))*scale;
        return capture.toImage().copy(QRect(topLeft,bottomRight));
    };
    const auto wheelOnDial=[&](QPoint center,int delta){
        QWheelEvent wheel(center,board_->mapToGlobal(center),QPoint{},QPoint(0,delta),
                          Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(board_,&wheel);
    };
    const auto dragDial=[&](QPoint from,QPoint to){
        mouseEvent(QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);
        mouseEvent(QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);
        mouseEvent(QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);
    };
    for (const auto& dial : panel::dials) {
        const auto center=board_->displayPoint(dial.center);
        mouseEvent(QEvent::MouseMove,center,Qt::NoButton,Qt::NoButton);
        const auto originalPosition=rotaryPatch(dial.center);
        wheelOnDial(center,120);
        if(board_->displayPoint(dial.center)!=center || rotaryPatch(dial.center)==originalPosition) return 18;
        wheelOnDial(center,-120);
        if(rotaryPatch(dial.center)!=originalPosition) return 18;
        dragDial(center,center-QPoint(0,12));
        if(rotaryPatch(dial.center)==originalPosition || !notice_->text().startsWith(q(dial.name))) return 18;
        dragDial(center,center+QPoint(0,12));
        const auto edge=board_->displayPoint(dial.center+QPointF(20,0));
        const auto rotated=board_->displayPoint(dial.center+QPointF(17,10));
        dragDial(edge,rotated);
        if(rotaryPatch(dial.center)==originalPosition) return 18;
        dragDial(rotated,edge);
        if(rotaryPatch(dial.center)!=originalPosition) return 18;
    }

    const auto lightLevel=[&](QPointF boardPoint){
        const auto capture=board_->grab();
        const auto pixel=board_->displayPoint(boardPoint)*capture.devicePixelRatio();
        return qGray(capture.toImage().pixel(pixel));
    };
    const auto useButton=[](QWidget* owner,const QString& title){
        for (auto* b:owner->findChildren<QPushButton*>()) {
            if ((b->text()==title || (b->text().isEmpty() && b->accessibleName()==title)) &&
                b->isVisible() && b->isEnabled()) { b->click(); return true; }
        }
        return false;
    };
    const Machine fresh;
    const auto atStartup=[&](int page=0,int experiment=0){
        const auto& s=machine_.state();
        const auto& initial=fresh.state();
        return s.panel.none() && !s.kd && !s.uaSwitch && !s.mkSwitch && s.power &&
            s.mode==initial.mode && s.phase==Clock::None && s.clockHigh.none() &&
            s.control==initial.control && s.bus.value==initial.bus.value &&
            s.dr[0].q==initial.dr[0].q && s.r[0].q==initial.r[0].q && s.pc()==initial.pc() &&
            s.output.q==initial.output.q && s.ir.q==initial.ir.q && s.address.q==initial.address.q &&
            !s.microAddress && !s.instruction && s.ramSet.none() && s.romSet.none() &&
            s.ram.peek(0x44)==initial.ram.peek(0x44) && s.rom(0)==initial.rom(0) &&
            !s.highAddress && s.profile.ramSize==initial.profile.ramSize &&
            s.wiring.ja==initial.wiring.ja && s.wiring.j==initial.wiring.j &&
            s.wiring.ribbon && !s.wiring.highRibbon && !s.wiring.cpldEnabled && !s.wiring.peripheralEnabled &&
            machine_.history().size()==1 && machine_.history().front().tick==0 && machine_.cursor()==0 &&
            !timer_.isActive() && !chipDialog_ && !selectedChip_ && !pathProbe_ && programLabel_.isEmpty() &&
            page_==page && stack_->currentIndex()==page && navigation_[page]->isChecked() &&
            selectedExperiment_==experiment && nextGuideStep_==0 && !demoTimer_.isActive() && guideHistory_->count()==0;
    };
    if (!atStartup() || machine_.state().wiring.ja[2] || machine_.state().bus.value!=Byte::from(0) ||
        machine_.state().bus.contention) return 40;

    const auto lamp0=panel::busLamp(0);
    const auto dark=lightLevel(lamp0);
    click(lamp0);
    if (!selectedChip_ || selectedChip_->busBit!=0 || !chipValues_->text().contains("低电平")) return 45;
    click(panel::jaJumpers[2].second.label.center());
    if (machine_.state().bus.contention!=1 || !chipValues_->text().contains("总线争用") ||
        busStatus_->text().contains("争用") || std::abs(lightLevel(lamp0)-dark)>10) return 45;
    if(!chipDialog_->grab().save(dest.filePath("LZD0_Inspector.png"))) return 5;
    click(panel::jaJumpers[2].first.label.center());
    click(panel::controls[1].slide);
    click(panel::controls[3].slide);
    click({443,533}); // KD0 drives BUSD0 through the EXJ1–BUS3 ribbon.
    if (machine_.state().bus.value!=Byte::from(1) || !chipValues_->text().contains("高电平") ||
        lightLevel(lamp0)-dark<40) return 45;
    click(panel::externalPorts[0]);
    if (machine_.state().bus.value.bit(0)!=Level::Z || !chipValues_->text().contains("高阻") ||
        lightLevel(lamp0)>dark+10) return 45;
    if (!useButton(chipDialog_,QStringLiteral("在数据通路中查看")) || page_!=2 || pathProbe_!=Probe::Internal) return 45;
    changePage(0);
    if (!useButton(centralWidget(),QStringLiteral("重置实验机"))) return 42;
    QApplication::processEvents();
    if (!atStartup()) return 43;

    click(panel::startLever);
    if (timer_.isActive() || machine_.history().size()!=1 || !notice_->text().contains("运行控制")) return 48;
    click(panel::runSlides[0]);
    const auto beforeStep=machine_.history().back().tick;
    click(panel::startLever);
    if (timer_.isActive() || machine_.history().back().tick<=beforeStep) return 48;
    power_->click();
    const auto afterPowerOff=machine_.history().back().tick;
    click(panel::startLever);
    if (timer_.isActive() || machine_.history().back().tick!=afterPowerOff || !notice_->text().contains("接通电源")) return 48;
    power_->click();
    if (timer_.isActive()) return 48;
    click(panel::runSlides[0]);

    const auto finishDemo=[this]{
        while (nextGuideStep_<int(plan_.size())) applyStep();
    };
    changePage(1);
    selectExperiment(static_cast<int>(Experiment::Controller));
    finishDemo();
    changePage(0);
    machine_.selectRAM(8192);
    machine_.deposit(0x444,Byte::from(0xab));
    machine_.setHighAddress(4);
    machine_.setPanelAddress(0x12);
    machine_.setPanelWord(0x654321);
    click(panel::extensionSlides[0]);
    click(panel::chipSites().front().bounds.center());
    click(panel::runSlides[0]);
    click(panel::runSlides[1]);
    if (timer_.isActive()) return 48;
    click(panel::startLever);
    if (!timer_.isActive() || !footer_->text().contains("连续运行") ||
        !chipDialog_ || machine_.state().romSet.none() || machine_.state().ramSet.none() || !nextGuideStep_) return 41;
    for (int attempt=0;attempt<2;++attempt) {
        if (!useButton(centralWidget(),QStringLiteral("重置实验机"))) return 42;
        QApplication::processEvents();
        if (!atStartup()) return 43;
    }
    navigation_[1]->click();
    experiments_->setCurrentIndex(3);
    variants_->setCurrentIndex(6);
    playDemo_->click();
    if (!demoTimer_.isActive() || !useButton(centralWidget(),QStringLiteral("重置实验机"))) return 54;
    QApplication::processEvents();
    if (!atStartup(1,3) || variants_->currentIndex()!=6 || !guideBoard_->isVisible()) return 54;
    if (!grab().save(dest.filePath("Experiment_Reset.png"))) return 5;
    experiments_->setCurrentIndex(0);
    if (!useButton(centralWidget(),QStringLiteral("在硬件面板检查")) || page_!=0) return 54;
    QApplication::processEvents();

    const auto findTool=[&](const QString& name) -> QPushButton* {
        for (auto* item:stack_->widget(0)->findChildren<QPushButton*>("boardTool"))
            if (item->accessibleName()==name && item->text().isEmpty() && !item->icon().isNull()) return item;
        return nullptr;
    };
    auto* pointerTool=findTool(QStringLiteral("操作面板"));
    auto* markerTool=findTool(QStringLiteral("记号笔"));
    auto* eraserTool=findTool(QStringLiteral("橡皮擦"));
    auto* undoTool=findTool(QStringLiteral("撤销标注"));
    auto* enlarge=findTool(QStringLiteral("放大"));
    auto* fitTool=findTool(QStringLiteral("适应窗口"));
    if (!pointerTool || !markerTool || !eraserTool || !undoTool || !enlarge || !fitTool ||
        !pointerTool->isChecked() || undoTool->isEnabled()) return 49;
    const QPointF markedPoint(443,533);
    const auto marked=[&](QPointF point) {
        const auto capture=board_->grab();
        const auto pixel=board_->displayPoint(point)*capture.devicePixelRatio();
        const auto color=capture.toImage().pixelColor(pixel);
        return color.red()>210 && color.green()>168 && color.blue()<120;
    };
    const auto historyBeforeMark=machine_.history().size();
    markerTool->click();
    dragDial(board_->displayPoint({410,533}),board_->displayPoint({454,533}));
    if (!undoTool->isEnabled() || !marked(markedPoint) || machine_.state().kd ||
        machine_.history().size()!=historyBeforeMark) return 49;
    enlarge->click();
    if (!marked(markedPoint)) return 49;
    fitTool->click();
    eraserTool->click();
    click(markedPoint);
    if (marked(markedPoint) || !marked({415,533})) return 49;
    undoTool->click();
    if (!marked(markedPoint)) return 49;
    undoTool->click();
    if (marked(markedPoint) || undoTool->isEnabled()) return 49;
    pointerTool->click();
    if (!pointerTool->isChecked() || markerTool->isChecked() || eraserTool->isChecked()) return 49;

    for (std::size_t i=0;i<panel::extensionSlides.size();++i) {
        const auto oldLevel=lightLevel(panel::extensionLamps[i]);
        click(panel::extensionSlides[i]);
        if (lightLevel(panel::extensionLamps[i])-oldLevel<40) return 20;
        const auto& w=machine_.state().wiring;
        if (!(i==0?w.cpldEnabled:w.peripheralEnabled)) return 20;
        power_->click();
        if (lightLevel(panel::extensionLamps[i])>oldLevel+10 || power_->icon().isNull() ||
            !power_->text().isEmpty() || power_->isChecked() || power_->accessibleName()!=QStringLiteral("电源关闭")) return 20;
        power_->click();
        if (lightLevel(panel::extensionLamps[i])-oldLevel<40 || !power_->isChecked() ||
            power_->accessibleName()!=QStringLiteral("电源接通")) return 20;
        click(panel::extensionSlides[i]);
    }
    const auto savedWiring=machine_.state().wiring;
    for (std::size_t i=0;i<panel::jaJumpers.size();++i) {
        const auto& jumper=panel::jaJumpers[i];
        if (jumper.center.isNull()) continue;
        const bool old=machine_.state().wiring.ja[i];
        click(jumper.center);
        if (machine_.state().wiring.ja[i]==old) return 30;
        click(jumper.first.label.center());
        if (machine_.state().wiring.ja[i]!=jumper.firstValue || !notice_->text().contains(q(jumper.first.text))) return 44;
        click(jumper.second.label.center());
        if (machine_.state().wiring.ja[i]==jumper.firstValue || !notice_->text().contains(q(jumper.second.text))) return 44;
        if (machine_.state().wiring.ja[i]!=old) click(jumper.center);
    }
    for (std::size_t i=0;i<panel::jPositions.size();++i) {
        const bool old=machine_.state().wiring.j[i];
        click(panel::jPositions[i]);
        if (machine_.state().wiring.j[i]==old) return 30;
        click(panel::jPositions[i]);
    }
    machine_.setMode(Mode::Manual); machine_.setWiring(savedWiring);
    for (const auto& [pos,signal]:std::array{
             std::pair{QPointF(757,102),Switch::LDDR4},std::pair{QPointF(796,102),Switch::LDDR3},
             std::pair{panel::runSlides[2],Switch::SWC},std::pair{panel::runSlides[3],Switch::SWA}}) {
        const bool old=machine_.state().switchValue(signal);
        click(pos);
        if (machine_.state().switchValue(signal)==old) return 30;
        click(pos);
    }
    auto* sidebarToggle=stack_->currentWidget()->findChild<QPushButton*>("panelSidebarToggle");
    auto* monitor=stack_->currentWidget()->findChild<QScrollArea*>("panelMonitor");
    if (!sidebarToggle || !monitor || !monitor->isVisible() || !sidebarToggle->isChecked()) return 32;
    const auto expandedWidth=board_->width();
    const auto monitorIconPosition=sidebarToggle->mapToGlobal(QPoint{});
    sidebarToggle->click();
    QApplication::processEvents();
    if (monitor->isVisible() || !sidebarToggle->isVisible() || !sidebarToggle->text().isEmpty() ||
        sidebarToggle->accessibleName()!=QStringLiteral("展开工作台") || sidebarToggle->icon().isNull() ||
        sidebarToggle->mapToGlobal(QPoint{})!=monitorIconPosition || board_->width()<=expandedWidth) return 32;
    const auto showHint=[&](QPushButton* item,const QString& fileName={}) {
        auto* hint=item->window()->findChild<QFrame*>("hoverHint");
        if (!hint) return false;
        const auto local=item->rect().center();
        const auto global=item->mapToGlobal(local);
        QEnterEvent enter(local,item->window()->mapFromGlobal(global),global);
        QApplication::sendEvent(item,&enter);
        if (hint->isVisible()) return false;
        QEventLoop hoverDelay;
        QTimer::singleShot(525,Qt::PreciseTimer,&hoverDelay,&QEventLoop::quit);
        hoverDelay.exec();
        if (hint->isVisible()) return false;
        QTimer::singleShot(210,Qt::PreciseTimer,&hoverDelay,&QEventLoop::quit);
        hoverDelay.exec();
        const auto labels=hint->findChildren<QLabel*>();
        const bool shown=hint->isVisible() && labels.size()==2 && labels[0]->text()==item->accessibleName() &&
            labels[1]->text()==item->accessibleDescription();
        const bool captured=!shown || fileName.isEmpty() || hint->grab().save(dest.filePath(fileName));
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(item,&leave);
        return shown && captured && !hint->isVisible();
    };
    if (!showHint(navigation_[2],"Navigation_Hint_2.png") || !showHint(markerTool,"Marker_Hint.png") ||
        !showHint(sidebarToggle) || !showHint(power_)) return 46;
    auto* resetIcon=centralWidget()->findChild<QPushButton*>("resetMachine");
    if (!resetIcon || !resetIcon->text().isEmpty() || resetIcon->icon().isNull() ||
        !showHint(resetIcon,"Reset_Hint.png")) return 46;
    navigation_[1]->click();
    QApplication::processEvents();
    variants_->showPopup();
    QApplication::processEvents();
    auto* options=variants_->view();
    if (!options->isVisible() || !options->window()->grab().save(dest.filePath("Experiment_Options.png"))) return 47;
    QKeyEvent down(QEvent::KeyPress,Qt::Key_Down,Qt::NoModifier);
    QKeyEvent enter(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
    QApplication::sendEvent(options,&down);
    QApplication::sendEvent(options,&enter);
    if (variants_->currentIndex()!=1 || options->isVisible()) return 47;
    variants_->setCurrentIndex(0);
    navigation_[0]->click();
    QApplication::processEvents();
    const auto beforeNav=board_->width();
    auto* navToggle=centralWidget()->findChild<QPushButton*>("navToggle");
    if (!navToggle || !navToggle->isChecked()) return 32;
    const auto togglePosition=navToggle->mapToGlobal(QPoint{});
    navToggle->click();
    QApplication::processEvents();
    if (!navigation_[0]->text().isEmpty() || !navToggle->isVisible() || board_->width()<=beforeNav ||
        !navToggle->text().isEmpty() || navToggle->accessibleName()!=QStringLiteral("展开导航栏") ||
        navToggle->icon().isNull() || navToggle->mapToGlobal(QPoint{})!=togglePosition) return 32;
    if (!showHint(navigation_[0],"Navigation_Hint_0.png") || !showHint(navToggle)) return 46;
    navigation_[2]->click();
    if (page_!=2 || sidebarToggle->isVisible() || !notice_->text().isEmpty()) return 32;
    navigation_[0]->click();
    if (!grab().save(dest.filePath("Board_Sidebar_Collapsed.png"))) return 5;
    navToggle->click();
    QApplication::processEvents();
    if (board_->width()!=beforeNav || navigation_[0]->text().isEmpty()) return 32;
    const auto boardExtent=board_->size();
    const auto tickBefore=machine_.history().back().tick;
    for (const auto& site:panel::chipSites()) {
        click(site.bounds.center());
        if (!selectedChip_ || selectedChip_->bounds!=site.bounds || !chipDialog_->isVisible() ||
            !chipDialog_->isWindow() || chipDialog_->isModal() || chipModel_->text()!=site.name.simplified() ||
            chipValues_->text().isEmpty() || chipExplanation_->text().isEmpty()) {
            qWarning()<<"Chip hit test failed"<<site.name; return 21;
        }
    }
    if (machine_.history().back().tick!=tickBefore) return 21;
    click({400,384}); // U51 follows the actual KD input.
    machine_.setInput(0xa6); refresh();
    if (!chipValues_->text().contains("A6")) return 21;
    machine_.setInput(0); refresh();
    if (!useButton(chipDialog_,QStringLiteral("在数据通路中查看")) || page_!=2 ||
        pathProbe_!=Probe::Input || !nodeInfo_->text().contains("KD 00") || selectedChip_ || chipDialog_->isVisible()) return 22;
    changePage(0);
    QApplication::processEvents();
    if (board_->size()!=boardExtent || sidebarToggle->isChecked()) return 33;
    sidebarToggle->click();
    QApplication::processEvents();
    if (!monitor->isVisible() || !sidebarToggle->isChecked() || board_->width()!=expandedWidth) return 33;
    click({400,384});
    click({443,533});
    if (!chipValues_->text().contains("01") || !chipDialog_->isVisible() || machine_.state().kd!=1) return 34;
    click({443,533});
    QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
    QApplication::sendEvent(chipDialog_,&escape);
    if (selectedChip_ || chipDialog_->isVisible()) return 35;
    click({400,384});
    chipDialog_->close();
    if (selectedChip_ || chipDialog_->isVisible()) return 36;
    eventHistory_->click();
    if (latestEvents_->text().count('\n')!=4) return 37;
    eventHistory_->click();
    if (latestEvents_->text().contains('\n')) return 38;

    mouseEvent(QEvent::MouseMove,board_->displayPoint(panel::projectLinkArea.center()),Qt::NoButton,Qt::NoButton);
    const QUrl readme(q(panel::projectReadme));
    if (board_->cursor().shape()!=Qt::PointingHandCursor || readme.host()!="github.com" ||
        !readme.path().endsWith("/blob/main/README.md") || !board_->toolTip().contains("GitHub")) return 23;

    for (std::size_t i=0;i<panel::kdSwitches.size();++i) {
        const auto old=machine_.state().kd;
        click({panel::kdSwitches[i],533});
        if (machine_.state().kd!=(old^(0x80u>>i))) return 24;
        click({panel::kdSwitches[i],533});
    }
    for (std::size_t i=0;i<panel::uaSwitches.size();++i) {
        const auto old=machine_.state().uaSwitch;
        click({panel::uaSwitches[i],976});
        if (machine_.state().uaSwitch!=(old^(0x20u>>i))) return 24;
        click({panel::uaSwitches[i],976});
    }
    for (std::size_t i=0;i<panel::microSwitches.size();++i) {
        const auto old=machine_.state().mkSwitch;
        const QPointF pos(panel::microSwitches[i],975-i*.12);
        click(pos);
        if (machine_.state().mkSwitch!=(old^(0x800000u>>i))) return 24;
        click(pos);
    }
    const auto originalWiring=machine_.state().wiring;
    for (const auto mode : {Mode::Manual,Mode::Run}) {
        machine_.setMode(mode);
        for (const auto& control : panel::controls) {
            const bool before=machine_.state().switchValue(control.signal);
            const int initial=lightLevel(control.lamp());
            click(control.slide);
            const int toggled=lightLevel(control.lamp());
            if(machine_.state().switchValue(control.signal)==before) return 19;
            if(before ? initial-toggled<40 : toggled-initial<40) return 19;
            click(control.slide);
        }
    }
    machine_.setMode(Mode::Manual);
    machine_.setWiring(originalWiring);

    const auto original=machine_.state().kd;
    click({296,533});
    if(machine_.state().kd!=(original^0x80)) return 3;
    click({296,533});
    const auto address=machine_.state().uaSwitch;
    click({304,976});
    if(machine_.state().uaSwitch!=(address^0x20) || machine_.state().switchValue(Switch::S3)!=bool((address^0x20)&0x20)) return 7;
    click({304,976});
    const auto word=machine_.state().mkSwitch;
    click({938,973});
    if(machine_.state().mkSwitch!=(word^1)) return 8;
    click({461,72});
    if(machine_.state().wiring.ribbon) return 9;
    click({462,99});
    click({635,103});
    if(!machine_.state().wiring.ribbon || machine_.state().wiring.externalSocket!=1 ||
       machine_.state().wiring.internalSocket!=0) return 9;
    click({883,210});
    click({419,169});
    if(!machine_.state().wiring.highRibbon || machine_.state().wiring.highSocket!=0) return 10;
    click({419,169});
    const bool pulse=machine_.state().wiring.j[3];
    click({1307,530});
    if(machine_.state().wiring.j[3]==pulse) return 11;
    click({1307,530});
    click(panel::runSlides[0]);
    click({1116,949});
    if(machine_.state().mode!=Mode::Write) return 12;
    click({990,961});
    if(machine_.state().rom(address)!=(word^1)) return 12;
    click({1116,968});
    click({990,961});
    if(machine_.state().mode!=Mode::Read || machine_.state().instruction!=(word^1)) return 12;
    applyGuideStep(machine_,Experiment::Alu8,0);
    machine_.setInput(0xa5);
    machine_.setSwitch(Switch::SWB,false);
    click({1009,194});
    click({1174,194});
    click({1073,960});
    if(machine_.state().pc()!=Byte::from(1) || machine_.state().output.q!=Byte::from(0xa5)) return 13;
    click({1050,194});
    if(!machine_.state().bus.contention) return 13;
    applyGuideStep(machine_,Experiment::Alu8,0);
    applyGuideStep(machine_,Experiment::Alu8,1);
    applyGuideStep(machine_,Experiment::Alu8,2);
    refresh();
    if(!board_->grab().save(dest.filePath("Physical_Panel.png"))) return 5;
    click({820,578});
    if(!chipDialog_->grab().save(dest.filePath("Chip_Inspector.png"))) return 5;
    if(!useButton(chipDialog_,QStringLiteral("关闭")) || chipDialog_->isVisible()) return 39;
    click(panel::runSlides[1]);
    if (timer_.isActive()) return 16;
    const auto beforeRun=machine_.history().back().tick;
    click(panel::startLever);
    if(!timer_.isActive()) return 16;
    QEventLoop runWindow;
    QTimer::singleShot(timer_.interval()*2+70,&runWindow,&QEventLoop::quit);
    runWindow.exec();
    if(machine_.history().back().tick<=beforeRun) return 16;
    click(panel::runSlides[1]);
    if (timer_.isActive() || footer_->text().contains("连续运行")) return 16;
    click(panel::runSlides[1]);
    if (timer_.isActive()) return 16;
    click(panel::startLever);
    if (!timer_.isActive()) return 16;
    click(panel::runSlides[0]);
    if (timer_.isActive()) return 16;
    click(panel::runSlides[0]);
    click(panel::runSlides[1]);
    const std::array names{"Board","Experiments","Data_Path","Microcode","Memory","Logic_Analyzer","Debugger"};
    for(int i=0;i<7;++i) {
        changePage(i);
        if (power_->isVisible()!=(i<2) || resetIcon->isVisible()!=(i<2)) return 54;
        if (i==1) {
            selectExperiment(0);
            bool readable=false;
            QTimer::singleShot(50,this,[&]{
                auto* notes=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!notes) return;
                const auto* path=notes->findChild<QLabel*>("diagram");
                const auto capture=notes->grab();
                readable=path && path->text()==q(guide(Experiment::Alu8).diagram) &&
                    capture.toImage().pixelColor(6,6).lightness()>230 &&
                    capture.save(dest.filePath("Experiment_Wiring.png"));
                notes->accept();
            });
            if (!useButton(centralWidget(),QStringLiteral("接线与原理")) || !readable) return 55;
            playDemo_->click();
            if (!demoTimer_.isActive() || nextGuideStep_!=1) return 52;
            demoSpeed_->setCurrentIndex(2);
            QEventLoop playback;
            connect(&demoTimer_,&QTimer::timeout,&playback,&QEventLoop::quit);
            QTimer::singleShot(2200,&playback,&QEventLoop::quit);
            playback.exec();
            if (nextGuideStep_!=2) return 52;
            playDemo_->click();
            demoSpeed_->setCurrentIndex(1);
            previousStep_->click();
            if (demoTimer_.isActive() || !nextStep_->isEnabled()) return 52;
            previousStep_->click();
            if (nextGuideStep_!=0 || guideHistory_->count()!=0) return 52;
            if (!grab().save(dest.filePath("Experiment_Ready.png"))) return 5;
            while (nextGuideStep_<int(plan_.size()) && plan_[nextGuideStep_].action.op!=GuideOp::Pulse)
                nextStep_->click();
            nextStep_->click();
            if (!pressTimer_.isActive() || machine_.state().dr[0].q!=Byte::from(0x35)) return 52;
            QApplication::processEvents();
            if (!grab().save(dest.filePath("Experiment_Pulse.png"))) return 5;
            previousStep_->click();
            if (machine_.state().dr[0].q==Byte::from(0x35)) return 52;
            playDemo_->click();
            changePage(0);
            if (demoTimer_.isActive()) return 52;
            changePage(1);
            finishDemo();
            if (!observe(machine_,Experiment::Alu8).match) return 52;
        }
        if(i==2) {
            QApplication::processEvents();
            if (dataPath_->grab().isNull()) return 25;
            const auto scale=std::min(dataPath_->width()/1000.,dataPath_->height()/530.);
            const auto pos=QPointF(dataPath_->width()/2.,dataPath_->height()/2.)+
                           (QPointF(176,155)-QPointF(500,265))*scale;
            QMouseEvent ev(QEvent::MouseButtonPress,pos,dataPath_->mapToGlobal(pos.toPoint()),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(dataPath_,&ev);
            if(pathProbe_!=Probe::Ram || !nodeInfo_->text().contains("6264")) return 25;
            const auto wiring=machine_.state().wiring;
            const auto kd=machine_.state().kd;
            const auto swb=machine_.state().switchValue(Switch::SWB);
            const auto pcb=machine_.state().switchValue(Switch::PCB);
            const auto alub=machine_.state().switchValue(Switch::ALUB);
            machine_.setSwitch(Switch::ALUB,true);
            machine_.setSwitch(Switch::PCB,true);
            machine_.setSwitch(Switch::SWB,false);
            machine_.setInput(0xff);
            auto separate=wiring; separate.ribbon=false; machine_.setWiring(separate);
            dataPath_->selectProbe(Probe::External);
            if(!nodeInfo_->text().contains("FF") || !nodeInfo_->text().contains("KD")) return 31;
            dataPath_->selectProbe(Probe::Internal);
            if(!nodeInfo_->text().contains("高阻 Z")) return 31;
            machine_.setWiring(wiring);
            machine_.setSwitch(Switch::PCB,false); refresh();
            if(!machine_.state().bus.contention || !nodeInfo_->text().contains("争用位")) return 31;
            machine_.setSwitch(Switch::PCB,pcb); machine_.setSwitch(Switch::SWB,swb);
            machine_.setSwitch(Switch::ALUB,alub); machine_.setInput(kd);
            dataPath_->selectProbe(Probe::Ram);

            const auto tick=machine_.history().back().tick;
            if(!useButton(stack_->currentWidget(),QStringLiteral("执行单步"))) return 40;
            if(machine_.history().back().tick<=tick) return 41;
        }
        if(i==3) {
            romMode_->setCurrentIndex(int(Mode::Write));
            microAddress_->setText("3D"); microHex_->setText("123456"); programButton_->click();
            if(machine_.state().rom(0x3d)!=0x123456) return 26;
            if(!useButton(stack_->currentWidget(),QStringLiteral("读取地址")) || microHex_->text()!="123456") return 26;
            loadImage(false);runStep(true);runStep(true);
        }
        if(i==4) {
            changePage(1);
            selectExperiment(4);
            finishDemo();
            changePage(i);
            if(machine_.state().ram.peek(0x44)!=Byte::from(0x66)) return 4;
            ramProfile_->setCurrentIndex(1);
            ramAddress_->setText("1FFE"); ramData_->setText("5A");
            if(!useButton(stack_->currentWidget(),QStringLiteral("写入")) || machine_.state().ram.peek(0x1ffe)!=Byte::from(0x5a)) return 27;
            ramData_->clear();
            if(!useButton(stack_->currentWidget(),QStringLiteral("读取")) || ramData_->text()!="5A") return 27;
            ramProfile_->setCurrentIndex(0); ramAddress_->setText("0044");
            useButton(stack_->currentWidget(),QStringLiteral("读取"));
        }
        if(i==5) {
            auto tick=machine_.history().back().tick;
            if(!useButton(stack_->currentWidget(),QStringLiteral("发单步")) || machine_.history().back().tick<=tick) return 28;
            waveOffset_->setValue(2);
            const QPointF pos(95,waveform_->height()/2.);
            QMouseEvent ev(QEvent::MouseButtonPress,pos,waveform_->mapToGlobal(pos.toPoint()),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(waveform_,&ev);
            if(machine_.cursor()+1>=machine_.history().size()) return 28;
            waveOffset_->setValue(0);
        }
        if(i==6) {
            useButton(stack_->currentWidget(),QStringLiteral("跳到最新"));
            const auto last=machine_.cursor();
            if(!last || !useButton(stack_->currentWidget(),QStringLiteral("上一个事件")) || machine_.cursor()!=last-1) return 29;
            if(!useButton(stack_->currentWidget(),QStringLiteral("下一个事件")) || machine_.cursor()!=last) return 29;
        }
        QApplication::processEvents();
        if(!grab().save(dest.filePath(QString("%1.png").arg(names[i])))) return 5;
    }
    changePage(0);
    resize(1160,720);
    QApplication::processEvents();
    const auto compactKD=machine_.state().kd;
    click({443,533});
    if(machine_.state().kd!=(compactKD^1)) return 14;
    if(!grab().save(dest.filePath("Board_Compact.png"))) return 5;
    changePage(1);
    selectExperiment(3);
    variants_->setCurrentIndex(6);
    QApplication::processEvents();
    if (!grab().save(dest.filePath("Experiment_Compact.png"))) return 5;
    if (guideDetail_->geometry().bottom()>=guideObjective_->geometry().top()) return 52;
    for (int project=0;project<experiments_->count();++project) {
        experiments_->setCurrentIndex(project);
        for (int variant=0;variant<variants_->count();++variant) {
            variants_->setCurrentIndex(variant);
            playDemo_->click();
            const auto count=int(plan_.size());
            for (int i=1;i<count;++i) {
                if (!demoTimer_.isActive() || nextGuideStep_!=i || completed_.back().cue.regions.isEmpty())
                    return 53;
                applyStep();
            }
            if (demoTimer_.isActive() || guideHistory_->count()!=count ||
                !observe(machine_,static_cast<Experiment>(project),variant).match) return 53;
            QApplication::processEvents();
            if (guideDetail_->geometry().bottom()>=guideObjective_->geometry().top()) return 53;
        }
    }
    changePage(0);
    sidebarToggle->click();
    QApplication::processEvents();
    if (monitor->isVisible() || !sidebarToggle->isVisible()) return 32;
    sidebarToggle->click();
    QApplication::processEvents();
    if (!monitor->isVisible()) return 33;
    resize(1500,930);
    QApplication::processEvents();
    const QPointF anchor=board_->displayPoint({1307,530});
    const QPointF global=board_->mapToGlobal(anchor.toPoint());
    for(int i=0;i<5;++i) {
        QWheelEvent wheel(anchor,global,QPoint{},QPoint(0,120),Qt::NoButton,Qt::NoModifier,
                          Qt::NoScrollPhase,false);
        QApplication::sendEvent(board_,&wheel);
    }
    QApplication::processEvents();
    // The starting point is rounded to a pixel before sending the wheel events.
    const auto drift=board_->displayPoint({1307,530})-anchor.toPoint();
    if(std::abs(drift.x())>1 || std::abs(drift.y())>1) return 15;
    const bool zoomedPulse=machine_.state().wiring.j[3];
    click({1307,530});
    if(machine_.state().wiring.j[3]==zoomedPulse) return 15;
    if(!board_->grab().save(dest.filePath("Board_Zoom.png"))) return 5;

    const QPointF panStart=board_->rect().center();
    const QPoint beforePan=board_->displayPoint({1307,530});
    mouseEvent(QEvent::MouseButtonPress,panStart,Qt::MiddleButton,Qt::MiddleButton);
    std::array<qint64,48> frames{};
    QElapsedTimer duration;
    for(std::size_t i=0;i<frames.size();++i) {
        duration.start();
        mouseEvent(QEvent::MouseMove,panStart+QPointF(i+1,0),Qt::NoButton,Qt::MiddleButton);
        if(board_->grab().isNull()) return 17;
        frames[i]=duration.nsecsElapsed();
    }
    const QPointF panOffset(frames.size(),0);
    mouseEvent(QEvent::MouseButtonRelease,panStart+panOffset,Qt::MiddleButton,Qt::NoButton);
    if(board_->displayPoint({1307,530})-beforePan!=panOffset.toPoint()) return 17;
    std::sort(frames.begin(),frames.end());

    auto* help=centralWidget()->findChild<QPushButton*>("sideLink");
    if (!help || help->accessibleName()!=QStringLiteral("帮助")) return 50;
    help->click();
    QApplication::processEvents();
    if (!helpWindow_ || !helpWindow_->isVisible() || helpWindow_->isModal()) return 50;
    auto* tree=helpWindow_->findChild<QTreeWidget*>("helpLibrary");
    auto* guide=helpWindow_->findChild<QTextBrowser*>("helpGuide");
    auto* rendered=helpWindow_->findChild<QLabel*>("helpPdfPage");
    auto* pageNumber=helpWindow_->findChild<QSpinBox*>();
    auto* jumpMenu=helpWindow_->findChild<QMenu*>("helpJumpMenu");
    const auto tools=helpWindow_->findChildren<QPushButton*>("helpPdfTool");
    if (!tree || !guide || !rendered || !pageNumber || !jumpMenu || tools.size()!=6 ||
        !guide->toPlainText().contains("上电与清零")) return 50;
    for (const auto* tool:tools)
        if (!tool->text().isEmpty() || tool->icon().isNull() || tool->accessibleName().isEmpty()) return 50;
    if (!helpWindow_->grab().save(dest.filePath("Help_Guide.png"))) return 5;
    const auto waitForPdf=[&](qint64 previous){
        QElapsedTimer wait;
        wait.start();
        while (wait.elapsed()<6000) {
            const auto page=rendered->pixmap();
            if (!page.isNull() && page.cacheKey()!=previous && pageNumber->isEnabled()) return true;
            QEventLoop events;
            QTimer::singleShot(25,&events,&QEventLoop::quit);
            events.exec();
        }
        return false;
    };
    int pdfCount=0;
    for (int i=0;i<tree->topLevelItemCount();++i) {
        const auto* group=tree->topLevelItem(i);
        for (int j=0;j<group->childCount();++j) {
            auto* item=group->child(j);
            const auto reference=item->data(0,Qt::UserRole).toString();
            if (reference.contains("Experiment_Manual")) return 50;
            if (!reference.endsWith(".pdf")) continue;
            tree->setCurrentItem(item);
            if (!waitForPdf(0)) return 51;
            ++pdfCount;
            if (reference=="SN74LS245.pdf" && !helpWindow_->grab().save(dest.filePath("Help_Datasheet.png"))) return 5;
        }
    }
    auto* previousPage=tools[0];
    auto* jumpPage=tools[1];
    auto* nextPage=tools[2];
    if (pdfCount<25 || pageNumber->maximum()<2 || previousPage->isEnabled() || pageNumber->isVisible()) return 51;
    if (!showHint(jumpPage,"Help_Page_Hint.png")) return 46;
    const auto firstPage=rendered->pixmap().cacheKey();
    nextPage->click();
    if (!waitForPdf(firstPage) || pageNumber->value()!=2) return 51;
    const auto secondPage=rendered->pixmap().cacheKey();
    previousPage->click();
    if (!waitForPdf(secondPage) || pageNumber->value()!=1) return 51;

    const auto beforeJump=rendered->pixmap().cacheKey();
    jumpPage->click();
    QApplication::processEvents();
    auto* pageEntry=pageNumber->findChild<QLineEdit*>();
    if (!jumpMenu->isVisible() || !pageEntry || !pageEntry->isVisible() || !pageEntry->hasSelectedText()) return 51;
    if (!jumpMenu->grab().save(dest.filePath("Help_Jump.png"))) return 5;
    const auto targetPage=std::min(3,pageNumber->maximum());
    QKeyEvent digit(QEvent::KeyPress,Qt::Key_0+targetPage,Qt::NoModifier,QString::number(targetPage));
    QApplication::sendEvent(pageEntry,&digit);
    if (pageNumber->value()!=1) return 51;
    QKeyEvent confirm(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
    QApplication::sendEvent(pageEntry,&confirm);
    if (jumpMenu->isVisible() || !waitForPdf(beforeJump) || pageNumber->value()!=targetPage ||
        !jumpPage->accessibleDescription().startsWith(QStringLiteral("第 %1 页").arg(targetPage))) return 51;

    const auto fitted=rendered->pixmap();
    tools[4]->click();
    if (!waitForPdf(fitted.cacheKey()) || rendered->pixmap().width()<=fitted.width()) return 51;
    const auto enlarged=rendered->pixmap();
    tools[5]->click();
    if (!waitForPdf(enlarged.cacheKey()) || rendered->pixmap().width()!=fitted.width()) return 51;
    tools[3]->click();
    if (!waitForPdf(rendered->pixmap().cacheKey()) || rendered->pixmap().width()>=fitted.width()) return 51;
    helpWindow_->close();

    QFile measurements(dest.filePath("Board_Render_Timing.txt"));
    if(!measurements.open(QIODevice::WriteOnly|QIODevice::Text)) return 5;
    QTextStream timing(&measurements);
    timing<<"Zoomed pan with synchronous widget capture ("<<frames.size()<<" frames)\n"
        <<"median_ms="<<frames[frames.size()/2]/1e6<<"\n"
        <<"p95_ms="<<frames[frames.size()*95/100]/1e6<<"\n";
    return 0;
}
}
