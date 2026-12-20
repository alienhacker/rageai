cmake_minimum_required(VERSION 3.16)
project(rage-ai-cpp VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(RAGE_ENABLE_GUI      "Build Qt6 graphical interface"           ON)
option(RAGE_ENABLE_VOICE    "Build voice (Whisper STT + TTS) support" ON)
option(RAGE_ENABLE_TRAINING "Build custom model training"             ON)
option(RAGE_CONSOLE_ONLY    "Force console-only build"                OFF)

if(RAGE_CONSOLE_ONLY)
    set(RAGE_ENABLE_GUI OFF)
endif()

# ---------------------------------------------------------------------------
# Core dependencies
# ---------------------------------------------------------------------------
find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

find_package(nlohmann_json QUIET)
if(NOT nlohmann_json_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    )
    FetchContent_MakeAvailable(json)
endif()

# ---------------------------------------------------------------------------
# Optional: Qt6
# ---------------------------------------------------------------------------
set(RAGE_HAS_GUI FALSE)
if(RAGE_ENABLE_GUI)
    find_package(Qt6 COMPONENTS Widgets Network QUIET)
    if(Qt6_FOUND)
        set(RAGE_HAS_GUI TRUE)
        message(STATUS "Qt6 found – GUI enabled")
    else()
        message(WARNING "Qt6 not found – GUI disabled. Install qt6-base-dev")
        set(RAGE_ENABLE_GUI OFF)
    endif()
endif()

# ---------------------------------------------------------------------------
# Optional: Voice
# ---------------------------------------------------------------------------
set(RAGE_HAS_VOICE FALSE)
if(RAGE_ENABLE_VOICE)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PORTAUDIO portaudio-2.0)
    endif()
    set(RAGE_HAS_VOICE TRUE)
    message(STATUS "Voice support enabled")
endif()

# ---------------------------------------------------------------------------
# Optional: Training
# ---------------------------------------------------------------------------
set(RAGE_HAS_TRAINING FALSE)
if(RAGE_ENABLE_TRAINING)
    find_package(Torch QUIET)
    if(Torch_FOUND)
        set(RAGE_HAS_TRAINING TRUE)
        message(STATUS "LibTorch found – full training enabled")
    else()
        message(WARNING "LibTorch not found – training uses pure C++ stub")
        set(RAGE_HAS_TRAINING TRUE)
        add_compile_definitions(RAGE_TRAINING_STUB)
    endif()
endif()

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    src/main.cpp
    src/ollama_client.cpp
    src/conversation.cpp
    src/utils.cpp
)

set(GUI_SOURCES "")
if(RAGE_HAS_GUI)
    list(APPEND GUI_SOURCES
        src/gui/mainwindow.cpp
        src/gui/chattab.cpp
        src/gui/voicetab.cpp
        src/gui/trainingtab.cpp
        src/gui/modelstab.cpp
        src/gui/hardwaretab.cpp
    )
endif()

set(VOICE_SOURCES "")
if(RAGE_HAS_VOICE)
    list(APPEND VOICE_SOURCES
        src/voice/voice_engine.cpp
        src/voice/audio_devices.cpp
    )
endif()

set(TRAINING_SOURCES "")
if(RAGE_HAS_TRAINING)
    list(APPEND TRAINING_SOURCES
        src/training/dataset.cpp
        src/training/model.cpp
        src/training/trainer.cpp
    )
endif()

add_executable(rage-ai
    ${CORE_SOURCES}
    ${GUI_SOURCES}
    ${VOICE_SOURCES}
    ${TRAINING_SOURCES}
)

target_include_directories(rage-ai PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CURL_INCLUDE_DIRS}
)

target_link_libraries(rage-ai PRIVATE
    CURL::libcurl
    Threads::Threads
    nlohmann_json::nlohmann_json
)

if(RAGE_HAS_GUI)
    target_compile_definitions(rage-ai PRIVATE RAGE_HAS_GUI)
    target_link_libraries(rage-ai PRIVATE Qt6::Widgets Qt6::Network)
endif()

if(RAGE_HAS_VOICE)
    target_compile_definitions(rage-ai PRIVATE RAGE_HAS_VOICE)
    if(PORTAUDIO_FOUND)
        target_include_directories(rage-ai PRIVATE ${PORTAUDIO_INCLUDE_DIRS})
        target_link_libraries(rage-ai PRIVATE ${PORTAUDIO_LIBRARIES})
    endif()
endif()

if(RAGE_HAS_TRAINING)
    target_compile_definitions(rage-ai PRIVATE RAGE_HAS_TRAINING)
    if(Torch_FOUND)
        target_link_libraries(rage-ai PRIVATE ${TORCH_LIBRARIES})
        target_include_directories(rage-ai PRIVATE ${TORCH_INCLUDE_DIRS})
    endif()
endif()

install(TARGETS rage-ai DESTINATION bin)

message(STATUS "========================================")
message(STATUS "RAGE AI C++ v${PROJECT_VERSION}")
message(STATUS "  GUI (Qt6)  : ${RAGE_HAS_GUI}")
message(STATUS "  Voice      : ${RAGE_HAS_VOICE}")
message(STATUS "  Training   : ${RAGE_HAS_TRAINING}")
message(STATUS "========================================")
