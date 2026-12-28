#pragma once
#include "model/Scoop.hpp"
#include "widgets/Clamp.hpp"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/spinner.h>

#include <string>
#include <vector>

// NewsPage -- a page title with Refresh beside it, lines under it, and the cards.
// Given scoops already chosen and in order (model/Order); it never sorts.
namespace scoops {

class Details;
class Learning;
class ScoopCard;

class NewsPage : public Gtk::ScrolledWindow {
public:
    NewsPage(const std::string& id, const std::string& title, const std::string& sub);

    // A card already here is kept, so a half-written comment stays in its box.
    void show_scoops(const std::vector<model::Scoop>& scoops, Learning& learning, Details& details);
    void set_empty(const std::string& plain_sentence);    // shown only when there are no cards
    void refresh_choices();                               // thumbs, comments: the order stays
    void set_status(const std::string& plain_sentence);   // empty hides it
    void set_opposing(bool only);                         // how its button reads
    void set_busy(bool busy);                             // the spinner, and Refresh greyed
    // "Fetched 5 min ago by ...". `rest` follows the age; time 0 hides the line.
    void set_fetched(std::int64_t time, const std::string& rest);

private:
    void show_age();
    bool tick();                                          // once a minute: the times

    Gtk::Box                m_column{Gtk::Orientation::VERTICAL, 14};
    widgets::Clamp          m_clamp{m_column, 820};       // after m_column: it goes first
    Gtk::Button             m_refresh{"Refresh"}, m_opposing;
    Gtk::Spinner            m_spinner;
    Gtk::Label              m_fetched;
    std::int64_t            m_fetched_at = 0;
    std::string             m_fetched_rest;
    Gtk::Label              m_status;
    Gtk::Box                m_list{Gtk::Orientation::VERTICAL, 14};
    Gtk::Label              m_empty;
    std::vector<ScoopCard*> m_cards;                      // owned by m_list
};

}  // namespace scoops
