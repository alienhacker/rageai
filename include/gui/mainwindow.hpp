#pragma once

#ifdef RAGE_HAS_GUI

#include <QMainWindow>
#include <QTabWidget>
#include <QLabel>
#include <QStatusBar>
#include <memory>

namespace rage {

class OllamaClient;
class ConversationManager;

namespace voice { class VoiceEngine; }
namespace training { class Trainer; }

namespace gui {

class ChatTab;
class VoiceTab;
class TrainingTab;
class ModelsTab;
class HardwareTab;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onNewChat();
    void onQuit();
    void refreshStatusPills();
    void updateResourceLabels();

private:
    void buildUi();
    void buildMenu();
    void buildStatusBar();

    QTabWidget* tabs_ = nullptr;
    ChatTab* chat_tab_ = nullptr;
    VoiceTab* voice_tab_ = nullptr;
    TrainingTab* training_tab_ = nullptr;
    ModelsTab* models_tab_ = nullptr;
    HardwareTab* hardware_tab_ = nullptr;

    QLabel* pill_ollama_ = nullptr;
    QLabel* pill_voice_ = nullptr;
    QLabel* pill_auto_ = nullptr;
    QLabel* pill_tts_ = nullptr;
    QLabel* status_label_ = nullptr;
    QLabel* cpu_label_ = nullptr;
    QLabel* ram_label_ = nullptr;

    std::shared_ptr<OllamaClient> ollama_;
    std::shared_ptr<ConversationManager> conv_mgr_;
    std::shared_ptr<voice::VoiceEngine> voice_;
    std::shared_ptr<training::Trainer> trainer_;
};

} // namespace gui
} // namespace rage

#endif // RAGE_HAS_GUI
