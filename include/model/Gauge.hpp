#pragma once
// model/Gauge.hpp -- the five stops: how a story fits with Scott's views, never
// whether it is true (RULES 9, 10).
#include <cstdint>
#include <optional>
#include <string>

namespace scoops::model {

// -2 strongly opposes, -1 opposes, 0 neutral, 1 agrees, 2 strongly agrees.
inline constexpr int kMostStop = 2;

// What the gauge request said about one scoop. No score = Scott has not said
// enough: grey, never a guess.
struct Read {
    std::int64_t       scoop = 0;
    std::optional<int> score;
    std::string        reason;               // one line; empty without a score
    bool operator==(const Read&) const = default;
};

std::string stop_name(int stop);             // "Strongly opposes"
inline bool opposes(std::optional<int> score) { return score && *score < 0; }

}  // namespace scoops::model
