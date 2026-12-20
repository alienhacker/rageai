#pragma once

#ifdef RAGE_HAS_GUI

#include <QWidget>
#include <QTableWidget>
#include <QPushButton>
#include <memory>

namespace rage {
namespace training { class Trainer; }

namespace gui {

class ModelsTab : public QWidget {
    Q_OBJECT
public:
    ModelsTab(std::shared_ptr<training::Trainer> trainer, QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void deleteSelected();

private:
    std::shared_ptr<training::Trainer> trainer_;
    QTableWidget* table_ = nullptr;
};

} // namespace gui
} // namespace rage

#endif
