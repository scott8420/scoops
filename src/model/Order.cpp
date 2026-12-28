#include "model/Order.hpp"

#include <algorithm>
#include <cctype>

namespace scoops::model::order {

std::vector<Scoop> importance(std::vector<Scoop> scoops) {
    std::stable_sort(scoops.begin(), scoops.end(),
                     [](const Scoop& a, const Scoop& b) { return a.rank < b.rank; });
    if (scoops.size() > kShown) scoops.resize(kShown);
    return scoops;
}

std::vector<Scoop> interests(std::vector<Scoop> scoops, const std::vector<Interest>& weights,
                             const std::vector<std::string>& hidden) {
    const auto is = [](const std::string& a, const std::string& b) {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
            return std::tolower(x) == std::tolower(y);
        });
    };
    const auto about = [&](const Scoop& s, const std::string& subject) {
        const auto same = [&](const std::string& t) { return is(t, subject); };
        return std::any_of(s.finer.begin(), s.finer.end(), same) || std::any_of(s.broad.begin(), s.broad.end(), same);
    };
    std::erase_if(scoops, [&](const Scoop& s) {
        return std::any_of(hidden.begin(), hidden.end(), [&](const auto& h) { return about(s, h); });
    });
    std::stable_sort(scoops.begin(), scoops.end(),
                     [](const Scoop& a, const Scoop& b) { return a.rank < b.rank; });
    if (scoops.size() > kMajor) {
        const auto score = [&](const Scoop& s) {
            int sum = 0;
            for (const auto& w : weights) if (about(s, w.subject)) sum += w.value;
            return sum;
        };
        std::stable_sort(scoops.begin() + kMajor, scoops.end(),
                         [&](const Scoop& a, const Scoop& b) { return score(a) > score(b); });
    }
    if (scoops.size() > kShown) scoops.resize(kShown);
    return scoops;
}

}  // namespace scoops::model::order
