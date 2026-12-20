#include "training/trainer.hpp"
#include "utils.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <chrono>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace rage {
namespace training {

static std::string models_dir() {
    return home_dir() + "/rage_trained_models";
}

Trainer::Trainer() {
    try { fs::create_directories(models_dir()); } catch (...) {}
}

Trainer::~Trainer() {
    stop();
    if (thread_.joinable()) thread_.join();
}

bool Trainer::start(const std::string& dataset_path,
                    const std::string& model_name,
                    const TrainingConfig& config) {
    if (is_training_) return false;
    is_training_ = true;
    stop_requested_ = false;
    {
        std::lock_guard<std::mutex> lock(status_mutex_);
        status_ = {"preparing", 0.f, 0, config.epochs, 0.f, 0.f, "Loading dataset..."};
    }
    if (thread_.joinable()) thread_.join();
    thread_ = std::thread(&Trainer::training_loop, this,
                          dataset_path, model_name, config);
    return true;
}

void Trainer::stop() {
    stop_requested_ = true;
}

TrainingStatus Trainer::status() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return status_;
}

void Trainer::set_status_callback(StatusCallback cb) {
    status_cb_ = std::move(cb);
}

void Trainer::training_loop(std::string dataset_path,
                            std::string model_name,
                            TrainingConfig config) {
    try {
        auto dataset = FileLoader::load_dataset(
            dataset_path, config.max_files,
            config.min_file_size, config.max_file_size);

        if (dataset.samples.empty()) {
            std::lock_guard<std::mutex> lock(status_mutex_);
            status_ = {"error", 0, 0, 0, 0, 0, "No valid data loaded"};
            is_training_ = false;
            return;
        }

        // Build label map
        std::map<std::string, int> label_to_id;
        int next_id = 0;
        for (auto& s : dataset.samples) {
            if (!label_to_id.count(s.label))
                label_to_id[s.label] = next_id++;
        }
        int num_classes = std::max(2, next_id);

        Vocab vocab;
        std::vector<std::string> texts;
        for (auto& s : dataset.samples) texts.push_back(s.text);
        vocab.build(texts);

        ModelConfig mcfg;
        mcfg.embedding_dim = config.embedding_dim;
        mcfg.hidden_dim = config.hidden_dim;
        mcfg.num_layers = config.num_layers;
        mcfg.num_classes = num_classes;
        mcfg.dropout = config.dropout;
        mcfg.vocab_size = vocab.size();

        RageModel model(mcfg);

        {
            std::lock_guard<std::mutex> lock(status_mutex_);
            status_.state = "training";
            status_.total_epochs = config.epochs;
            status_.message = "Training...";
        }

        for (int ep = 0; ep < config.epochs; ++ep) {
            if (stop_requested_) break;
            float epoch_loss = 0.f;
            int correct = 0, total = 0;

            for (size_t i = 0; i < dataset.samples.size(); ++i) {
                if (stop_requested_) break;
                auto ids = vocab.encode(dataset.samples[i].text, mcfg.max_length);
                int label = label_to_id[dataset.samples[i].label];
                float loss = model.train_step(ids, label, config.learning_rate);
                epoch_loss += loss;

                auto logits = model.forward(ids);
                int pred = static_cast<int>(
                    std::max_element(logits.begin(), logits.end()) - logits.begin());
                if (pred == label) correct++;
                total++;

                if (i % 20 == 0) {
                    std::lock_guard<std::mutex> lock(status_mutex_);
                    status_.epoch = ep + 1;
                    status_.progress = ((ep + (float)i / dataset.samples.size()) /
                                        config.epochs) * 100.f;
                    status_.loss = loss;
                    status_.accuracy = total ? (100.f * correct / total) : 0.f;
                    status_.message = "Epoch " + std::to_string(ep + 1) + "/" +
                                      std::to_string(config.epochs);
                    if (status_cb_) status_cb_(status_);
                }
            }
        }

        {
            std::lock_guard<std::mutex> lock(status_mutex_);
            if (stop_requested_) {
                status_.state = "stopped";
                status_.message = "Stopped by user";
            } else {
                status_.state = "completed";
                status_.progress = 100.f;
                status_.message = "Training complete";
                save_model(model_name, mcfg, status_.accuracy);
            }
        }
    } catch (const std::exception& e) {
        std::lock_guard<std::mutex> lock(status_mutex_);
        status_.state = "error";
        status_.message = std::string("Training error: ") + e.what();
    }
    is_training_ = false;
}

void Trainer::save_model(const std::string& name, const ModelConfig& cfg,
                         float accuracy) {
    try {
        fs::create_directories(models_dir());
        std::string path = models_dir() + "/" + name + ".bin";
        // Write a tiny marker file
        std::ofstream ofs(path);
        ofs << "RAGE_MODEL_STUB\nname=" << name
            << "\naccuracy=" << accuracy << "\n";

        // Update index
        std::string idx_path = models_dir() + "/models_index.json";
        json idx = json::array();
        if (fs::exists(idx_path)) {
            std::ifstream ifs(idx_path);
            try { ifs >> idx; } catch (...) { idx = json::array(); }
        }
        // Remove old entry with same name
        json new_idx = json::array();
        for (auto& m : idx) {
            if (m.value("name", "") != name) new_idx.push_back(m);
        }
        new_idx.push_back({
            {"name", name},
            {"path", path},
            {"created", iso_timestamp()},
            {"accuracy", accuracy}
        });
        std::ofstream ofs2(idx_path);
        ofs2 << new_idx.dump(2);
    } catch (const std::exception& e) {
        std::cerr << "[training] save failed: " << e.what() << "\n";
    }
}

std::vector<std::string> Trainer::available_models() const {
    std::vector<std::string> names;
    std::string idx_path = models_dir() + "/models_index.json";
    if (!fs::exists(idx_path)) return names;
    try {
        std::ifstream ifs(idx_path);
        json idx;
        ifs >> idx;
        for (auto& m : idx) names.push_back(m.value("name", "?"));
    } catch (...) {}
    return names;
}

bool Trainer::delete_model(const std::string& name) {
    try {
        fs::remove(models_dir() + "/" + name + ".bin");
        std::string idx_path = models_dir() + "/models_index.json";
        if (fs::exists(idx_path)) {
            std::ifstream ifs(idx_path);
            json idx;
            ifs >> idx;
            json new_idx = json::array();
            for (auto& m : idx)
                if (m.value("name", "") != name) new_idx.push_back(m);
            std::ofstream ofs(idx_path);
            ofs << new_idx.dump(2);
        }
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace training
} // namespace rage
