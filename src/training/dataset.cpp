#include "training/dataset.hpp"
#include "utils.hpp"
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <iostream>

namespace fs = std::filesystem;

namespace rage {
namespace training {

static std::string detect_type(const std::string& ext) {
    static const std::map<std::string, std::string> map = {
        {".txt","text"},{".md","text"},{".rst","text"},{".log","text"},
        {".csv","data"},{".tsv","data"},{".json","json"},{".jsonl","json"},
        {".py","code"},{".js","code"},{".cpp","code"},{".c","code"},
        {".h","code"},{".hpp","code"},{".java","code"},{".go","code"},
        {".rs","code"},{".html","markup"},{".xml","markup"},
        {".yaml","markup"},{".yml","markup"},{".toml","markup"}
    };
    auto it = map.find(ext);
    return it != map.end() ? it->second : "unknown";
}

DatasetStats FileLoader::scan_directory(const std::string& directory) {
    DatasetStats stats;
    try {
        for (const auto& entry : fs::recursive_directory_iterator(directory)) {
            if (!entry.is_regular_file()) continue;
            auto path = entry.path();
            auto ext = path.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            int64_t size = 0;
            try { size = entry.file_size(); } catch (...) { continue; }
            stats.total_files++;
            stats.total_size += size;
            stats.formats[ext]++;
            stats.files_by_type[detect_type(ext)]++;
        }
    } catch (const std::exception& e) {
        stats.error = e.what();
    }
    return stats;
}

Dataset FileLoader::load_dataset(const std::string& directory,
                                 int max_files,
                                 int64_t min_size,
                                 int64_t max_size) {
    Dataset ds;
    int count = 0;
    try {
        for (const auto& entry : fs::recursive_directory_iterator(directory)) {
            if (max_files > 0 && count >= max_files) break;
            if (!entry.is_regular_file()) continue;

            auto path = entry.path();
            int64_t size = 0;
            try { size = entry.file_size(); } catch (...) { continue; }
            if (size < min_size) { ds.stats.skipped_files++; continue; }
            if (max_size > 0 && size > max_size) { ds.stats.skipped_files++; continue; }

            auto ext = path.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            std::string type = detect_type(ext);

            // Only load text-like files
            if (type != "text" && type != "code" && type != "json" &&
                type != "markup" && type != "data") {
                ds.stats.skipped_files++;
                continue;
            }

            Sample s;
            s.file = path.string();
            // Label from parent directory name
            if (path.has_parent_path()) {
                s.label = path.parent_path().filename().string();
            } else {
                s.label = type;
            }

            try {
                std::ifstream ifs(path);
                if (!ifs) continue;
                std::stringstream buffer;
                buffer << ifs.rdbuf();
                s.text = buffer.str();
                if (s.text.size() > 100000) {
                    s.text = s.text.substr(0, 100000) + "\n... [truncated]";
                }
                if (s.text.size() < 10) continue;
            } catch (...) {
                continue;
            }

            ds.samples.push_back(std::move(s));
            count++;
            ds.stats.total_size += size;
        }
        ds.stats.loaded_files = count;
        ds.stats.total_files = count + ds.stats.skipped_files;
    } catch (const std::exception& e) {
        ds.error = e.what();
    }
    return ds;
}

} // namespace training
} // namespace rage
