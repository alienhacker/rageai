#ifdef RAGE_HAS_GUI

#include "gui/mainwindow.hpp"
#include "gui/chattab.hpp"
#include "gui/voicetab.hpp"
#include "gui/trainingtab.hpp"
#include "gui/modelstab.hpp"
#include "gui/hardwaretab.hpp"
#include "ollama_client.hpp"
#include "conversation.hpp"
#include "voice/voice_engine.hpp"
#include "training/trainer.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QTimer>
#include <QFrame>
#include <QApplication>

namespace rage {
namespace gui {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    ollama_ = std::make_shared<OllamaClient>();
    conv_mgr_ = std::make_shared<ConversationManager>();
#ifdef RAGE_HAS_VOICE
    voice_ = std::make_shared<voice::VoiceEngine>();
#endif
#ifdef RAGE_HAS_TRAINING
    trainer_ = std::make_shared<training::Trainer>();
#endif

    setWindowTitle("RAGE AI • Ollama + Voice (C++)");
    resize(1400, 900);
    setMinimumSize(1000, 650);

    buildMenu();
    buildUi();
    buildStatusBar();

    // Status refresh timers
    auto* pill_timer = new QTimer(this);
    connect(pill_timer, &QTimer::timeout, this, &MainWindow::refreshStatusPills);
    pill_timer->start(500);

    auto* res_timer = new QTimer(this);
    connect(res_timer, &QTimer::timeout, this, &MainWindow::updateResourceLabels);
    res_timer->start(1000);

    refreshStatusPills();
}

MainWindow::~MainWindow() {
#ifdef RAGE_HAS_VOICE
    if (voice_) voice_->shutdown();
#endif
}

void MainWindow::buildMenu() {
    auto* file = menuBar()->addMenu("&File");
    file->addAction("New Chat", QKeySequence::New, this, &MainWindow::onNewChat);
    file->addSeparator();
    file->addAction("Quit", QKeySequence::Quit, this, &MainWindow::onQuit);

    auto* help = menuBar()->addMenu("&Help");
    help->addAction("About", [] {
        // simple about
    });
}

void MainWindow::buildUi() {
    // Header
    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* header = new QFrame;
    header->setStyleSheet("background-color: #2563eb; color: white;");
    header->setFixedHeight(56);
    auto* hlay = new QHBoxLayout(header);
    auto* title = new QLabel("RAGE AI");
    title->setStyleSheet("font-size: 18px; font-weight: bold; color: white;");
    auto* subtitle = new QLabel("Ollama + Voice (C++)");
    subtitle->setStyleSheet("color: #dbeafe; font-size: 11px;");
    hlay->addWidget(title);
    hlay->addWidget(subtitle);
    hlay->addStretch();

    pill_ollama_ = new QLabel(" ● Ollama ");
    pill_voice_  = new QLabel(" ● Voice ");
    pill_auto_   = new QLabel(" ● Auto ");
    pill_tts_    = new QLabel(" ● TTS OFF ");
    for (auto* p : {pill_ollama_, pill_voice_, pill_auto_, pill_tts_}) {
        p->setStyleSheet("color: #e0e7ff; font-weight: bold;");
        hlay->addWidget(p);
    }
    layout->addWidget(header);

    tabs_ = new QTabWidget;
    chat_tab_ = new ChatTab(ollama_, conv_mgr_, voice_, this);
    tabs_->addTab(chat_tab_, "Chat");

#ifdef RAGE_HAS_VOICE
    voice_tab_ = new VoiceTab(voice_, this);
    tabs_->addTab(voice_tab_, "Voice");
#endif

#ifdef RAGE_HAS_TRAINING
    training_tab_ = new TrainingTab(trainer_, this);
    tabs_->addTab(training_tab_, "Training");
    models_tab_ = new ModelsTab(trainer_, this);
    tabs_->addTab(models_tab_, "Models");
#endif

    hardware_tab_ = new HardwareTab(this);
    tabs_->addTab(hardware_tab_, "Hardware");

    layout->addWidget(tabs_);
    setCentralWidget(central);
}

void MainWindow::buildStatusBar() {
    status_label_ = new QLabel("Ready");
    cpu_label_ = new QLabel("CPU --");
    ram_label_ = new QLabel("RAM --");
    statusBar()->addWidget(status_label_, 1);
    statusBar()->addPermanentWidget(cpu_label_);
    statusBar()->addPermanentWidget(ram_label_);
}

void MainWindow::onNewChat() {
    if (chat_tab_) chat_tab_->newConversation();
}

void MainWindow::onQuit() {
    QApplication::quit();
}

void MainWindow::refreshStatusPills() {
    if (ollama_ && ollama_->is_connected()) {
        pill_ollama_->setText(" ● Ollama ✓ ");
        pill_ollama_->setStyleSheet("color: #86efac; font-weight: bold;");
    } else {
        pill_ollama_->setText(" ● Ollama ✗ ");
        pill_ollama_->setStyleSheet("color: #fca5a5; font-weight: bold;");
    }
#ifdef RAGE_HAS_VOICE
    if (voice_ && voice_->available()) {
        pill_voice_->setText(" ● Voice ✓ ");
        pill_voice_->setStyleSheet("color: #86efac; font-weight: bold;");
    } else {
        pill_voice_->setText(" ● Voice ✗ ");
        pill_voice_->setStyleSheet("color: #fca5a5; font-weight: bold;");
    }
    if (voice_ && voice_->auto_voice_active()) {
        pill_auto_->setText(" ● Auto ● ");
        pill_auto_->setStyleSheet("color: #fca5a5; font-weight: bold;");
    } else {
        pill_auto_->setText(" ● Auto ○ ");
        pill_auto_->setStyleSheet("color: #e0e7ff; font-weight: bold;");
    }
    if (voice_ && voice_->tts_enabled()) {
        pill_tts_->setText(" ● TTS ON ");
        pill_tts_->setStyleSheet("color: #86efac; font-weight: bold;");
    } else {
        pill_tts_->setText(" ● TTS OFF ");
        pill_tts_->setStyleSheet("color: #e0e7ff; font-weight: bold;");
    }
#endif
}

void MainWindow::updateResourceLabels() {
    // Simple /proc based stats would go here
    cpu_label_->setText("CPU --");
    ram_label_->setText("RAM --");
}

} // namespace gui
} // namespace rage

#endif
