#ifdef RAGE_HAS_GUI

#include "gui/trainingtab.hpp"
#include "training/trainer.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QTimer>

namespace rage {
namespace gui {

TrainingTab::TrainingTab(std::shared_ptr<training::Trainer> trainer, QWidget* parent)
    : QWidget(parent), trainer_(std::move(trainer))
{
    auto* layout = new QVBoxLayout(this);

    auto* cfg = new QGroupBox("Training Configuration");
    auto* form = new QFormLayout(cfg);
    dataset_edit_ = new QLineEdit;
    auto* browse = new QPushButton("Browse…");
    auto* ds_row = new QHBoxLayout;
    ds_row->addWidget(dataset_edit_);
    ds_row->addWidget(browse);
    form->addRow("Dataset:", ds_row);
    model_name_edit_ = new QLineEdit;
    form->addRow("Model Name:", model_name_edit_);
    epochs_spin_ = new QSpinBox; epochs_spin_->setRange(1, 200); epochs_spin_->setValue(10);
    batch_spin_ = new QSpinBox; batch_spin_->setRange(1, 512); batch_spin_->setValue(32);
    lr_spin_ = new QDoubleSpinBox; lr_spin_->setRange(1e-6, 1.0); lr_spin_->setDecimals(5); lr_spin_->setValue(0.001);
    max_files_spin_ = new QSpinBox; max_files_spin_->setRange(1, 100000); max_files_spin_->setValue(1000);
    form->addRow("Epochs:", epochs_spin_);
    form->addRow("Batch Size:", batch_spin_);
    form->addRow("Learning Rate:", lr_spin_);
    form->addRow("Max Files:", max_files_spin_);
    layout->addWidget(cfg);

    auto* btn_row = new QHBoxLayout;
    start_btn_ = new QPushButton("▶ Start Training");
    start_btn_->setStyleSheet("background:#059669;color:white;font-weight:bold;");
    stop_btn_ = new QPushButton("⏹ Stop");
    stop_btn_->setStyleSheet("background:#dc2626;color:white;");
    stop_btn_->setEnabled(false);
    btn_row->addWidget(start_btn_);
    btn_row->addWidget(stop_btn_);
    btn_row->addStretch();
    layout->addLayout(btn_row);

    auto* prog_box = new QGroupBox("Progress");
    auto* prog_lay = new QVBoxLayout(prog_box);
    status_label_ = new QLabel("Status: Idle");
    progress_ = new QProgressBar;
    loss_label_ = new QLabel("Loss: 0.0000");
    acc_label_ = new QLabel("Accuracy: 0.00%");
    prog_lay->addWidget(status_label_);
    prog_lay->addWidget(progress_);
    auto* metrics = new QHBoxLayout;
    metrics->addWidget(loss_label_);
    metrics->addWidget(acc_label_);
    prog_lay->addLayout(metrics);
    layout->addWidget(prog_box);

    log_ = new QTextEdit;
    log_->setReadOnly(true);
    log_->setMaximumHeight(150);
    layout->addWidget(log_);
    layout->addStretch();

    connect(browse, &QPushButton::clicked, this, &TrainingTab::browseDataset);
    connect(start_btn_, &QPushButton::clicked, this, &TrainingTab::startTraining);
    connect(stop_btn_, &QPushButton::clicked, this, &TrainingTab::stopTraining);

    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &TrainingTab::onStatusUpdate);
    timer->start(500);
}

void TrainingTab::browseDataset() {
    QString dir = QFileDialog::getExistingDirectory(this, "Dataset Directory");
    if (!dir.isEmpty()) dataset_edit_->setText(dir);
}

void TrainingTab::startTraining() {
    if (!trainer_) return;
    QString path = dataset_edit_->text().trimmed();
    QString name = model_name_edit_->text().trimmed();
    if (path.isEmpty() || name.isEmpty()) {
        QMessageBox::warning(this, "Training", "Dataset path and model name required");
        return;
    }
    training::TrainingConfig cfg;
    cfg.epochs = epochs_spin_->value();
    cfg.batch_size = batch_spin_->value();
    cfg.learning_rate = static_cast<float>(lr_spin_->value());
    cfg.max_files = max_files_spin_->value();

    if (trainer_->start(path.toStdString(), name.toStdString(), cfg)) {
        start_btn_->setEnabled(false);
        stop_btn_->setEnabled(true);
        log_->append("Training started…");
    }
}

void TrainingTab::stopTraining() {
    if (trainer_) trainer_->stop();
    start_btn_->setEnabled(true);
    stop_btn_->setEnabled(false);
    log_->append("Stop requested");
}

void TrainingTab::onStatusUpdate() {
    if (!trainer_) return;
    auto s = trainer_->status();
    status_label_->setText(QString("Status: %1").arg(QString::fromStdString(s.state).toUpper()));
    progress_->setValue(static_cast<int>(s.progress));
    loss_label_->setText(QString("Loss: %1").arg(s.loss, 0, 'f', 4));
    acc_label_->setText(QString("Accuracy: %1%").arg(s.accuracy, 0, 'f', 2));
    if (s.state == "completed" || s.state == "error" || s.state == "stopped") {
        start_btn_->setEnabled(true);
        stop_btn_->setEnabled(false);
    }
}

} // namespace gui
} // namespace rage

#endif
