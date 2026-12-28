#pragma once
// Look.hpp -- putting the look on. Rouster's skin is not optional in Scoops
// (REQUIREMENTS R9.1): always dark, a color gradient behind each page. Which
// color is Scott's to change (R9.3).

#include <map>
#include <string>

namespace scoops::look {

// Ask GTK for its dark variant and load look.css. Call before the first window
// exists.
void install();

// Pages with a color of Scott's own: the rules for them, by page id
// (model/Tint). Replaces the ones from last time.
void own_colors(const std::map<std::string, std::string>& by_page);

}  // namespace scoops::look
