#pragma once
// model/Sample.hpp -- made-up stories from a made-up place, so the cards can be
// seen before anything is fetched. Goes when the first real fetch works (s003).
#include "model/Scoop.hpp"

namespace scoops::model {

// 15 scoops, times counted back from `now`. Every link is example.com, .org or
// .net, which are set aside for examples and open a real, empty page.
Batch sample_batch(std::int64_t now);

}  // namespace scoops::model
