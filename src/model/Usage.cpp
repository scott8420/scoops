#include "model/Usage.hpp"

#include <algorithm>
#include <cstdio>

namespace scoops::model {

const std::vector<ModelInfo>& models() {
    static const std::vector<ModelInfo> all = {
        {"claude-opus-5-6",   "Opus 5.6",   4.00, 5.000, 0.20, 20.00, true},
        {"claude-sonnet-5-6", "Sonnet 5.6", 2.00, 2.500, 0.10, 10.00, true},
        {"claude-haiku-5-5",  "Haiku 5.5",  0.10, 0.125, 0.01,  0.50, false},
    };
    return all;
}

const ModelInfo* find_model(std::string_view id) {
    for (const auto& m : models())
        if (m.id == id) return &m;
    return nullptr;
}

std::string model_name(const std::string& id) {
    const auto* m = find_model(id);
    return m ? m->name : id;
}

Usage& Usage::operator+=(const Usage& o) {
    input += o.input;
    cache_write += o.cache_write;
    cache_read += o.cache_read;
    output += o.output;
    searches += o.searches;
    dollars += o.dollars;
    return *this;
}

double estimate(const std::string& model_id, const Usage& u) {
    const auto* m = find_model(model_id);
    if (!m) m = &*std::max_element(models().begin(), models().end(),
                                   [](const auto& a, const auto& b) { return a.output < b.output; });
    const bool long_haiku = m->id == "claude-haiku-5-5" && u.input + u.cache_write + u.cache_read > 100'000;
    const double tokens = static_cast<double>(u.input) * m->input +
                          static_cast<double>(u.cache_write) * m->cache_write +
                          static_cast<double>(u.cache_read) * m->cache_read +
                          static_cast<double>(u.output) * m->output;
    return tokens / 1e6 * (long_haiku ? 5 : 1) + static_cast<double>(u.searches) * kDollarsPerSearch;
}

std::string money(double dollars) {
    if (dollars > 0 && dollars < 0.01) return "under $0.01";
    char buf[32];
    std::snprintf(buf, sizeof buf, "$%.2f", dollars);
    return buf;
}

}  // namespace scoops::model
