#pragma once
// model/Order.hpp -- which scoops a page shows, and in what order. Sorting
// only: nothing here can change a word (RULES 3).
#include "model/Scoop.hpp"

namespace scoops::model::order {

inline constexpr std::size_t kShown = 10;    // of about 15 stored (R2.5)

// The biggest stories first. Takes scoops and nothing else, so comments, views
// and thumbs have no way in (R2.3).
std::vector<Scoop> importance(std::vector<Scoop> scoops);

struct Interest { std::string subject; int value; };

inline constexpr std::size_t kMajor = 3;     // always there, unless hidden

// The three biggest stories, then the rest by how much their subjects weigh,
// ties by importance. A story on a hidden subject is left out, even a big one.
// Views are not asked for: they are the gauge's (R5.2).
std::vector<Scoop> interests(std::vector<Scoop> scoops, const std::vector<Interest>& weights,
                             const std::vector<std::string>& hidden);

}  // namespace scoops::model::order
