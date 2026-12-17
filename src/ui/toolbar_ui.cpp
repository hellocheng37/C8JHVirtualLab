#include "ui/toolbar_ui.hpp"

#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace c8jh::ui {

HoverHint::HoverHint(QWidget* parent) : QFrame(parent)
{
    setObjectName("hoverHint");
    setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* content=new QVBoxLayout(this);
    content->setContentsMargins(9,7,9,7);
    content->setSpacing(2);
    title_=new QLabel;
    title_->setObjectName("hoverHintTitle");
    description_=new QLabel;
    description_->setWordWrap(true);
    content->addWidget(title_);
    content->addWidget(description_);

    delay_.setSingleShot(true);
    delay_.setInterval(600);
    delay_.setTimerType(Qt::PreciseTimer);
    connect(&delay_,&QTimer::timeout,this,[this]{
        if (!anchor_ || !anchor_->isVisible() || anchor_->accessibleName().isEmpty()) return;
        title_->setText(anchor_->accessibleName());
        description_->setText(anchor_->accessibleDescription());
        description_->setVisible(!description_->text().isEmpty());
        description_->setFixedWidth(std::min(190,description_->fontMetrics().horizontalAdvance(description_->text())+1));
        adjustSize();
        const auto offset=anchor_->property("hintBelow").toBool()
            ?QPoint((anchor_->width()-width())/2,anchor_->height()+7)
            :QPoint(anchor_->width()+8,(anchor_->height()-height())/2);
        const auto point=anchor_->mapTo(parentWidget(),offset);
        move(std::clamp(point.x(),0,std::max(0,parentWidget()->width()-width()-4)),
             std::clamp(point.y(),0,std::max(0,parentWidget()->height()-height()-4)));
        show();
        raise();
    });
    hide();
}

bool HoverHint::eventFilter(QObject* watched,QEvent* event)
{
    switch (event->type()) {
    case QEvent::Enter:
        hide();
        anchor_=static_cast<QWidget*>(watched);
        delay_.start();
        break;
    case QEvent::Leave: case QEvent::Hide: case QEvent::MouseButtonPress:
        if (watched==anchor_.data()) {
            delay_.stop();
            anchor_.clear();
            hide();
        }
        break;
    default:
        break;
    }
    return QFrame::eventFilter(watched,event);
}

QIcon toolIcon(ToolIcon symbol,const QColor& color)
{
    QPixmap icon(44,44);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.scale(2,2);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    switch (symbol) {
    case ToolIcon::Pointer:
        p.drawPolygon(QPolygonF{{5,3},{5,16},{9,12},{13,19},{16,17},{12,11},{18,10}});
        break;
    case ToolIcon::Marker:
        p.drawPolygon(QPolygonF{{5,13},{13,5},{17,9},{9,17},{4,18}});
        p.drawLine(11,7,15,11);
        break;
    case ToolIcon::Eraser:
        p.drawPolygon(QPolygonF{{4,13},{12,5},{18,11},{12,17},{8,17}});
        p.drawLine(8,9,15,15);
        p.drawLine(11,17,19,17);
        break;
    case ToolIcon::Undo: {
        p.drawPolyline(QPolygonF{{8,4},{4,8},{8,12}});
        QPainterPath arc(QPointF(4,8));
        arc.cubicTo(21,6,21,17,11,17);
        p.drawPath(arc);
        break;
    }
    case ToolIcon::ZoomOut: case ToolIcon::ZoomIn:
        p.drawEllipse(QRectF(3,3,12,12));
        p.drawLine(13,13,19,19);
        p.drawLine(6,9,12,9);
        if (symbol==ToolIcon::ZoomIn) p.drawLine(9,6,9,12);
        break;
    case ToolIcon::Fit:
        p.drawPolyline(QPolygonF{{3,8},{3,3},{8,3}});
        p.drawPolyline(QPolygonF{{14,3},{19,3},{19,8}});
        p.drawPolyline(QPolygonF{{3,14},{3,19},{8,19}});
        p.drawPolyline(QPolygonF{{14,19},{19,19},{19,14}});
        p.drawRoundedRect(QRectF(7,7,8,8),1,1);
        break;
    case ToolIcon::Previous:
        p.drawPolyline(QPolygonF{{13,5},{7,11},{13,17}});
        break;
    case ToolIcon::Next:
        p.drawPolyline(QPolygonF{{9,5},{15,11},{9,17}});
        break;
    case ToolIcon::PageJump:
        p.drawPolyline(QPolygonF{{13,3},{17,7},{17,19},{5,19},{5,3},{13,3},{13,7},{17,7}});
        p.drawLine(8,11,14,11);
        p.drawLine(8,15,14,15);
        break;
    case ToolIcon::FitWidth:
        p.drawLine(3,5,3,17);
        p.drawLine(19,5,19,17);
        p.drawLine(5,11,17,11);
        p.drawPolyline(QPolygonF{{8,8},{5,11},{8,14}});
        p.drawPolyline(QPolygonF{{14,8},{17,11},{14,14}});
        break;
    case ToolIcon::Reset: {
        const QRectF rim(4.25,4.25,13.5,13.5);
        QPainterPath arc;
        arc.arcMoveTo(rim,205);
        arc.arcTo(rim,205,305);
        p.drawPath(arc);
        const auto tip=arc.currentPosition();
        const auto tangent=tip-arc.pointAtPercent(0.98);
        const auto direction=tangent/std::hypot(tangent.x(),tangent.y());
        const auto base=tip-direction*4.6;
        const QPointF wing(-direction.y()*2.5,direction.x()*2.5);
        p.drawPolyline(QPolygonF{base+wing,tip,base-wing});
        break;
    }
    }
    return QIcon(icon);
}

}
