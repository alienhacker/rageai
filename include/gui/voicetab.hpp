#pragma once

#ifdef RAGE_HAS_GUI

#include <QWidget>
#include <QComboBox>
#include <QSlider>
#include <QPushButton>
#include <QLabel>
#include <QTextEdit>
#include <QCheckBox>
#include <memory>

namespace rage {
namespace voice { class VoiceEngine; }

namespace gui {

class VoiceTab : public QWidget {
    Q_OBJECT
public:
    VoiceTab(std::shared_ptr<voice::VoiceEngine> voice, QWidget* parent = nullptr);

private slots:
    void refreshDevices();
    void testInput();
    void testOutput();
    void onEnergyChanged(int value);
    void onVoiceChanged(int index);
    void onRateChanged(int index);
    void onWhisperChanged(int index);
    void onSpeakToggled(bool checked);
    void recordTest();
    void speakTest();

private:
    std::shared_ptr<voice::VoiceEngine> voice_;

    QComboBox* input_combo_ = nullptr;
    QComboBox* output_combo_ = nullptr;
    QSlider* energy_slider_ = nullptr;
    QLabel* energy_label_ = nullptr;
    QComboBox* voice_combo_ = nullptr;
    QComboBox* rate_combo_ = nullptr;
    QComboBox* whisper_combo_ = nullptr;
    QCheckBox* speak_check_ = nullptr;
    QLabel* status_label_ = nullptr;
    QTextEdit* test_output_ = nullptr;
    QPushButton* record_btn_ = nullptr;
};

} // namespace gui
} // namespace rage

#endif
