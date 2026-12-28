#pragma once
// model/Settings.hpp -- what the settings file holds, and when a fetch is due.
// Never the API key: that is the keyring's (RULES 15).
#include <cstdint>
#include <filesystem>
#include <string>

namespace scoops::model {

struct Settings {
    std::string news_model = "claude-haiku-5-5";     // Scott's pick, 2026-12-28
    std::string reader_model = "claude-haiku-5-5";   // reads comments
    std::string gauge_model = "claude-haiku-5-5";    // reads the gauge
    bool        auto_fetch = false;      // off until Scott turns it on: it spends money
    bool operator==(const Settings&) const = default;
};

// A missing or damaged file, or a model Scoops does not know, gives the defaults.
Settings load_settings(const std::filesystem::path& file);
// Empty = saved; otherwise the reason. Written whole, then moved into place.
std::string save_settings(const std::filesystem::path& file, const Settings& s);

inline constexpr std::int64_t kAutoFetchGap = 4 * 3600;   // R6.2

// last_batch and last_try: 0 = never. A fetch that failed counts as a try, so
// trouble is not retried over and over. With no batch yet, the first is Scott's.
bool fetch_due(const Settings& s, std::int64_t now, std::int64_t last_batch, std::int64_t last_try);

}  // namespace scoops::model
