#pragma once
// model/Order.hpp -- which scoops a page shows, and in what order. Sorting
// only: nothing here can change a word (RULES 3).
#include "model/Scoop.hpp"

namespace scoops::model::order {

inline constexpr std::size_t kShown = 10;    // of about 15 stored (R2.5)

// The biggest stories first. Takes scoops and nothing else, so comments, views
// and thumbs have no way in (R2.3). My interests joins in s004.
std::vector<Scoop> importance(std::vector<Scoop> scoops);

}  // namespace scoops::model::order
