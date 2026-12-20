#ifdef RAGE_HAS_GUI

#include "gui/modelstab.hpp"
#include "training/trainer.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>

namespace rage {
namespace gui {

ModelsTab::ModelsTab(std::shared_ptr<training::Trainer> trainer, QWidget* parent)
    : QWidget(parent), trainer_(std::move(trainer))
{
    auto* layout = new QVBoxLayout(this);
    table_ = new QTableWidget(0, 2);
    table_->setHorizontalHeaderLabels({"Model Name", "Info"});
    table_->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table_);

    auto* row = new QHBoxLayout;
    auto* refresh_btn = new QPushButton("↻ Refresh");
    auto* del = new QPushButton("Delete");
    row->addWidget(refresh_btn);
    row->addWidget(del);
    row->addStretch();
    layout->addLayout(row);

    connect(refresh_btn, &QPushButton::clicked, this, &ModelsTab::refresh);
    connect(del, &QPushButton::clicked, this, &ModelsTab::deleteSelected);
    this->refresh();
}

void ModelsTab::refresh() {
    table_->setRowCount(0);
    if (!trainer_) return;
    for (auto& name : trainer_->available_models()) {
        int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(name)));
        table_->setItem(r, 1, new QTableWidgetItem("trained model"));
    }
}

void ModelsTab::deleteSelected() {
    auto items = table_->selectedItems();
    if (items.isEmpty()) return;
    QString name = table_->item(items.first()->row(), 0)->text();
    if (QMessageBox::question(this, "Delete", "Delete model " + name + "?") != QMessageBox::Yes)
        return;
    if (trainer_) trainer_->delete_model(name.toStdString());
    this->refresh();
}

} // namespace gui
} // namespace rage

#endif
