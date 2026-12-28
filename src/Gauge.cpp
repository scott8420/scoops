#include "Gauge.hpp"
#include "model/Gauge.hpp"

#include <gtkmm/button.h>
#include <gtkmm/centerbox.h>
#include <gtkmm/overlay.h>
#include <gtkmm/popover.h>

namespace scoops {

namespace {
Gtk::Label* words(const std::string& text, const char* css) {
    auto* l = Gtk::make_managed<Gtk::Label>(text);
    l->add_css_class(css);
    return l;
}
}  // namespace

Gauge::Gauge(Presses presses) : Gtk::Box(Gtk::Orientation::VERTICAL, 3), m_presses(std::move(presses)) {
    set_name("card.gauge");
    add_css_class("gauge-strip");

    auto* top = Gtk::make_managed<Gtk::CenterBox>();
    top->set_start_widget(*words("Fit with your views", "gauge-title"));
    m_words.add_css_class("gauge-read");
    top->set_end_widget(m_words);
    append(*top);

    m_track.add_css_class("gauge-track");
    m_track.set_valign(Gtk::Align::CENTER);
    m_stops.set_homogeneous(true);
    auto* line = Gtk::make_managed<Gtk::Overlay>();
    line->set_child(m_stops);                // the marker's row gives the height
    line->add_overlay(m_track);
    m_track.set_can_target(false);
    auto* ends = Gtk::make_managed<Gtk::CenterBox>();
    ends->set_start_widget(*words("Opposes", "gauge-end"));
    ends->set_center_widget(*words("Neutral", "gauge-end"));
    ends->set_end_widget(*words("Agrees", "gauge-end"));
    auto* face = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    face->append(*line);
    face->append(*ends);
    m_button.set_child(*face);
    m_button.set_has_frame(false);
    m_button.add_css_class("gauge-button");
    m_button.set_tooltip_text("Click to say how this story fits with your views");
    m_button.set_create_popup_func([this] { fill_popover(); });
    append(m_button);

    m_why.add_css_class("gauge-why");
    m_why.set_xalign(0.0f);
    m_why.set_wrap(true);
    m_why.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    append(m_why);
}

void Gauge::show_reading(const Reading& r) {
    if (m_drawn && r == m_reading) return;
    m_drawn = true;
    m_reading = r;
    m_words.set_text(r.words + (r.by_scott ? ", set by you" : ""));
    m_why.set_text(r.why);
    m_why.set_visible(!r.why.empty());
    if (r.score) m_track.add_css_class("read"); else m_track.remove_css_class("read");

    while (auto* c = m_stops.get_first_child()) m_stops.remove(*c);
    for (int stop = -model::kMostStop; stop <= model::kMostStop; ++stop) {
        auto* cell = Gtk::make_managed<Gtk::Box>();
        cell->add_css_class("gauge-cell");
        if (r.score == stop) {
            auto* marker = Gtk::make_managed<Gtk::Box>();
            marker->add_css_class("gauge-marker");
            marker->set_hexpand(true);
            marker->set_halign(stop == -model::kMostStop  ? Gtk::Align::START
                               : stop == model::kMostStop ? Gtk::Align::END
                                                          : Gtk::Align::CENTER);
            cell->append(*marker);
        }
        m_stops.append(*cell);
    }
}

void Gauge::fill_popover() {
    auto* pop = Gtk::make_managed<Gtk::Popover>();
    auto* list = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
    list->append(*words("This story and your views", "card-title"));
    const auto add = [&](const std::string& label, bool now, std::function<void()> press) {
        auto* b = Gtk::make_managed<Gtk::Button>((now ? "\u2713 " : "") + label);
        b->add_css_class("ghost");
        b->add_css_class("small");
        b->signal_clicked().connect([pop, press = std::move(press)] {
            pop->popdown();
            press();
        });
        list->append(*b);
    };
    for (int stop = model::kMostStop; stop >= -model::kMostStop; --stop)
        add(model::stop_name(stop), m_reading.by_scott && m_reading.score == stop, [this, stop] { m_presses.set(stop); });
    if (m_reading.by_scott) add("Take back my setting", false, m_presses.take_back);
    if (m_reading.again)    add("Try reading it again", false, m_presses.again);
    pop->set_child(*list);
    m_button.set_popover(*pop);
}

}  // namespace scoops
