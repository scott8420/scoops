#include "model/Scoop.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>

namespace scoops::model {

namespace {
bool blank(std::string_view s) {
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isspace(c); });
}
std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
std::string day(std::int64_t when) {
    const auto t = static_cast<std::time_t>(when);
    std::tm tm{};
    if (!localtime_r(&t, &tm)) return "";
    char buf[32];
    return {buf, std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm)};
}
}  // namespace

std::string problem(const Scoop& s) {
    if (blank(s.headline)) return "no headline";
    if (s.sentences.empty() || std::any_of(s.sentences.begin(), s.sentences.end(),
                                           [](const auto& t) { return blank(t); }))
        return "a missing or empty sentence";
    for (const auto& d : s.disputes) {
        if (d.sentence < 0 || d.sentence >= static_cast<int>(s.sentences.size()))
            return "a dispute about a sentence that is not there";
        if (blank(d.who_says)) return "a dispute that does not say who says what";
    }
    if (s.sources.empty()) return "no source link";
    for (const auto& src : s.sources)
        if (site(src.url).empty()) return "a source that is not a web link";
    return "";
}

std::string site(std::string_view url) {
    const auto colon = url.find("://");
    if (colon == std::string_view::npos) return "";
    const auto scheme = lower(url.substr(0, colon));
    if (scheme != "http" && scheme != "https") return "";
    auto rest = url.substr(colon + 3);
    rest = rest.substr(0, rest.find_first_of("/\\?#"));      // browsers read \ as /
    if (const auto at = rest.rfind('@'); at != std::string_view::npos) rest.remove_prefix(at + 1);
    if (rest.empty() || rest.front() != '[') rest = rest.substr(0, rest.find(':'));   // the port
    auto host = lower(rest);
    if (host.starts_with("www.")) host.erase(0, 4);
    return host;
}

std::string ago(std::int64_t now, std::int64_t then) {
    const auto gone = now - then;
    const auto days = gone / 86400;
    if (gone > -300 && gone < 60) return "just now";          // clocks differ a little
    if (gone >= 0 && gone < 3600)  return std::to_string(gone / 60) + " min ago";
    if (gone >= 0 && gone < 86400) return std::to_string(gone / 3600) + " h ago";
    if (gone >= 0 && days < 7)     return days == 1 ? "1 day ago" : std::to_string(days) + " days ago";
    return day(then);
}

std::string when(std::int64_t now, const Source& s) {
    if (!s.time) return "no time given";
    if (!s.day_only) return ago(now, *s.time);
    const auto d = day(*s.time);
    if (d == day(now)) return "today";
    if (d == day(now - 86400)) return "yesterday";
    return d;
}

}  // namespace scoops::model
