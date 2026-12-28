#include "model/Order.hpp"

#include <algorithm>

namespace scoops::model::order {

std::vector<Scoop> importance(std::vector<Scoop> scoops) {
    std::stable_sort(scoops.begin(), scoops.end(),
                     [](const Scoop& a, const Scoop& b) { return a.rank < b.rank; });
    if (scoops.size() > kShown) scoops.resize(kShown);
    return scoops;
}

}  // namespace scoops::model::order
