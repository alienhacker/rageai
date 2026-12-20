#ifdef RAGE_HAS_GUI

#include "gui/chattab.hpp"
#include "ollama_client.hpp"
#include "conversation.hpp"
#include "voice/voice_engine.hpp"
#include "utils.hpp"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QSplitter>
#include <QMessageBox>
#include <QApplication>
#include <QClipboard>
#include <QThread>
#include <QMetaObject>

namespace rage {
namespace gui {

ChatTab::ChatTab(std::shared_ptr<OllamaClient> ollama,
                 std::shared_ptr<ConversationManager> conv_mgr,
                 std::shared_ptr<voice::VoiceEngine> voice,
                 QWidget* parent)
    : QWidget(parent), ollama_(std::move(ollama)),
      conv_mgr_(std::move(conv_mgr)), voice_(std::move(voice))
{
    auto* root = new QHBoxLayout(this);

    // ---- Left: conversation list ----
    auto* side = new QVBoxLayout;
    side->addWidget(new QLabel("<b>Conversations</b>"));
    conv_list_ = new QListWidget;
    side->addWidget(conv_list_);
    auto* side_btns = new QHBoxLayout;
    auto* new_btn = new QPushButton("+ New");
    auto* del_btn = new QPushButton("Delete");
    side_btns->addWidget(new_btn);
    side_btns->addWidget(del_btn);
    side->addLayout(side_btns);
    root->addLayout(side, 1);

    // ---- Right: chat ----
    auto* main = new QVBoxLayout;

    // Toolbar
    auto* bar = new QHBoxLayout;
    bar->addWidget(new QLabel("Model:"));
    model_combo_ = new QComboBox;
    model_combo_->setMinimumWidth(200);
    bar->addWidget(model_combo_);
    auto* refresh_btn = new QPushButton("↻");
    bar->addWidget(refresh_btn);
    speak_check_ = new QCheckBox("🔊 Speak replies");
    bar->addWidget(speak_check_);
    bar->addWidget(new QLabel("Temp:"));
    temp_slider_ = new QSlider(Qt::Horizontal);
    temp_slider_->setRange(0, 20);
    temp_slider_->setValue(7);
    temp_slider_->setFixedWidth(100);
    bar->addWidget(temp_slider_);
    temp_label_ = new QLabel("0.7");
    bar->addWidget(temp_label_);
    bar->addStretch();
    main->addLayout(bar);

    chat_display_ = new QTextEdit;
    chat_display_->setReadOnly(true);
    main->addWidget(chat_display_, 1);

    // Input row
    auto* input_row = new QHBoxLayout;
    input_edit_ = new QTextEdit;
    input_edit_->setMaximumHeight(80);
    input_edit_->setPlaceholderText("Type a message… (Ctrl+Enter to send)");
    input_row->addWidget(input_edit_, 1);

    auto* btn_col = new QVBoxLayout;
    auto_btn_ = new QPushButton("🤖 Auto");
    mic_btn_ = new QPushButton("🎤 Speak");
    send_btn_ = new QPushButton("Send");
    send_btn_->setStyleSheet("background:#2563eb;color:white;font-weight:bold;");
    auto* clear_btn = new QPushButton("Clear");
    auto* copy_btn = new QPushButton("📋");
    btn_col->addWidget(auto_btn_);
    btn_col->addWidget(mic_btn_);
    btn_col->addWidget(send_btn_);
    btn_col->addWidget(clear_btn);
    btn_col->addWidget(copy_btn);
    input_row->addLayout(btn_col);
    main->addLayout(input_row);

    root->addLayout(main, 4);

    // Connections
    connect(send_btn_, &QPushButton::clicked, this, &ChatTab::sendMessage);
    connect(refresh_btn, &QPushButton::clicked, this, &ChatTab::refreshModels);
    connect(model_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ChatTab::onModelChanged);
    connect(speak_check_, &QCheckBox::toggled, this, &ChatTab::onSpeakToggled);
    connect(temp_slider_, &QSlider::valueChanged, [this](int v) {
        temperature_ = v / 10.0;
        temp_label_->setText(QString::number(temperature_, 'f', 1));
    });
    connect(mic_btn_, &QPushButton::clicked, this, &ChatTab::toggleMic);
    connect(auto_btn_, &QPushButton::clicked, this, &ChatTab::toggleAutoVoice);
    connect(clear_btn, &QPushButton::clicked, this, &ChatTab::clearChat);
    connect(copy_btn, &QPushButton::clicked, this, &ChatTab::copyLastResponse);
    connect(new_btn, &QPushButton::clicked, this, &ChatTab::newConversation);
    connect(conv_list_, &QListWidget::itemSelectionChanged,
            this, &ChatTab::onConversationSelected);

    refreshModels();
    newConversation();
}

void ChatTab::refreshModels() {
    ollama_->refresh();
    model_combo_->clear();
    auto models = ollama_->list_models();
    if (models.empty()) {
        model_combo_->addItem("No models – ollama pull llama3.2");
        return;
    }
    for (auto& m : models) model_combo_->addItem(QString::fromStdString(m));
    if (auto cur = ollama_->current_model()) {
        int idx = model_combo_->findText(QString::fromStdString(*cur));
        if (idx >= 0) model_combo_->setCurrentIndex(idx);
    }
}

void ChatTab::newConversation() {
    current_conv_id_ = conv_mgr_->create();
    chat_display_->clear();
    last_ai_text_.clear();
    ai_message_present_ = false;
    // refresh list
    conv_list_->clear();
    for (auto& c : conv_mgr_->list()) {
        conv_list_->addItem(QString::fromStdString(
            c.id.substr(0, 6) + " · " + c.title.substr(0, 28)));
    }
}

void ChatTab::onModelChanged(int) {
    auto name = model_combo_->currentText().toStdString();
    ollama_->set_model(name);
}

void ChatTab::onSpeakToggled(bool checked) {
#ifdef RAGE_HAS_VOICE
    if (voice_) voice_->set_tts_enabled(checked);
#endif
}

void ChatTab::sendMessage() {
    if (is_processing_) return;
    QString msg = input_edit_->toPlainText().trimmed();
    if (msg.isEmpty()) return;
    if (!ollama_->is_connected()) {
        QMessageBox::warning(this, "Ollama", "Ollama offline – start with: ollama serve");
        return;
    }
    input_edit_->clear();
    appendMessage("You", msg, "#2563eb");
    is_processing_ = true;
    send_btn_->setEnabled(false);
    send_btn_->setText("…");
    ai_message_present_ = false;

    std::string prompt = msg.toStdString();
    double temp = temperature_;

    // Run generation in background thread
    QThread* thread = QThread::create([this, prompt, temp]() {
        ollama_->generate_stream(
            prompt,
            [this](const std::string& event, const std::string& data) {
                if (event == "chunk") {
                    QMetaObject::invokeMethod(this, [this, data]() {
                        handleStreamChunk(data);
                    }, Qt::QueuedConnection);
                } else if (event == "complete") {
                    QMetaObject::invokeMethod(this, [this, data]() {
                        handleStreamComplete(data);
                    }, Qt::QueuedConnection);
                } else if (event == "error") {
                    QMetaObject::invokeMethod(this, [this, data]() {
                        handleStreamError(data);
                    }, Qt::QueuedConnection);
                }
            },
            temp);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void ChatTab::handleStreamChunk(const std::string& full) {
    last_ai_text_ = full;
    if (!ai_message_present_) {
        appendMessage("AI", QString::fromStdString(full), "#059669");
        ai_message_present_ = true;
    } else {
        // Replace last AI block – simple approach: rebuild from stored text
        // For brevity we just append a note; a production UI would edit the last block
        chat_display_->moveCursor(QTextCursor::End);
    }
}

void ChatTab::handleStreamComplete(const std::string& full) {
    last_ai_text_ = full;
    if (!ai_message_present_) {
        appendMessage("AI", QString::fromStdString(full.empty() ? "(no response)" : full),
                      "#059669");
    }
    is_processing_ = false;
    send_btn_->setEnabled(true);
    send_btn_->setText("Send");
    ai_message_present_ = false;

#ifdef RAGE_HAS_VOICE
    if (speak_check_->isChecked() && voice_ && voice_->tts_enabled() && !full.empty()) {
        voice_->speak_sentences(full);
    }
#endif
}

void ChatTab::handleStreamError(const std::string& err) {
    appendMessage("System", QString::fromStdString("Error: " + err), "#dc2626");
    is_processing_ = false;
    send_btn_->setEnabled(true);
    send_btn_->setText("Send");
    ai_message_present_ = false;
}

void ChatTab::appendMessage(const QString& role, const QString& text, const QString& color) {
    QString ts = QString::fromStdString(timestamp());
    chat_display_->append(
        QString("<span style='color:#8896a8;font-size:9px'>[%1]</span> "
                "<b style='color:%2'>%3:</b> %4<br>")
            .arg(ts, color, role, text.toHtmlEscaped()));
}

void ChatTab::toggleMic() {
#ifdef RAGE_HAS_VOICE
    if (!voice_ || !voice_->available()) {
        QMessageBox::warning(this, "Voice", "Voice engine not available");
        return;
    }
    // Toggle recording – simplified
    static bool recording = false;
    if (!recording) {
        if (voice_->start_recording()) {
            recording = true;
            mic_btn_->setText("⏹ Stop");
            mic_btn_->setStyleSheet("background:#dc2626;color:white;");
        }
    } else {
        recording = false;
        mic_btn_->setText("🎤 Speak");
        mic_btn_->setStyleSheet("");
        std::string text = voice_->stop_recording_and_transcribe();
        if (!text.empty()) {
            input_edit_->setPlainText(QString::fromStdString(text));
        }
    }
#else
    QMessageBox::information(this, "Voice", "Voice support not compiled in");
#endif
}

void ChatTab::toggleAutoVoice() {
#ifdef RAGE_HAS_VOICE
    if (!voice_ || !voice_->available()) return;
    if (!voice_->auto_voice_active()) {
        if (voice_->start_auto_voice()) {
            auto_btn_->setText("⏹ Auto");
            auto_btn_->setStyleSheet("background:#dc2626;color:white;");
        }
    } else {
        voice_->stop_auto_voice();
        auto_btn_->setText("🤖 Auto");
        auto_btn_->setStyleSheet("");
    }
#endif
}

void ChatTab::onConversationSelected() {
    // Load selected conversation – simplified
}

void ChatTab::clearChat() {
    chat_display_->clear();
    last_ai_text_.clear();
}

void ChatTab::copyLastResponse() {
    if (last_ai_text_.empty()) return;
    QApplication::clipboard()->setText(QString::fromStdString(last_ai_text_));
}

} // namespace gui
} // namespace rage

#endif
