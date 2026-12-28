#pragma once
#include "model/Scoop.hpp"
#include "widgets/Clamp.hpp"

#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

#include <string>
#include <vector>

// NewsPage -- a page title, a line under it, a status line, and the cards.
// Given scoops already chosen and in order (model/Order); it never sorts.
namespace scoops {

class ScoopCard;

class NewsPage : public Gtk::ScrolledWindow {
public:
    NewsPage(const std::string& id, const std::string& title, const std::string& sub);

    void show_scoops(const std::vector<model::Scoop>& scoops);
    void set_status(const std::string& plain_sentence);   // empty hides it

private:
    bool tick();                                          // once a minute: the times

    Gtk::Box                m_column{Gtk::Orientation::VERTICAL, 14};
    widgets::Clamp          m_clamp{m_column, 820};       // after m_column: it goes first
    Gtk::Label              m_status;
    Gtk::Box                m_list{Gtk::Orientation::VERTICAL, 14};
    std::vector<ScoopCard*> m_cards;                      // owned by m_list
};

}  // namespace scoops
