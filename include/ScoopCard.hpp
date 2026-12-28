#pragma once
#include "model/Scoop.hpp"

#include <gtkmm/box.h>
#include <gtkmm/label.h>

#include <cstdint>
#include <string>
#include <vector>

// ScoopCard -- one story: headline, sentences, what is disputed and who says
// what, source links with times, the gauge. It shows a Scoop and decides
// nothing.
namespace scoops {

class ScoopCard : public Gtk::Box {
public:
    ScoopCard(const model::Scoop& scoop, std::int64_t now);

    void refresh_times(std::int64_t now);   // "5 min ago" gets older

private:
    void add_text(const std::string& text);
    void add_dispute(const std::string& who_says);

    std::vector<model::Source> m_sources;
    std::string                m_sources_markup;
    Gtk::Label                 m_source_line;
};

}  // namespace scoops
