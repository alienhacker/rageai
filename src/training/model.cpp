#include "training/model.hpp"
#include <fstream>
#include <cmath>
#include <random>
#include <algorithm>
#include <sstream>
#include <iostream>

namespace rage {
namespace training {

static float randf(float lo = -0.1f, float hi = 0.1f) {
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> dist(lo, hi);
    return dist(rng);
}

RageModel::RageModel(const ModelConfig& cfg) : cfg_(cfg) {
    embedding_.assign(cfg.vocab_size, std::vector<float>(cfg.embedding_dim));
    for (auto& row : embedding_)
        for (auto& v : row) v = randf();

    fc_weights_.assign(cfg.embedding_dim, std::vector<float>(cfg.num_classes));
    for (auto& row : fc_weights_)
        for (auto& v : row) v = randf();

    fc_bias_.assign(cfg.num_classes, 0.f);
}

RageModel::~RageModel() = default;

std::vector<float> RageModel::forward(const std::vector<int>& token_ids) {
    // Average embedding of tokens (bag-of-words style fallback)
    std::vector<float> pooled(cfg_.embedding_dim, 0.f);
    int count = 0;
    for (int id : token_ids) {
        if (id <= 0 || id >= cfg_.vocab_size) continue;
        for (int d = 0; d < cfg_.embedding_dim; ++d)
            pooled[d] += embedding_[id][d];
        count++;
    }
    if (count > 0) {
        for (auto& v : pooled) v /= static_cast<float>(count);
    }

    // Linear layer
    std::vector<float> logits(cfg_.num_classes, 0.f);
    for (int c = 0; c < cfg_.num_classes; ++c) {
        float sum = fc_bias_[c];
        for (int d = 0; d < cfg_.embedding_dim; ++d)
            sum += pooled[d] * fc_weights_[d][c];
        logits[c] = sum;
    }
    return logits;
}

float RageModel::train_step(const std::vector<int>& token_ids, int label, float lr) {
    auto logits = forward(token_ids);
    // Softmax + cross-entropy (simplified)
    float max_logit = *std::max_element(logits.begin(), logits.end());
    float sum_exp = 0.f;
    for (auto& l : logits) {
        l = std::exp(l - max_logit);
        sum_exp += l;
    }
    for (auto& l : logits) l /= sum_exp;

    float loss = -std::log(std::max(logits[label], 1e-8f));

    // Gradient of CE w.r.t. logits
    std::vector<float> dlogits = logits;
    dlogits[label] -= 1.f;

    // Recompute pooled
    std::vector<float> pooled(cfg_.embedding_dim, 0.f);
    int count = 0;
    for (int id : token_ids) {
        if (id <= 0 || id >= cfg_.vocab_size) continue;
        for (int d = 0; d < cfg_.embedding_dim; ++d)
            pooled[d] += embedding_[id][d];
        count++;
    }
    if (count > 0) for (auto& v : pooled) v /= static_cast<float>(count);

    // Update FC
    for (int c = 0; c < cfg_.num_classes; ++c) {
        fc_bias_[c] -= lr * dlogits[c];
        for (int d = 0; d < cfg_.embedding_dim; ++d)
            fc_weights_[d][c] -= lr * pooled[d] * dlogits[c];
    }

    // Update embeddings (very rough)
    if (count > 0) {
        for (int id : token_ids) {
            if (id <= 0 || id >= cfg_.vocab_size) continue;
            for (int d = 0; d < cfg_.embedding_dim; ++d) {
                float grad = 0.f;
                for (int c = 0; c < cfg_.num_classes; ++c)
                    grad += fc_weights_[d][c] * dlogits[c];
                embedding_[id][d] -= lr * grad / count;
            }
        }
    }
    return loss;
}

void RageModel::save(const std::string& path) const {
    std::ofstream ofs(path, std::ios::binary);
    // Minimal binary dump of config + a few parameters (demo only)
    ofs.write(reinterpret_cast<const char*>(&cfg_), sizeof(cfg_));
}

bool RageModel::load(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    ifs.read(reinterpret_cast<char*>(&cfg_), sizeof(cfg_));
    return true;
}

void Vocab::build(const std::vector<std::string>& texts, int max_size) {
    std::map<std::string, int> counts;
    for (const auto& t : texts) {
        std::istringstream iss(t);
        std::string w;
        int n = 0;
        while (iss >> w && n < 1000) {
            counts[w]++;
            n++;
        }
    }
    std::vector<std::pair<std::string, int>> sorted(counts.begin(), counts.end());
    std::sort(sorted.begin(), sorted.end(),
              [](auto& a, auto& b) { return a.second > b.second; });

    word_to_idx_["<PAD>"] = 0;
    word_to_idx_["<UNK>"] = 1;
    int idx = 2;
    for (auto& [w, c] : sorted) {
        if (idx >= max_size) break;
        word_to_idx_[w] = idx++;
    }
}

std::vector<int> Vocab::encode(const std::string& text, int max_len) const {
    std::vector<int> ids;
    std::istringstream iss(text);
    std::string w;
    while (iss >> w && static_cast<int>(ids.size()) < max_len) {
        auto it = word_to_idx_.find(w);
        ids.push_back(it != word_to_idx_.end() ? it->second : 1);
    }
    while (static_cast<int>(ids.size()) < max_len) ids.push_back(0);
    return ids;
}

} // namespace training
} // namespace rage
