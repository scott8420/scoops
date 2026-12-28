#include "model/Sources.hpp"

#include <array>
#include <cctype>
#include <cstdio>
#include <ctime>

namespace scoops::model {

namespace {
bool tracking(std::string_view param) {
    const auto name = param.substr(0, param.find('='));
    if (name.starts_with("utm_")) return true;
    for (const auto* t : {"fbclid", "gclid", "dclid", "msclkid", "igshid", "mc_cid", "mc_eid", "cmpid",
                          "ref_src", "smid"})
        if (name == t) return true;
    return false;
}

// Noon, so a day stays the same day whatever the clocks do.
std::optional<std::int64_t> noon(int y, int m, int d) {
    if (y < 1970 || y > 2200 || m < 1 || m > 12 || d < 1 || d > 31) return std::nullopt;
    std::tm tm{};
    tm.tm_year = y - 1900;
    tm.tm_mon = m - 1;
    tm.tm_mday = d;
    tm.tm_hour = 12;
    tm.tm_isdst = -1;
    const auto t = std::mktime(&tm);
    if (t == -1 || tm.tm_mday != d) return std::nullopt;   // 31 April
    return static_cast<std::int64_t>(t);
}
}  // namespace

std::string link_key(std::string_view url) {
    const auto host = site(url);
    if (host.empty()) return "";
    auto rest = url.substr(url.find("://") + 3);
    rest = rest.substr(0, rest.find('#'));
    const auto cut = rest.find_first_of("/?");
    rest = cut == std::string_view::npos ? std::string_view{} : rest.substr(cut);
    const auto q = rest.find('?');
    std::string path(rest.substr(0, q));
    while (!path.empty() && path.back() == '/') path.pop_back();
    std::string query;
    if (q != std::string_view::npos) {
        auto left = rest.substr(q + 1);
        while (!left.empty()) {
            const auto amp = left.find('&');
            const auto one = left.substr(0, amp);
            if (!one.empty() && !tracking(one)) query += (query.empty() ? "?" : "&") + std::string(one);
            left = amp == std::string_view::npos ? std::string_view{} : left.substr(amp + 1);
        }
    }
    return host + path + query;
}

std::optional<Age> read_age(std::string_view words, std::int64_t now) {
    const std::string s(words);
    int n = 0, y = 0, m = 0, d = 0;
    char w[16] = {};
    if (std::sscanf(s.c_str(), "%d %15[a-z] ago", &n, w) == 2 && s.ends_with(" ago") && n >= 0 && n < 100000) {
        std::string unit(w);
        if (unit.ends_with('s')) unit.pop_back();
        if (unit == "minute" || unit == "min") return Age{now - std::int64_t{n} * 60, false};
        if (unit == "hour")  return Age{now - std::int64_t{n} * 3600, false};
        if (unit == "day")   return Age{now - std::int64_t{n} * 86400, true};
        if (unit == "week")  return Age{now - std::int64_t{n} * 7 * 86400, true};
        return std::nullopt;                        // "2 months ago" says too little
    }
    if (std::sscanf(s.c_str(), "%4d-%2d-%2d", &y, &m, &d) == 3) {
        if (const auto t = noon(y, m, d)) return Age{*t, true};
        return std::nullopt;
    }
    char month[16] = {};
    if (std::sscanf(s.c_str(), "%15[A-Za-z]%*[. ]%d, %d", month, &d, &y) == 3) {
        static constexpr std::array<std::string_view, 12> names = {
            "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
        std::string three(month);
        three.resize(3);
        for (char& c : three) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (std::size_t i = 0; i < names.size(); ++i)
            if (names[i] == three)
                if (const auto t = noon(y, static_cast<int>(i) + 1, d)) return Age{*t, true};
    }
    return std::nullopt;
}

void SourceBook::add(const Hit& hit, std::int64_t now) {
    const auto key = link_key(hit.url);
    if (key.empty()) return;
    Source s{hit.title, hit.url, std::nullopt, false};
    if (const auto age = read_age(hit.page_age, now)) {
        s.time = age->time;
        s.day_only = age->day_only;
    }
    m_by_key.try_emplace(key, std::move(s));
}

std::optional<Source> SourceBook::find(std::string_view url) const {
    const auto it = m_by_key.find(link_key(url));
    if (it == m_by_key.end()) return std::nullopt;
    return it->second;
}

}  // namespace scoops::model
