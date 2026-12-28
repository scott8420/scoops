#pragma once
// model/Tint.hpp -- a page color of Scott's own. One color becomes the three
// rules every tint has (gradient, orb, act button), darkened as far as it takes
// for white text to stay readable (R9.4). No GTK.
#include <map>
#include <optional>
#include <string>

namespace scoops::model::tint {

struct Rgb {
    double r = 0, g = 0, b = 0;              // 0..1
};
std::optional<Rgb> parse(const std::string& hex);      // "#rrggbb" and nothing else
std::string        hex(const Rgb& c);
double             white_contrast(const Rgb& c);       // white text on it: 1 .. 21

inline constexpr double kReadable = 4.5;

// The brightest the page can get under text, for that color as given: the glow
// at its middle with a card lit by the pointer on top.
Rgb brightest(const Rgb& accent);
// The color itself if that is readable, or the lightest darker one that is.
Rgb readable(const Rgb& c);

// A page's color as kept: a name from look::tints(), or "#rrggbb".
bool        is_color(const std::string& value);
std::string css_class(const std::string& page, const std::string& value);  // "tint-teal", "tint-own-importance"
// The rules for every page that has its own color. Names no mark but those three.
std::string own_css(const std::map<std::string, std::string>& by_page);

}  // namespace scoops::model::tint
