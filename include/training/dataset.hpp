#pragma once

#include <string>
#include <vector>
#include <map>
#include <cstdint>

namespace rage {
namespace training {

struct FileInfo {
    std::string path;
    std::string name;
    std::string relative_path;
    std::string extension;
    std::string type;          // text, code, json, ...
    int64_t size = 0;
    std::string content;       // truncated if very large
    int lines = 0;
    int words = 0;
};

struct DatasetStats {
    int total_files = 0;
    int loaded_files = 0;
    int skipped_files = 0;
    int64_t total_size = 0;
    std::map<std::string, int> formats;
    std::map<std::string, int> files_by_type;
    std::string error;
};

struct Sample {
    std::string text;
    std::string file;
    std::string label;
};

struct Dataset {
    std::vector<Sample> samples;
    DatasetStats stats;
    std::string error;
};

class FileLoader {
public:
    static DatasetStats scan_directory(const std::string& directory);
    static Dataset load_dataset(const std::string& directory,
                                int max_files = 1000,
                                int64_t min_size = 0,
                                int64_t max_size = 0);
};

} // namespace training
} // namespace rage
