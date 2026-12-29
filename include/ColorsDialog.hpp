#pragma once
#include "model/Look.hpp"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/colordialogbutton.h>
#include <gtkmm/label.h>
#include <gtkmm/window.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

// ColorsDialog -- "Colors" in the menu: for each page one of the twelve tints, or
// a color of Scott's own (R9.3). It reports each pick at once and is told what
// the colors now are; it keeps nothing. Built once, hidden on close.
namespace scoops {

class ColorsDialog : public Gtk::Window {
public:
    explicit ColorsDialog(const std::vector<model::look::NavEntry>& nav);
    ~ColorsDialog() override;

    // By page id: a tint's name or "#rrggbb". `changed`: any differs from the start.
    void show_colors(const std::map<std::string, std::string>& by_page, bool changed);

    sigc::signal<void(const std::string& page, const std::string& value)>& signal_picked() { return m_picked; }
    sigc::signal<void()>&                                                  signal_reset()  { return m_reset; }

private:
    struct Row {
        std::vector<std::pair<std::string, Gtk::Button*>> swatches;
        Gtk::ColorDialogButton* own = nullptr;
        Gtk::Label*             says = nullptr;
    };
    std::map<std::string, Row> m_rows;       // by page id; the widgets are the window's
    Gtk::Box    m_page{Gtk::Orientation::VERTICAL, 12};
    Gtk::Button m_start{"Put the starting colors back"};
    bool        m_painting = false;          // show_colors is setting the controls: not a pick
    sigc::signal<void(const std::string&, const std::string&)> m_picked;
    sigc::signal<void()>                                       m_reset;
};

}  // namespace scoops
