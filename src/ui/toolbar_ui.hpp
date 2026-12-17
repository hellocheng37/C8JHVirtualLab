#pragma once

#include <QColor>
#include <QFrame>
#include <QIcon>
#include <QPointer>
#include <QTimer>

class QLabel;

namespace c8jh::ui {

enum class ToolIcon {
    Pointer, Marker, Eraser, Undo, ZoomOut, ZoomIn, Fit,
    Previous, Next, PageJump, FitWidth, Reset
};

QIcon toolIcon(ToolIcon symbol,const QColor& color=QColor("#355774"));

class HoverHint final : public QFrame {
public:
    explicit HoverHint(QWidget* parent);

protected:
    bool eventFilter(QObject* watched,QEvent* event) override;

private:
    QTimer delay_;
    QPointer<QWidget> anchor_;
    QLabel *title_{}, *description_{};
};

}
