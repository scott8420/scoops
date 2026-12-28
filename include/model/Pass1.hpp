#pragma once
// model/Pass1.hpp -- the request that WRITES THE NEWS, and reading its answer.
//
// The core rule lives here (RULES 1): this request knows nothing about Scott.
// It includes no header that does, and Pass1Input has nowhere to put a comment,
// weight, view or thumb. Everything it can say is the model, the date, wording
// to avoid (words of an earlier scoop: Tone.hpp), and the fixed text in Pass1.cpp.
#include "model/Scoop.hpp"
#include "model/Sources.hpp"
#include "model/Tone.hpp"

#include <expected>
#include <string>
#include <vector>

namespace scoops::model {

struct Pass1Input {
    std::string model;
    std::string today;       // "2026-12-28"
    std::vector<AvoidWording> avoid;
};

inline constexpr int kSearchesPerRequest = 10;   // each costs a cent, plus reading what it finds
inline constexpr int kMaxPauses = 5;             // then stop, so one press has a limit

std::string pass1_body(const Pass1Input& in);

// After a pause: the same request with the paused answer added, unchanged.
std::string pass1_continue(const std::string& body, const std::string& content_json);

// The broad subjects a story can be filed under. The same for everyone.
const std::vector<std::string>& broad_subjects();

struct Pass1Result {
    std::vector<Scoop> scoops;      // ranked 1, 2, 3...
    int                dropped = 0;
    std::vector<std::string> why;   // one line per story dropped, no story text: for the log
};

// The answer, with every link checked against what the search returned. A story
// left with no real link is dropped, never patched up. Fails with a plain
// sentence when nothing usable is left.
std::expected<Pass1Result, std::string> read_pass1(const std::string& text, const SourceBook& book);

}  // namespace scoops::model
