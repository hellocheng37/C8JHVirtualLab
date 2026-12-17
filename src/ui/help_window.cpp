#include "ui/help_window.hpp"
#include "ui/toolbar_ui.hpp"

#include <QBuffer>
#include <QDesktopServices>
#include <QDialog>
#include <QFile>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPixmap>
#include <QPushButton>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <QtConcurrentRun>

#ifdef Q_OS_WIN
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Data.Pdf.h>
#include <winrt/Windows.Storage.Streams.h>
#elif defined(Q_OS_MACOS)
#include <CoreGraphics/CoreGraphics.h>
#else
#include <QPdfDocument>
#endif

#include <algorithm>
#include <cmath>

namespace c8jh::ui {
namespace {

struct PdfPage {
    QImage image;
    int count{};
};

PdfPage renderPage(const QString& path,int page,int pixels)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const auto data=file.readAll();
#ifdef Q_OS_WIN
    using namespace winrt::Windows::Data::Pdf;
    using namespace winrt::Windows::Storage::Streams;
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        const auto apartment=qScopeGuard([]{winrt::uninit_apartment();});
        InMemoryRandomAccessStream input;
        DataWriter writer(input);
        const auto begin=reinterpret_cast<const uint8_t*>(data.constData());
        writer.WriteBytes(winrt::array_view<const uint8_t>(begin,begin+data.size()));
        writer.StoreAsync().get();
        writer.DetachStream();
        input.Seek(0);
        const auto document=PdfDocument::LoadFromStreamAsync(input).get();
        const auto count=document.PageCount();
        if (page<0 || static_cast<uint32_t>(page)>=count) return {};
        const auto selected=document.GetPage(page);
        PdfPageRenderOptions options;
        options.DestinationWidth(pixels);
        InMemoryRandomAccessStream output;
        selected.RenderToStreamAsync(output,options).get();
        output.Seek(0);
        DataReader reader(output);
        const auto size=static_cast<uint32_t>(output.Size());
        reader.LoadAsync(size).get();
        QByteArray bytes(size,Qt::Uninitialized);
        const auto destination=reinterpret_cast<uint8_t*>(bytes.data());
        reader.ReadBytes(winrt::array_view<uint8_t>(destination,destination+size));
        return {QImage::fromData(bytes),static_cast<int>(count)};
    } catch (const winrt::hresult_error&) {
        return {};
    }
#elif defined(Q_OS_MACOS)
    auto provider=CGDataProviderCreateWithData(nullptr,data.constData(),data.size(),nullptr);
    if (!provider) return {};
    const auto freeProvider=qScopeGuard([&]{CGDataProviderRelease(provider);});
    auto document=CGPDFDocumentCreateWithProvider(provider);
    if (!document) return {};
    const auto freeDocument=qScopeGuard([&]{CGPDFDocumentRelease(document);});
    const auto count=static_cast<int>(CGPDFDocumentGetNumberOfPages(document));
    if (page<0 || page>=count) return {};
    auto selected=CGPDFDocumentGetPage(document,page+1);
    if (!selected) return {};
    auto size=CGPDFPageGetBoxRect(selected,kCGPDFCropBox).size;
    if (CGPDFPageGetRotationAngle(selected)%180) std::swap(size.width,size.height);
    if (size.width<=0 || size.height<=0) return {};
    QImage image(pixels,qRound(pixels*size.height/size.width),QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) return {};
    image.fill(Qt::white);
    auto colors=CGColorSpaceCreateDeviceRGB();
    auto context=CGBitmapContextCreate(image.bits(),image.width(),image.height(),8,image.bytesPerLine(),
        colors,kCGBitmapByteOrder32Host | static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst));
    CGColorSpaceRelease(colors);
    if (!context) return {};
    const auto frame=CGRectMake(0,0,image.width(),image.height());
    CGContextConcatCTM(context,CGPDFPageGetDrawingTransform(selected,kCGPDFCropBox,frame,0,true));
    CGContextDrawPDFPage(context,selected);
    CGContextRelease(context);
    return {std::move(image),count};
#else
    QBuffer input;
    input.setData(data);
    input.open(QIODevice::ReadOnly);
    QPdfDocument document(nullptr);
    document.load(&input);
    const auto size=document.pagePointSize(page);
    if (size.isEmpty()) return {};
    const QSize target(pixels,std::max(1,qRound(pixels*size.height()/size.width())));
    return {document.render(page,target),document.pageCount()};
#endif
}

enum ReferenceRole { FileRole=Qt::UserRole, PublisherRole, SourceRole };

class HelpWindow final : public QDialog {
public:
    explicit HelpWindow(QWidget* owner) : QDialog(owner)
    {
        setObjectName("helpWindow");
        setWindowTitle(QStringLiteral("帮助"));
        resize(1100,800);
        setMinimumSize(780,540);

        auto* columns=new QHBoxLayout(this);
        columns->setContentsMargins(0,0,0,0);
        columns->setSpacing(0);
        auto* sidebar=new QWidget;
        sidebar->setObjectName("helpSidebar");
        sidebar->setFixedWidth(252);
        auto* shelf=new QVBoxLayout(sidebar);
        shelf->setContentsMargins(14,16,14,14);
        auto* find=new QLineEdit;
        find->setPlaceholderText(QStringLiteral("搜索型号或资料"));
        find->setAccessibleName(find->placeholderText());
        shelf->addWidget(find);
        library_=new QTreeWidget;
        library_->setObjectName("helpLibrary");
        library_->setHeaderHidden(true);
        library_->setIndentation(13);
        library_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        library_->setAccessibleName(QStringLiteral("离线资料目录"));
        shelf->addWidget(library_,1);
        columns->addWidget(sidebar);

        auto* reader=new QWidget;
        auto* body=new QVBoxLayout(reader);
        body->setContentsMargins(18,14,18,14);
        body->setSpacing(9);
        auto* heading=new QHBoxLayout;
        auto* names=new QVBoxLayout;
        names->setSpacing(2);
        title_=new QLabel;
        title_->setObjectName("sectionBig");
        publisher_=new QLabel;
        publisher_->setObjectName("muted");
        names->addWidget(title_);
        names->addWidget(publisher_);
        heading->addLayout(names,1);
        source_=new QPushButton(QStringLiteral("资料来源"));
        source_->setObjectName("compact");
        heading->addWidget(source_);
        body->addLayout(heading);

        pageControls_=new QWidget;
        auto* bar=new QHBoxLayout(pageControls_);
        bar->setContentsMargins(0,0,0,0);
        bar->setSpacing(6);
        auto* hint=new HoverHint(this);
        const auto addTool=[bar,hint](ToolIcon icon,const QString& name) {
            auto* tool=new QPushButton;
            tool->setObjectName("helpPdfTool");
            tool->setIcon(toolIcon(icon));
            tool->setIconSize(QSize(20,20));
            tool->setFixedSize(32,30);
            tool->setAutoDefault(false);
            tool->setCursor(Qt::PointingHandCursor);
            tool->setAccessibleName(name);
            tool->setProperty("hintBelow",true);
            tool->installEventFilter(hint);
            bar->addWidget(tool);
            return tool;
        };
        previous_=addTool(ToolIcon::Previous,QStringLiteral("上一页"));
        jump_=addTool(ToolIcon::PageJump,QStringLiteral("跳转页码"));
        next_=addTool(ToolIcon::Next,QStringLiteral("下一页"));
        bar->addStretch();
        auto* smaller=addTool(ToolIcon::ZoomOut,QStringLiteral("缩小文档"));
        auto* larger=addTool(ToolIcon::ZoomIn,QStringLiteral("放大文档"));
        auto* fit=addTool(ToolIcon::FitWidth,QStringLiteral("适应宽度"));
        body->addWidget(pageControls_);

        auto* jumpMenu=new QMenu(jump_);
        jumpMenu->setObjectName("helpJumpMenu");
        auto* jumpEntry=new QWidget;
        auto* entryLayout=new QHBoxLayout(jumpEntry);
        entryLayout->setContentsMargins(8,5,8,5);
        pageNumber_=new QSpinBox;
        pageNumber_->setRange(1,1);
        pageNumber_->setKeyboardTracking(false);
        pageNumber_->setButtonSymbols(QAbstractSpinBox::NoButtons);
        pageNumber_->setMinimumWidth(64);
        pageNumber_->setAccessibleName(QStringLiteral("页码"));
        count_=new QLabel;
        entryLayout->addWidget(pageNumber_);
        entryLayout->addWidget(count_);
        auto* jumpAction=new QWidgetAction(jumpMenu);
        jumpAction->setDefaultWidget(jumpEntry);
        jumpMenu->addAction(jumpAction);

        views_=new QStackedWidget;
        guide_=new QTextBrowser;
        guide_->setObjectName("helpGuide");
        guide_->document()->setDocumentMargin(22);
        views_->addWidget(guide_);
        viewport_=new QScrollArea;
        viewport_->setObjectName("helpPdfViewport");
        viewport_->setAlignment(Qt::AlignHCenter|Qt::AlignTop);
        pageImage_=new QLabel;
        pageImage_->setObjectName("helpPdfPage");
        pageImage_->setAlignment(Qt::AlignCenter);
        viewport_->setWidget(pageImage_);
        views_->addWidget(viewport_);
        body->addWidget(views_,1);
        columns->addWidget(reader,1);

        connect(find,&QLineEdit::textChanged,this,[this](const QString& pattern){
            for (int i=0;i<library_->topLevelItemCount();++i) {
                auto* group=library_->topLevelItem(i);
                bool any=false;
                for (int j=0;j<group->childCount();++j) {
                    auto* item=group->child(j);
                    const auto words=item->text(0)+" "+item->data(0,PublisherRole).toString();
                    const bool matches=words.contains(pattern.trimmed(),Qt::CaseInsensitive);
                    item->setHidden(!matches);
                    any|=matches;
                }
                group->setHidden(!any);
                if (any && !pattern.trimmed().isEmpty()) group->setExpanded(true);
            }
        });
        connect(library_,&QTreeWidget::currentItemChanged,this,[this](QTreeWidgetItem* item){
            if (item && item->parent()) showReference(item);
        });
        connect(source_,&QPushButton::clicked,this,[this]{
            const auto* item=library_->currentItem();
            if (!item) return;
            const auto url=item->data(0,SourceRole).toUrl();
            if (url.scheme()==QStringLiteral("https")) QDesktopServices::openUrl(url);
        });
        connect(jump_,&QPushButton::clicked,this,[this,jumpMenu]{
            jumpMenu->popup(jump_->mapToGlobal(QPoint(0,jump_->height()+4)));
            pageNumber_->setFocus(Qt::PopupFocusReason);
            pageNumber_->selectAll();
        });
        connect(pageNumber_,&QSpinBox::editingFinished,jumpMenu,&QMenu::hide);
        connect(previous_,&QPushButton::clicked,pageNumber_,&QSpinBox::stepDown);
        connect(next_,&QPushButton::clicked,pageNumber_,&QSpinBox::stepUp);
        connect(pageNumber_,&QSpinBox::valueChanged,this,[this](int value){
            page_=value-1;
            updateControls(pageNumber_->maximum());
            viewport_->verticalScrollBar()->setValue(0);
            requestPage();
        });
        connect(smaller,&QPushButton::clicked,this,[this]{zoom_=std::max(60,zoom_-20);requestPage();});
        connect(larger,&QPushButton::clicked,this,[this]{zoom_=std::min(240,zoom_+20);requestPage();});
        connect(fit,&QPushButton::clicked,this,[this]{zoom_=100;requestPage();});
        resizeDelay_.setSingleShot(true);
        resizeDelay_.setInterval(110);
        connect(&resizeDelay_,&QTimer::timeout,this,[this]{if (views_->currentWidget()==viewport_) requestPage();});
        connect(&render_,&QFutureWatcher<PdfPage>::finished,this,[this]{completeRender();});

        QFile catalog(":/help/library.json");
        if (catalog.open(QIODevice::ReadOnly)) {
            const auto references=QJsonDocument::fromJson(catalog.readAll()).array();
            QTreeWidgetItem* group=nullptr;
            for (const auto item : references) {
                const auto doc=item.toObject();
                const auto section=doc.value("group").toString();
                if (!group || group->text(0)!=section) {
                    group=new QTreeWidgetItem(library_,QStringList{section});
                    group->setFlags(group->flags()&~Qt::ItemIsSelectable);
                    group->setExpanded(true);
                }
                const auto name=doc.value("title").toString();
                const auto summary=doc.value("publisher").toString();
                auto* entry=new QTreeWidgetItem(group,QStringList{name});
                entry->setData(0,FileRole,doc.value("file").toString());
                entry->setData(0,PublisherRole,summary);
                entry->setData(0,SourceRole,QUrl(doc.value("url").toString()));
                entry->setToolTip(0,summary);
            }
        }
        if (library_->topLevelItemCount()) library_->setCurrentItem(library_->topLevelItem(0)->child(0));
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QDialog::resizeEvent(event);
        resizeDelay_.start();
    }

private:
    void showReference(const QTreeWidgetItem* item)
    {
        title_->setText(item->text(0));
        publisher_->setText(item->data(0,PublisherRole).toString());
        source_->setVisible(!item->data(0,SourceRole).toUrl().isEmpty());
        path_=QStringLiteral(":/help/")+item->data(0,FileRole).toString();
        const bool pdf=path_.endsWith(".pdf");
        pageControls_->setVisible(pdf);
        views_->setCurrentWidget(pdf?static_cast<QWidget*>(viewport_):guide_);
        if (pdf) {
            page_=0;
            zoom_=100;
            viewport_->verticalScrollBar()->setValue(0);
            viewport_->horizontalScrollBar()->setValue(0);
            pageImage_->setFixedSize(340,65);
            pageImage_->setText(QStringLiteral("正在读取 PDF…"));
            updateControls(0);
            requestPage();
        } else {
            ++requestedRevision_;
            guide_->setSource(QUrl(QStringLiteral("qrc")+path_));
        }
    }

    void updateControls(int total)
    {
        const QSignalBlocker blocker(pageNumber_);
        pageNumber_->setMaximum(std::max(1,total));
        pageNumber_->setValue(page_+1);
        pageNumber_->setEnabled(total>0);
        jump_->setEnabled(total>0);
        jump_->setAccessibleDescription(total>0
            ?QStringLiteral("第 %1 页，共 %2 页。点击后输入页码并按 Enter。").arg(page_+1).arg(total)
            :QString{});
        count_->setText(total?QStringLiteral("/ %1").arg(total):QStringLiteral("/ —"));
        previous_->setEnabled(page_>0 && total>0);
        next_->setEnabled(page_+1<total);
    }

    void requestPage()
    {
        ++requestedRevision_;
        if (!rendering_) startRender();
    }

    void startRender()
    {
        rendering_=true;
        renderingRevision_=requestedRevision_;
        displayedWidth_=std::max(260,viewport_->width()-34)*zoom_/100;
        const auto pixels=std::clamp(qRound(displayedWidth_*devicePixelRatioF()),320,2600);
        render_.setFuture(QtConcurrent::run(renderPage,path_,page_,pixels));
    }

    void completeRender()
    {
        rendering_=false;
        if (views_->currentWidget()!=viewport_) return;
        if (renderingRevision_!=requestedRevision_) {startRender();return;}
        auto result=render_.result();
        updateControls(result.count);
        if (result.image.isNull()) {
            pageImage_->setFixedSize(340,65);
            pageImage_->setText(QStringLiteral("此页未能载入，可查看资料来源。"));
            return;
        }
        result.image.setDevicePixelRatio(double(result.image.width())/displayedWidth_);
        const auto pixmap=QPixmap::fromImage(std::move(result.image));
        pageImage_->setFixedSize(pixmap.deviceIndependentSize().toSize());
        pageImage_->setPixmap(pixmap);
    }

    QTreeWidget* library_{};
    QLabel *title_{}, *publisher_{}, *count_{}, *pageImage_{};
    QPushButton *source_{}, *previous_{}, *jump_{}, *next_{};
    QSpinBox* pageNumber_{};
    QWidget* pageControls_{};
    QStackedWidget* views_{};
    QScrollArea* viewport_{};
    QTextBrowser* guide_{};
    QString path_;
    QTimer resizeDelay_;
    QFutureWatcher<PdfPage> render_;
    bool rendering_{};
    int page_{}, zoom_{100}, displayedWidth_{};
    unsigned requestedRevision_{}, renderingRevision_{};
};
}

QDialog* makeHelpWindow(QWidget* parent)
{
    return new HelpWindow(parent);
}
}
