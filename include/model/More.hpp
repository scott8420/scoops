#pragma once
// model/More.hpp -- TELL ME MORE: a longer plain account of one story. It WRITES
// NEWS, so the core rule covers it like pass 1 (RULES 1): it is told the story,
// the date and wording to avoid, and there is nowhere to put anything of
// Scott's.
#include "model/Scoop.hpp"
#include "model/Sources.hpp"
#include "model/Tone.hpp"

#include <expected>
#include <string>
#include <vector>

namespace scoops::model {

struct MoreInput {
    std::string               model;
    std::string               today;
    Scoop                     scoop;
    std::vector<AvoidWording> avoid;
};

inline constexpr int kSearchesForMore = 4;

std::string more_body(const MoreInput& in);

// The answer. A dispute's `sentence` is the paragraph it is about.
struct Detail {
    std::int64_t             scoop = 0;
    std::int64_t             time = 0;
    std::string              model;
    std::vector<std::string> paragraphs;
    std::vector<Dispute>     disputes;
    std::vector<Source>      sources;        // only pages this search returned
    bool operator==(const Detail&) const = default;
};
std::expected<Detail, std::string> read_more(const std::string& text, const SourceBook& book);

}  // namespace scoops::model
