#pragma once
// model/Pass2.hpp -- the request that READS THE GAUGE. It knows Scott: the
// finished stories and the view weights go in; a scoop's number, a score and a
// reason come out. There is no field a scoop's text could come back in, so it
// cannot change a word (R4.2).
#include "model/Gauge.hpp"
#include "model/Notes.hpp"

#include <expected>
#include <string>
#include <vector>

namespace scoops::model {

struct ViewWeight {
    std::string subject, position;
    int         weight = 0;                  // -5 against .. +5 for the position
    bool operator==(const ViewWeight&) const = default;
};
// The views and nothing else: no interest, thumb, comment or meaning.
std::vector<ViewWeight> views(const Notes& n);
// Changes when any view does; empty when there are none, and then nothing is
// sent (A6). Kept with the reads, to know whether they still hold.
std::string views_mark(const std::vector<ViewWeight>& v);

struct Pass2Input {
    std::string             model;
    std::vector<Scoop>      scoops;
    std::vector<ViewWeight> views;
};
std::string pass2_body(const Pass2Input& in);

// One Read for each scoop asked about, in that order. Whatever is missing, out of
// range or without a reason is no read. Anything else in the answer is ignored.
std::expected<std::vector<Read>, std::string> read_pass2(const std::string& text, const Pass2Input& in);

}  // namespace scoops::model
