#pragma once

#ifdef RAGE_HAS_GUI

#include <QWidget>
#include <QTextEdit>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QListWidget>
#include <QSlider>
#include <QCheckBox>
#include <QLabel>
#include <memory>
#include <string>

namespace rage {

class OllamaClient;
class ConversationManager;
namespace voice { class VoiceEngine; }

namespace gui {

class ChatTab : public QWidget {
    Q_OBJECT
public:
    ChatTab(std::shared_ptr<OllamaClient> ollama,
            std::shared_ptr<ConversationManager> conv_mgr,
            std::shared_ptr<voice::VoiceEngine> voice,
            QWidget* parent = nullptr);

public slots:
    void refreshModels();
    void newConversation();

private slots:
    void sendMessage();
    void onModelChanged(int index);
    void onSpeakToggled(bool checked);
    void toggleMic();
    void toggleAutoVoice();
    void onConversationSelected();
    void clearChat();
    void copyLastResponse();

private:
    void appendMessage(const QString& role, const QString& text, const QString& color);
    void handleStreamChunk(const std::string& full);
    void handleStreamComplete(const std::string& full);
    void handleStreamError(const std::string& err);

    std::shared_ptr<OllamaClient> ollama_;
    std::shared_ptr<ConversationManager> conv_mgr_;
    std::shared_ptr<voice::VoiceEngine> voice_;

    QListWidget* conv_list_ = nullptr;
    QTextEdit* chat_display_ = nullptr;
    QTextEdit* input_edit_ = nullptr;
    QComboBox* model_combo_ = nullptr;
    QSlider* temp_slider_ = nullptr;
    QLabel* temp_label_ = nullptr;
    QCheckBox* speak_check_ = nullptr;
    QPushButton* send_btn_ = nullptr;
    QPushButton* mic_btn_ = nullptr;
    QPushButton* auto_btn_ = nullptr;

    std::string current_conv_id_;
    std::string last_ai_text_;
    bool is_processing_ = false;
    bool ai_message_present_ = false;
    double temperature_ = 0.7;
};

} // namespace gui
} // namespace rage

#endif
