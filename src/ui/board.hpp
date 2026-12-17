#pragma once

#include "ui/panel_layout.hpp"
#include "ui/probes.hpp"

#include <QImage>
#include <QPolygonF>
#include <QTimeLine>
#include <QWidget>
#include <functional>
#include <vector>

namespace c8jh::ui {
inline QString q(std::string_view value)
{
    return QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size()));
}
inline QString hx(uint32_t value, int size = 2) { return q(hex(value, size)); }
QFont mono(int pixels, bool bold = false);

enum class PanelAction { Start, ManualPulse, Power, Reset, Stop };
class Board final : public QWidget {
public:
    enum class Tool { Operate, Marker, Eraser };

    explicit Board(Machine& machine, QWidget* parent = nullptr);
    std::function<void()> changed;
    std::function<void(PanelAction)> action;
    std::function<void(const QString&)> message;
    std::function<void(const ChipSite&)> chipSelected;
    std::function<void(bool)> canUndoAnnotationChanged;
    void setTool(Tool tool);
    void undoAnnotation();
    void clearSelection() { selectedChip_={}; update(); }
    void zoom(double factor);
    void fit();
    void showGuideFocus(const QList<QRectF>& regions, bool closeUp, bool pressed);
    void animateSwitches();
    void finishMotion() { motion_.stop(); }
    QPoint displayPoint(QPointF boardPoint) const;
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void leaveEvent(QEvent*) override;
private:
    enum class PortGroup { External, Internal, AluHigh, HighBus };
    struct Port {
        PortGroup group;
        uint8_t index;
        friend bool operator==(const Port&, const Port&) = default;
    };
    struct Hit { QRectF rect; QString description; std::function<void()> activate; };
    struct Stroke { Tool tool; QPolygonF points; };
    void appendAnnotationPoint(QPointF point);
    void paintAnnotation(Tool tool,const QPointF* points,int count);
    void buildHitRegions();
    void drawPanel(QPainter& painter);
    void connectPort(Port port);
    void target(QRectF area, QString description, std::function<void()> activate);
    void zoomAt(double factor, QPointF anchor);
    void updateHover(QPointF position);
    std::optional<std::size_t> dialAt(QPointF position) const;
    void adjustDial(std::size_t index,double amount);
    void moveDial(QPointF position);
    QString dialStatus(std::size_t index) const;
    QTransform transform() const;
    const Hit* at(QPointF screenPoint) const;
    Machine& machine_;
    QImage panelCache_;
    QImage annotations_;
    std::vector<Stroke> strokes_;
    Tool tool_{Tool::Operate};
    bool annotating_{};
    QRectF selectedChip_;
    QList<QRectF> guideRegions_;
    bool closeUp_{}, guidePressed_{};
    QTimeLine motion_{330};
    decltype(State::panel) previousSwitches_;
    uint8_t previousInput_{};
    std::vector<Hit> hits_;
    std::optional<Port> selectedPort_;
    std::optional<std::size_t> hoveredDial_, draggedDial_;
    std::array<double,panel::dials.size()> dialPositions_{};
    const Hit* hovered_{};
    const Hit* pressed_{};
    QPointF offset_, lastDrag_, cursor_{-1000,-1000};
    double zoom_{1};
    bool dragging_{}, rotateByAngle_{};
};
}
