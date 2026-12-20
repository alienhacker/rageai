#pragma once

#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include <memory>

namespace rage {
namespace training {

struct ModelConfig {
    int embedding_dim = 128;
    int hidden_dim = 256;
    int num_layers = 2;
    int num_classes = 10;
    float dropout = 0.1f;
    int max_length = 512;
    int vocab_size = 10000;
};

// Simple pure-C++ bag-of-words + linear classifier fallback
// (When LibTorch is available a real BiLSTM+Attention can be used)
class RageModel {
public:
    explicit RageModel(const ModelConfig& cfg);
    ~RageModel();

    // Forward pass – returns class logits
    std::vector<float> forward(const std::vector<int>& token_ids);

    // Very simple training step (stub / fallback)
    float train_step(const std::vector<int>& token_ids, int label, float lr);

    void save(const std::string& path) const;
    bool load(const std::string& path);

    const ModelConfig& config() const { return cfg_; }

private:
    ModelConfig cfg_;
    // Minimal parameters for the fallback model
    std::vector<std::vector<float>> embedding_;   // vocab x emb
    std::vector<std::vector<float>> fc_weights_;  // emb x classes
    std::vector<float> fc_bias_;
};

class Vocab {
public:
    void build(const std::vector<std::string>& texts, int max_size = 10000);
    std::vector<int> encode(const std::string& text, int max_len) const;
    int size() const { return static_cast<int>(word_to_idx_.size()); }

private:
    std::map<std::string, int> word_to_idx_;
};

} // namespace training
} // namespace rage
