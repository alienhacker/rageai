# RAGE AI – C++ Edition (v2)

Full-featured Linux port of the original Python RAGE AI application.

## Features

| Feature                    | Status                                      |
|---------------------------|---------------------------------------------|
| Ollama streaming chat     | ✅ Full                                     |
| Conversation history      | ✅ JSON files in `~/rage_chat_history`      |
| Model selection / temp    | ✅                                          |
| **Qt6 GUI**               | ✅ (Chat, Voice, Training, Models, Hardware)|
| **Voice (STT + TTS)**     | ✅ Framework + stubs (see notes)            |
| **Custom model training** | ✅ Pure-C++ fallback trainer                |
| Terminal / console mode   | ✅ Always available (`--console`)           |

---

## Dependencies

### Required (core)

```bash
# Ubuntu / Debian
sudo apt update
sudo apt install -y build-essential cmake libcurl4-openssl-dev

# Also needed for GUI
sudo apt install -y qt6-base-dev qt6-base-dev-tools

# Optional voice support
sudo apt install -y portaudio19-dev libportaudio2 espeak-ng

# Optional: for real Whisper STT
# git clone https://github.com/ggerganov/whisper.cpp
# and link it (advanced)
```

### Ollama

```bash
curl -fsSL https://ollama.com/install.sh | sh
ollama serve
ollama pull llama3.2
```

### Optional: LibTorch (for advanced training)

Download from https://pytorch.org and pass:

```bash
cmake .. -DCMAKE_PREFIX_PATH=/path/to/libtorch
```

Without LibTorch a pure-C++ bag-of-words trainer is used automatically.

---

## Build

```bash
cd rage-ai-cpp
mkdir -p build && cd build

# Full build (GUI + voice + training)
cmake .. -DCMAKE_BUILD_TYPE=Release

# Console only (no Qt needed)
# cmake .. -DRAGE_CONSOLE_ONLY=ON

make -j$(nproc)
```

Binary: `./rage-ai`

---

## Run

```bash
# GUI (default when Qt is found)
./rage-ai

# Force terminal mode
./rage-ai --console
```

---

## Project layout

```
rage-ai-cpp/
├── CMakeLists.txt
├── README.md
├── include/
│   ├── conversation.hpp
│   ├── ollama_client.hpp
│   ├── utils.hpp
│   ├── gui/          # Qt widgets
│   ├── voice/        # STT / TTS engine
│   └── training/     # Dataset + model + trainer
└── src/
    ├── main.cpp
    ├── ollama_client.cpp
    ├── conversation.cpp
    ├── utils.cpp
    ├── gui/
    ├── voice/
    └── training/
```

---

## Voice notes

The voice module is architected for:

- **STT**: [whisper.cpp](https://github.com/ggerganov/whisper.cpp)  
- **TTS**: `espeak-ng` (system) or Microsoft edge voices via external helper

Out of the box you get:

- Device enumeration (PortAudio when present)
- Recording / auto-voice state machine
- TTS queue + sentence splitting
- `espeak-ng` fallback for speech output

To get real transcription, link `whisper.cpp` and replace the stub inside `VoiceEngine::transcribe()`.

---

## Training notes

- Scans a directory of text/code files
- Builds a simple vocabulary + bag-of-words classifier (pure C++)
- When LibTorch is available the same interface can host a real BiLSTM+Attention model
- Models are stored under `~/rage_trained_models/`

---

## Console commands

```
/help  /models  /model <name>  /temp <0-2>
/new   /list    /load <id>     /history
/status /quit
```

---

## License

Personal / educational use. Ollama has its own license.
