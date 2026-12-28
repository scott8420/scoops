#include "model/Settings.hpp"
#include "model/Usage.hpp"

#include <json.hpp>

#include <algorithm>
#include <fstream>

namespace scoops::model {

using nlohmann::json;

Settings load_settings(const std::filesystem::path& file) {
    Settings s;
    std::ifstream in(file);
    const auto j = json::parse(in, nullptr, false);
    if (!j.is_object()) return s;
    const auto model = [&](const char* key, std::string& into) {
        if (const auto it = j.find(key); it != j.end() && it->is_string() && find_model(it->get<std::string>()))
            into = it->get<std::string>();
    };
    model("news_model", s.news_model);
    model("reader_model", s.reader_model);
    model("gauge_model", s.gauge_model);
    if (const auto it = j.find("auto_fetch"); it != j.end() && it->is_boolean()) s.auto_fetch = it->get<bool>();
    return s;
}

std::string save_settings(const std::filesystem::path& file, const Settings& s) {
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    auto part = file;
    part += ".part";
    {
        std::ofstream out(part, std::ios::trunc);
        out << json{{"news_model", s.news_model}, {"reader_model", s.reader_model},
                    {"gauge_model", s.gauge_model}, {"auto_fetch", s.auto_fetch}}.dump(2) << "\n";
        out.flush();
        if (!out) return "the settings file could not be written";
    }
    std::filesystem::rename(part, file, ec);
    return ec ? ec.message() : "";
}

bool fetch_due(const Settings& s, std::int64_t now, std::int64_t last_batch, std::int64_t last_try) {
    return s.auto_fetch && last_batch > 0 && now - std::max(last_batch, last_try) >= kAutoFetchGap;
}

}  // namespace scoops::model
