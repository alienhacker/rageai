#pragma once

#include "training/dataset.hpp"
#include "training/model.hpp"
#include <string>
#include <atomic>
#include <thread>
#include <functional>
#include <mutex>

namespace rage {
namespace training {

struct TrainingStatus {
    std::string state = "idle";   // idle, preparing, training, completed, stopped, error
    float progress = 0.f;
    int epoch = 0;
    int total_epochs = 0;
    float loss = 0.f;
    float accuracy = 0.f;
    std::string message;
};

struct TrainingConfig {
    int epochs = 10;
    int batch_size = 32;
    float learning_rate = 0.001f;
    int embedding_dim = 128;
    int hidden_dim = 256;
    int num_layers = 2;
    float dropout = 0.1f;
    int max_files = 1000;
    int64_t min_file_size = 0;
    int64_t max_file_size = 0;
};

class Trainer {
public:
    using StatusCallback = std::function<void(const TrainingStatus&)>;

    Trainer();
    ~Trainer();

    bool start(const std::string& dataset_path,
               const std::string& model_name,
               const TrainingConfig& config);
    void stop();
    bool is_training() const { return is_training_; }

    TrainingStatus status() const;
    void set_status_callback(StatusCallback cb);

    std::vector<std::string> available_models() const;
    bool delete_model(const std::string& name);

private:
    void training_loop(std::string dataset_path,
                       std::string model_name,
                       TrainingConfig config);
    void save_model(const std::string& name, const ModelConfig& cfg,
                    float accuracy);

    std::atomic<bool> is_training_{false};
    std::atomic<bool> stop_requested_{false};
    std::thread thread_;
    mutable std::mutex status_mutex_;
    TrainingStatus status_;
    StatusCallback status_cb_;
};

} // namespace training
} // namespace rage
