#pragma once
#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/menubutton.h>

#include <functional>
#include <optional>
#include <string>

// Gauge -- the strip at the bottom of a card: how a story fits with Scott's
// views, never whether it is true. A white marker on a five-stop track, the
// stop's name in words, and one line of why. Its marks (.gauge-*) belong to no
// page color (RULES 20), and one marker color for every stop keeps it from
// looking like right and wrong.
//
// Clicking the track opens the five stops, to correct it (R3.5).
namespace scoops {

class Gauge : public Gtk::Box {
public:
    struct Reading {
        std::optional<int> score;            // none = grey, no marker
        std::string        words;            // "Agrees", "No read yet", "Reading..."
        std::string        why;              // may be empty
        bool               by_scott = false;
        bool               again = false;    // offer to try the reading again
        bool operator==(const Reading&) const = default;
    };
    struct Presses {
        std::function<void(int)> set;        // to this stop
        std::function<void()>    take_back;  // drop Scott's own setting
        std::function<void()>    again;
    };
    explicit Gauge(Presses presses);
    void show_reading(const Reading& r);

private:
    void fill_popover();

    Presses         m_presses;
    Reading         m_reading;
    bool            m_drawn = false;
    Gtk::Label      m_words, m_why;
    Gtk::MenuButton m_button;
    Gtk::Box        m_track, m_stops;
};

}  // namespace scoops
