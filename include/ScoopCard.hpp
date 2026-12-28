#pragma once
#include "Gauge.hpp"
#include "model/Notes.hpp"
#include "model/Scoop.hpp"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>

#include <cstdint>
#include <string>
#include <vector>

// ScoopCard -- one story: headline, sentences, what is disputed and who says
// what, source links with times, the gauge, and what Scott thinks of it: thumbs,
// Not interested, comments. It shows a Scoop and what Learning knows of it, and
// decides nothing.
namespace scoops {

class Learning;

class ScoopCard : public Gtk::Box {
public:
    ScoopCard(const model::Scoop& scoop, Learning& learning, std::int64_t now);

    std::int64_t scoop_id() const { return m_scoop.id; }
    void refresh_times(std::int64_t now);   // "5 min ago" gets older
    void refresh_choices();                 // thumbs, Not interested, comments, the gauge

private:
    void add_text(const std::string& text);
    void add_dispute(const std::string& who_says);
    void add_choices();
    void show_comment(model::Notes::Id id, const model::Note& note);
    void on_send();
    void refresh_gauge();

    model::Scoop m_scoop;
    Learning&    m_learning;
    std::string  m_sources_markup;
    Gtk::Label   m_source_line;
    Gauge        m_gauge;
    Gtk::Button  m_up, m_down, m_hide, m_say{"Comment"};
    Gtk::Box     m_write{Gtk::Orientation::HORIZONTAL, 8};
    Gtk::Entry   m_words;
    Gtk::Box     m_comments{Gtk::Orientation::VERTICAL, 8};
    std::string  m_comments_shown;          // what m_comments was built from
};

// "card fees, interest +1" or "card fees, for “Fees should be capped” +2".
std::string weight_words(const std::string& subject, model::Axis axis, const std::string& position, int value);
std::string signed_number(int n);           // "+2", "0", "−3"

}  // namespace scoops
