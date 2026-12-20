#pragma once

#ifdef RAGE_HAS_GUI

#include <QWidget>
#include <QLabel>
#include <QPushButton>

namespace rage {
namespace gui {

class HardwareTab : public QWidget {
    Q_OBJECT
public:
    explicit HardwareTab(QWidget* parent = nullptr);

private slots:
    void refresh();

private:
    QLabel* cpu_label_ = nullptr;
    QLabel* gpu_label_ = nullptr;
    QLabel* ram_label_ = nullptr;
    QLabel* swap_label_ = nullptr;
    QLabel* storage_label_ = nullptr;
};

} // namespace gui
} // namespace rage

#endif
