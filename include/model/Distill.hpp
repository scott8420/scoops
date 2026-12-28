#pragma once
// model/Distill.hpp -- the request that READS A COMMENT (the distiller). It
// knows Scott: one comment, the story it is on, and the NAMES of subjects already
// known. No weight and no position goes along: the views leave the machine only
// for the gauge (R8.2). It writes no news, and nothing it returns can reach a
// scoop's text.
#include "model/Notes.hpp"

#include <expected>
#include <string>
#include <vector>

namespace scoops::model {

struct DistillInput {
    std::string              model;
    std::string              comment;
    Scoop                    scoop;
    std::vector<std::string> subjects;     // known names, so the same one is used again
};
DistillInput distill_input(const std::string& model, const Note& note, const Scoop& scoop, const Notes& all);

std::string distill_body(const DistillInput& in);

struct Distilled {
    std::string           meaning;
    std::string           tone;            // word for word in the scoop, or empty
    std::vector<Evidence> evidence;
    int                   refused = 0;     // items that broke a rule
};
// Checks every item: a known kind, a step of 1 or 2 either way, a position for a
// view, tone wording that really is in the scoop. What fails is left out.
std::expected<Distilled, std::string> read_distilled(const std::string& text, const DistillInput& in);

}  // namespace scoops::model
