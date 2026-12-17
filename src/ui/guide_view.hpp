#pragma once

#include "core/experiments.hpp"
#include <QList>
#include <QRectF>
#include <QString>

namespace c8jh::ui {
struct GuideCue {
    QString title, explanation;
    QList<QRectF> regions;
};
struct DemonstrationStep {
    int stage;
    GuideAction action;
};
std::vector<DemonstrationStep> demonstration(Experiment id,int variant,const State& initial);
GuideCue guideCue(Experiment id,GuideAction action,const State& before);
QString guideReadings(Experiment id,const State& state);
}
