#include "model/Tint.hpp"
#include "model/Look.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace scoops::model::tint {

namespace {
Rgb scale(const Rgb& c, double f) { return {c.r * f, c.g * f, c.b * f}; }
Rgb over(const Rgb& top, double alpha, const Rgb& under) {
    return {top.r * alpha + under.r * (1 - alpha), top.g * alpha + under.g * (1 - alpha),
            top.b * alpha + under.b * (1 - alpha)};
}
// The page's gradient, from the accent: as dark as look.css makes its own.
Rgb corner(const Rgb& accent) { return scale(accent, 0.30); }
Rgb middle(const Rgb& accent) { return scale(accent, 0.42); }
Rgb far_end(const Rgb& accent) { return scale(accent, 0.18); }
}  // namespace

std::optional<Rgb> parse(const std::string& s) {
    if (s.size() != 7 || s[0] != '#' ||
        !std::all_of(s.begin() + 1, s.end(), [](unsigned char c) { return std::isxdigit(c) != 0; }))
        return std::nullopt;
    const auto part = [&](int at) { return std::stoi(s.substr(static_cast<std::size_t>(at), 2), nullptr, 16) / 255.0; };
    return Rgb{part(1), part(3), part(5)};
}

std::string hex(const Rgb& c) {
    const auto n = [](double v) { return static_cast<int>(std::lround(std::clamp(v, 0.0, 1.0) * 255)); };
    char out[8];
    std::snprintf(out, sizeof out, "#%02x%02x%02x", n(c.r) & 0xff, n(c.g) & 0xff, n(c.b) & 0xff);
    return out;
}

double white_contrast(const Rgb& c) {        // WCAG 2 relative luminance
    const auto line = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 1.05 / (0.2126 * line(c.r) + 0.7152 * line(c.g) + 0.0722 * line(c.b) + 0.05);
}

Rgb brightest(const Rgb& accent) { return over({1, 1, 1}, 0.12, over(accent, 0.50, middle(accent))); }

Rgb readable(const Rgb& c) {
    // The act button wears the color itself, so that must pass too.
    const auto ok = [](const Rgb& t) {
        return white_contrast(t) >= kReadable && white_contrast(brightest(t)) >= kReadable;
    };
    double f = 1.0;
    while (f > 0 && !ok(scale(c, f))) f -= 0.01;
    return *parse(hex(scale(c, std::max(f - 0.005, 0.0))));   // as it is written; rounding stays on the safe side
}

bool is_color(const std::string& value) { return look::is_tint(value) || parse(value); }

std::string css_class(const std::string& page, const std::string& value) {
    return look::is_tint(value) ? "tint-" + value : "tint-own-" + page;
}

std::string own_css(const std::map<std::string, std::string>& by_page) {
    std::string out;
    for (const auto& [page, value] : by_page) {
        const auto picked = parse(value);
        if (!picked) continue;
        const auto c = readable(*picked);
        const auto rgba = [&](const char* alpha) {
            const auto n = [](double v) { return std::to_string(std::lround(v * 255)); };
            return "rgba(" + n(c.r) + "," + n(c.g) + "," + n(c.b) + "," + alpha + ")";
        };
        const std::string sel = "window.look." + css_class(page, value);
        const std::string deep = hex(scale(c, 0.70));
        out += sel + " {\n  background-image: radial-gradient(circle at 75% 15%, " + rgba("0.50") +
               ", transparent 55%),\n                    linear-gradient(160deg, " + hex(corner(c)) + " 0%, " +
               hex(middle(c)) + " 55%, " + hex(far_end(c)) + " 100%);\n}\n";
        out += sel + " button.orb {\n  background-image: linear-gradient(160deg, " + hex(c) + " 0%, " + deep +
               " 100%);\n  box-shadow: 0 0 0 6px rgba(255,255,255,0.10), 0 10px 40px " + rgba("0.50") + ";\n}\n";
        // A dark color would leave the button lost in the page: the thin ring keeps its edge.
        out += sel + " button.act {\n  background-image: linear-gradient(160deg, " + hex(c) + " 0%, " + deep +
               " 100%);\n  box-shadow: 0 0 0 1px rgba(255,255,255,0.30), 0 6px 22px " + rgba("0.35") + ";\n}\n";
    }
    return out;
}

}  // namespace scoops::model::tint
