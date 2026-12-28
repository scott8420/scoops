#include "Gauge.hpp"

#include <gtkmm/centerbox.h>
#include <gtkmm/label.h>

namespace scoops {

namespace {
Gtk::Label* words(const char* text, const char* css) {
    auto* l = Gtk::make_managed<Gtk::Label>(text);
    l->add_css_class(css);
    return l;
}
}  // namespace

Gauge::Gauge() : Gtk::Box(Gtk::Orientation::VERTICAL, 5) {
    set_name("card.gauge");
    add_css_class("gauge-strip");

    auto* top = Gtk::make_managed<Gtk::CenterBox>();
    top->set_start_widget(*words("Fit with your views", "gauge-title"));
    top->set_end_widget(*words("No read yet", "gauge-read"));
    append(*top);

    auto* track = Gtk::make_managed<Gtk::Box>();
    track->add_css_class("gauge-track");
    append(*track);

    auto* ends = Gtk::make_managed<Gtk::CenterBox>();
    ends->set_start_widget(*words("Opposes", "gauge-end"));
    ends->set_center_widget(*words("Neutral", "gauge-end"));
    ends->set_end_widget(*words("Agrees", "gauge-end"));
    append(*ends);
}

}  // namespace scoops
