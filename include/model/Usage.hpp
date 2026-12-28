#pragma once
// model/Usage.hpp -- the models Scoops can ask, what they charge, and what a
// request is likely to have cost. Always an estimate: the bill is Anthropic's.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace scoops::model {

struct ModelInfo {
    std::string id;
    std::string name;
    double input, cache_write, cache_read, output;   // dollars per million tokens
    bool   fallbacks;                                // may ask for another model if it declines
};

// Prices from platform.claude.com/docs/en/about-claude/pricing, 2026-12-28.
// Haiku's are for prompts up to 100,000 tokens; past that they are five times
// as much (estimate() knows).
const std::vector<ModelInfo>& models();
const ModelInfo* find_model(std::string_view id);
std::string model_name(const std::string& id);       // the id itself if unknown

struct Usage {
    std::int64_t input = 0, cache_write = 0, cache_read = 0, output = 0;
    std::int64_t searches = 0;
    double       dollars = 0;                        // from estimate()
    bool operator==(const Usage&) const = default;
    Usage& operator+=(const Usage& o);
};

inline constexpr double kDollarsPerSearch = 0.01;    // $10 per 1,000

// An unknown model is priced as the dearest one here, so the figure errs high.
double estimate(const std::string& model_id, const Usage& u);

std::string money(double dollars);                   // "$0.42", "under $0.01"

}  // namespace scoops::model
