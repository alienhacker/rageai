#pragma once

#ifdef RAGE_HAS_GUI

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QTextEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <memory>

namespace rage {
namespace training { class Trainer; }

namespace gui {

class TrainingTab : public QWidget {
    Q_OBJECT
public:
    TrainingTab(std::shared_ptr<training::Trainer> trainer, QWidget* parent = nullptr);

private slots:
    void browseDataset();
    void startTraining();
    void stopTraining();
    void onStatusUpdate();

private:
    std::shared_ptr<training::Trainer> trainer_;

    QLineEdit* dataset_edit_ = nullptr;
    QLineEdit* model_name_edit_ = nullptr;
    QSpinBox* epochs_spin_ = nullptr;
    QSpinBox* batch_spin_ = nullptr;
    QDoubleSpinBox* lr_spin_ = nullptr;
    QSpinBox* max_files_spin_ = nullptr;

    QPushButton* start_btn_ = nullptr;
    QPushButton* stop_btn_ = nullptr;
    QLabel* status_label_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QLabel* loss_label_ = nullptr;
    QLabel* acc_label_ = nullptr;
    QTextEdit* log_ = nullptr;
};

} // namespace gui
} // namespace rage

#endif
