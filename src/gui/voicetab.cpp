#ifdef RAGE_HAS_GUI

#include "gui/voicetab.hpp"
#include "voice/voice_engine.hpp"
#include "voice/audio_devices.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QMessageBox>
#include <QTimer>

namespace rage {
namespace gui {

VoiceTab::VoiceTab(std::shared_ptr<voice::VoiceEngine> voice, QWidget* parent)
    : QWidget(parent), voice_(std::move(voice))
{
    auto* layout = new QVBoxLayout(this);

    // Status banner
    status_label_ = new QLabel;
    if (voice_ && voice_->available()) {
        status_label_->setText("✅ Voice engine loaded. TTS OFF by default.");
        status_label_->setStyleSheet("color:#059669;font-weight:bold;");
    } else {
        status_label_->setText("⚠️ Voice libs missing or not compiled.");
        status_label_->setStyleSheet("color:#dc2626;font-weight:bold;");
    }
    layout->addWidget(status_label_);

    // Devices
    auto* dev_box = new QGroupBox("Audio Devices");
    auto* form = new QFormLayout(dev_box);
    input_combo_ = new QComboBox;
    output_combo_ = new QComboBox;
    auto* refresh = new QPushButton("↻");
    auto* test_in = new QPushButton("🎤 Test Input");
    auto* test_out = new QPushButton("🔊 Test Output");
    form->addRow("Microphone:", input_combo_);
    form->addRow("Speaker:", output_combo_);
    auto* dev_btns = new QHBoxLayout;
    dev_btns->addWidget(refresh);
    dev_btns->addWidget(test_in);
    dev_btns->addWidget(test_out);
    form->addRow("", dev_btns);
    layout->addWidget(dev_box);

    // Noise floor
    auto* noise_box = new QGroupBox("Noise Filtering");
    auto* noise_lay = new QHBoxLayout(noise_box);
    noise_lay->addWidget(new QLabel("Noise Floor (RMS):"));
    energy_slider_ = new QSlider(Qt::Horizontal);
    energy_slider_->setRange(1, 80);
    energy_slider_->setValue(15);
    energy_label_ = new QLabel("0.015");
    noise_lay->addWidget(energy_slider_);
    noise_lay->addWidget(energy_label_);
    layout->addWidget(noise_box);

    // Voice settings
    auto* set_box = new QGroupBox("Voice Settings");
    auto* set_form = new QFormLayout(set_box);
    voice_combo_ = new QComboBox;
    voice_combo_->addItems({"en-US-AriaNeural","en-US-GuyNeural","en-GB-RyanNeural",
                            "en-GB-SoniaNeural","en-AU-NatashaNeural","en-US-JennyNeural"});
    rate_combo_ = new QComboBox;
    rate_combo_->addItems({"-20%","-10%","+0%","+10%","+20%","+35%","+50%","+75%","+100%"});
    rate_combo_->setCurrentText("+0%");
    whisper_combo_ = new QComboBox;
    whisper_combo_->addItems({"tiny.en","base.en","small.en","medium.en"});
    whisper_combo_->setCurrentText("base.en");
    speak_check_ = new QCheckBox("Speak AI responses aloud (TTS — OFF by default)");
    set_form->addRow("TTS Voice:", voice_combo_);
    set_form->addRow("TTS Speed:", rate_combo_);
    set_form->addRow("Whisper Model:", whisper_combo_);
    set_form->addRow("", speak_check_);
    layout->addWidget(set_box);

    // Test area
    auto* test_box = new QGroupBox("Voice Test");
    auto* test_lay = new QVBoxLayout(test_box);
    auto* test_row = new QHBoxLayout;
    record_btn_ = new QPushButton("🎤 Record & Transcribe");
    auto* speak_btn = new QPushButton("🔊 Speak Test");
    test_row->addWidget(record_btn_);
    test_row->addWidget(speak_btn);
    test_lay->addLayout(test_row);
    test_output_ = new QTextEdit;
    test_output_->setMaximumHeight(80);
    test_output_->setReadOnly(true);
    test_lay->addWidget(test_output_);
    layout->addWidget(test_box);
    layout->addStretch();

    connect(refresh, &QPushButton::clicked, this, &VoiceTab::refreshDevices);
    connect(test_in, &QPushButton::clicked, this, &VoiceTab::testInput);
    connect(test_out, &QPushButton::clicked, this, &VoiceTab::testOutput);
    connect(energy_slider_, &QSlider::valueChanged, this, &VoiceTab::onEnergyChanged);
    connect(voice_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &VoiceTab::onVoiceChanged);
    connect(rate_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &VoiceTab::onRateChanged);
    connect(whisper_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &VoiceTab::onWhisperChanged);
    connect(speak_check_, &QCheckBox::toggled, this, &VoiceTab::onSpeakToggled);
    connect(record_btn_, &QPushButton::clicked, this, &VoiceTab::recordTest);
    connect(speak_btn, &QPushButton::clicked, this, &VoiceTab::speakTest);

    refreshDevices();
}

void VoiceTab::refreshDevices() {
    input_combo_->clear();
    output_combo_->clear();
    if (!voice_) return;
    for (auto& d : voice_->list_input_devices())
        input_combo_->addItem(QString::fromStdString(d.name), d.index);
    for (auto& d : voice_->list_output_devices())
        output_combo_->addItem(QString::fromStdString(d.name), d.index);
}

void VoiceTab::testInput() {
    status_label_->setText("Recording 2s…");
    float rms = voice::test_input_rms(input_combo_->currentData().toInt());
    status_label_->setText(QString("Input RMS: %1").arg(rms, 0, 'f', 4));
}

void VoiceTab::testOutput() {
    status_label_->setText("Playing test…");
    voice::test_output_tone(output_combo_->currentData().toInt());
    status_label_->setText("Output test done");
}

void VoiceTab::onEnergyChanged(int v) {
    float t = v / 1000.f;
    energy_label_->setText(QString::number(t, 'f', 3));
    if (voice_) voice_->set_energy_threshold(t);
}

void VoiceTab::onVoiceChanged(int) {
    if (voice_) voice_->set_tts_voice(voice_combo_->currentText().toStdString());
}

void VoiceTab::onRateChanged(int) {
    if (voice_) voice_->set_tts_rate(rate_combo_->currentText().toStdString());
}

void VoiceTab::onWhisperChanged(int) {
    if (voice_) voice_->set_whisper_model(whisper_combo_->currentText().toStdString());
}

void VoiceTab::onSpeakToggled(bool checked) {
    if (voice_) voice_->set_tts_enabled(checked);
}

void VoiceTab::recordTest() {
    if (!voice_) return;
    record_btn_->setEnabled(false);
    voice_->start_recording();
    // In real code we'd wait a few seconds then stop
    QTimer::singleShot(3000, this, [this]() {
        auto text = voice_->stop_recording_and_transcribe();
        test_output_->setPlainText(QString::fromStdString(
            text.empty() ? "(no speech / stub)" : text));
        record_btn_->setEnabled(true);
    });
}

void VoiceTab::speakTest() {
    if (!voice_) return;
    bool old = voice_->tts_enabled();
    voice_->set_tts_enabled(true);
    voice_->speak("Voice output test successful.");
    voice_->set_tts_enabled(old);
}

} // namespace gui
} // namespace rage

#endif
