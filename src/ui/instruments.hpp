#pragma once

#include "ui/board.hpp"

#include <QAbstractTableModel>

namespace c8jh::ui {
class MemoryModel final : public QAbstractTableModel {
public:
    explicit MemoryModel(const Machine& machine,QObject* parent=nullptr);
    int rowCount(const QModelIndex& parent={}) const override;
    int columnCount(const QModelIndex& parent={}) const override;
    QVariant data(const QModelIndex& index,int role=Qt::DisplayRole) const override;
    QVariant headerData(int section,Qt::Orientation orientation,int role) const override;
    void refresh();
private:
    const Machine& machine_;
    int bytes_;
};

class DataPath final : public QWidget {
public:
    explicit DataPath(Machine& machine,QWidget* parent=nullptr);
    void selectProbe(Probe key);
    std::function<void(Probe)> selection;
protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
private:
    Machine& machine_;
    std::vector<std::pair<QRectF,Probe>> nodes_;
    std::optional<Probe> selected_;
};

class Waveform final : public QWidget {
public:
    explicit Waveform(Machine& machine,QWidget* parent=nullptr);
    void setSpan(int count);
    void setOffset(int offset);
    void follow(bool on);
    std::function<void(int)> selected;
    std::function<void(int)> offsetChanged;
protected:
    void paintEvent(QPaintEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
private:
    int end() const;
    int start() const;
    Machine& machine_;
    int span_{72}, offset_{}, fixedEnd_{-1};
};
}
