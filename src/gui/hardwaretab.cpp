#ifdef RAGE_HAS_GUI

#include "gui/hardwaretab.hpp"
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QFile>
#include <QTextStream>
#include <sys/sysinfo.h>
#include <unistd.h>

namespace rage {
namespace gui {

HardwareTab::HardwareTab(QWidget* parent) : QWidget(parent) {
    auto* layout = new QGridLayout(this);

    auto make_box = [](const QString& title, QLabel*& label) {
        auto* box = new QGroupBox(title);
        auto* lay = new QVBoxLayout(box);
        label = new QLabel("Detecting…");
        label->setWordWrap(true);
        lay->addWidget(label);
        return box;
    };

    layout->addWidget(make_box("CPU", cpu_label_), 0, 0);
    layout->addWidget(make_box("GPU", gpu_label_), 0, 1);
    layout->addWidget(make_box("RAM", ram_label_), 1, 0);
    layout->addWidget(make_box("Swap", swap_label_), 1, 1);
    layout->addWidget(make_box("Storage", storage_label_), 2, 0, 1, 2);

    auto* refresh_btn = new QPushButton("↻ Refresh");
    layout->addWidget(refresh_btn, 3, 0, 1, 2);
    connect(refresh_btn, &QPushButton::clicked, this, &HardwareTab::refresh);
    refresh();
}

void HardwareTab::refresh() {
    // CPU
    QFile cpuinfo("/proc/cpuinfo");
    QString cpu_name = "Unknown";
    int cores = static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN));
    if (cpuinfo.open(QIODevice::ReadOnly)) {
        QTextStream in(&cpuinfo);
        while (!in.atEnd()) {
            QString line = in.readLine();
            if (line.startsWith("model name")) {
                cpu_name = line.section(':', 1).trimmed();
                break;
            }
        }
    }
    cpu_label_->setText(QString("Name: %1\nCores: %2").arg(cpu_name).arg(cores));

    // GPU – simple check
    QFile nvidia("/proc/driver/nvidia/gpus");
    if (nvidia.exists()) {
        gpu_label_->setText("NVIDIA GPU detected\n(see nvidia-smi for details)");
    } else {
        gpu_label_->setText("No NVIDIA GPU detected\n(or driver not loaded)");
    }

    // RAM / Swap via sysinfo
    struct sysinfo info;
    if (sysinfo(&info) == 0) {
        double total_gb = info.totalram * info.mem_unit / (1024.0 * 1024 * 1024);
        double free_gb  = info.freeram  * info.mem_unit / (1024.0 * 1024 * 1024);
        double used_gb  = total_gb - free_gb;
        ram_label_->setText(QString("Total: %1 GB\nUsed: %2 GB")
                                .arg(total_gb, 0, 'f', 1)
                                .arg(used_gb, 0, 'f', 1));
        double swap_total = info.totalswap * info.mem_unit / (1024.0 * 1024 * 1024);
        double swap_free  = info.freeswap  * info.mem_unit / (1024.0 * 1024 * 1024);
        if (swap_total > 0)
            swap_label_->setText(QString("Total: %1 GB\nUsed: %2 GB")
                                     .arg(swap_total, 0, 'f', 1)
                                     .arg(swap_total - swap_free, 0, 'f', 1));
        else
            swap_label_->setText("n/a");
    }

    // Storage – simple root
    storage_label_->setText("See `df -h` for detailed storage info");
}

} // namespace gui
} // namespace rage

#endif
