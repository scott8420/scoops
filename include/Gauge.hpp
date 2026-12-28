#pragma once
#include <gtkmm/box.h>

// Gauge -- the strip at the bottom of a card: how a story fits with Scott's
// views, never whether it is true. Its marks (.gauge-*) belong to no page
// colour (RULES 20).
//
// So far it can only say "no read": a grey, unmarked track. The marker and the
// one-line reason join with pass 2 (s005).
namespace scoops {

class Gauge : public Gtk::Box {
public:
    Gauge();
};

}  // namespace scoops
