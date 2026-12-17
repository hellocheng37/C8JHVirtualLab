#pragma once

#include "core/experiments.hpp"
#include "ui/instruments.hpp"
#include "ui/guide_view.hpp"

#include <QMainWindow>
#include <QTimer>
#include <array>

class QComboBox;
class QDialog;
class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QProgressBar;
class QSlider;
class QSpinBox;
class QStackedWidget;
class QTableView;
class QTableWidget;

namespace c8jh::ui {
class Workbench final : public QMainWindow {
public:
    Workbench();
    int smokeTest(const QString& directory);
private:
    void buildSession(int experiment=0,int variant=0);
    void resetSession();
    QWidget* makeBoard(QObject* hint);
    QWidget* makeGuides();
    QWidget* makeDataPath();
    QWidget* makeRom();
    QWidget* makeRam();
    QWidget* makeAnalyzer();
    QWidget* makeDebugger();
    void changePage(int page);
    void refresh();
    void refreshGuide();
    void refreshRom();
    void refreshMemory();
    void refreshDebugger();
    void refreshMicroDecode();
    void refreshLive();
    void selectExperiment(int index);
    void applyStep();
    void toggleDemo();
    void prepareDemo();
    void pauseDemo();
    void previousAction();
    void updateFocus();
    void dispatch(PanelAction action);
    void runStep(bool instruction);
    void loadImage(bool raw);
    void importFile();
    void exportFile();
    void exportWaveform();
    void openManual();
    void openHelp();
    void setMessage(const QString& message);

    Machine machine_;
    QTimer timer_;
    int page_{}, selectedExperiment_{}, nextGuideStep_{};
    QString programLabel_;
    QStackedWidget* stack_{};
    std::array<QPushButton*,7> navigation_{};
    QLabel *footer_{}, *notice_{};
    QWidget* machineBar_{};
    QPushButton* power_{};
    Board* board_{};
    QLabel *bus_{}, *busBinary_{}, *sources_{}, *busStatus_{}, *latestEvents_{}, *clock_{};
    std::array<QLabel*,8> registers_{};
    QLineEdit* kdEdit_{};

    QComboBox *experiments_{}, *variants_{}, *demoSpeed_{};
    QLabel *guideTitle_{}, *guideObjective_{}, *guideResult_{},
           *guideCounter_{}, *guidePhase_{}, *guideReadings_{}, *guideNext_{};
    Board *guideBoard_{}, *guideDetail_{};
    QPushButton *nextStep_{}, *playDemo_{}, *previousStep_{}, *guideReference_{};
    QProgressBar* guideProgress_{};
    QListWidget* guideHistory_{};
    QLabel *historyTitle_{}, *stageOverview_{};
    QTimer demoTimer_, pressTimer_;
    std::vector<DemonstrationStep> plan_;
    struct CompletedAction {
        GuideCue cue;
        uint64_t tick;
        QString program;
    };
    std::vector<CompletedAction> completed_;
    uint64_t initialTick_{};
    QString initialProgram_;
    DataPath* dataPath_{};
    QLabel* nodeInfo_{};
    QDialog* chipDialog_{};
    QDialog* helpWindow_{};
    QLabel *chipModel_{}, *chipPrompt_{}, *chipPromptHeading_{};
    QPushButton *locateChip_{}, *eventHistory_{};
    void makeChipDialog();
    void showChip(const ChipSite& chip);
    QLabel *chipTitle_{}, *chipValues_{}, *chipExplanation_{};
    std::optional<ChipSite> selectedChip_;
    std::optional<Probe> pathProbe_;
    void refreshInspector();
    QTableWidget* romTable_{};
    QComboBox* romMode_{};
    QLineEdit *microAddress_{},*microHex_{},*microBinary_{};
    QLabel *microDecode_{},*romInfo_{};
    QPushButton* programButton_{};
    QPlainTextEdit* romTrace_{};

    MemoryModel* ramModel_{};
    QTableView* ramTable_{};
    QComboBox* ramProfile_{};
    QSpinBox* addressHigh_{};
    QLineEdit *ramAddress_{},*ramData_{};
    QLabel* ramSelection_{};
    QPlainTextEdit* ramHistory_{};

    Waveform* waveform_{};
    QSlider* waveOffset_{};
    QListWidget* debugEvents_{};
    QLabel* debuggerStatus_{};
};
void setAppearance();
}
