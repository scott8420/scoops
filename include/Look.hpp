#pragma once
// Look.hpp -- putting the look on. Rouster's skin is not optional in Scoops
// (REQUIREMENTS R9.1): always dark, a colour gradient behind each page.

namespace scoops::look {

// Ask GTK for its dark variant and load look.css. Call before the first window
// exists.
void install();

}  // namespace scoops::look
