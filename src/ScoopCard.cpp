#include "ScoopCard.hpp"
#include "Gauge.hpp"

#include <glibmm/markup.h>

namespace scoops {

namespace {
void wrap(Gtk::Label& l) {
    l.set_xalign(0.0f);
    l.set_wrap(true);
    l.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
}
}  // namespace

ScoopCard::ScoopCard(const model::Scoop& scoop, std::int64_t now)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 8), m_sources(scoop.sources) {
    set_name("card." + std::to_string(scoop.rank));
    add_css_class("card");
    add_css_class("scoop");

    auto* headline = Gtk::make_managed<Gtk::Label>(scoop.headline);
    headline->add_css_class("scoop-headline");
    wrap(*headline);
    append(*headline);

    // Sentences run on as one paragraph until a disputed one; its mark comes
    // straight after it, so it is clear which sentence is meant.
    std::string run;
    for (int i = 0; i < static_cast<int>(scoop.sentences.size()); ++i) {
        if (!run.empty()) run += ' ';
        run += scoop.sentences[static_cast<std::size_t>(i)];
        for (const auto& d : scoop.disputes) {
            if (d.sentence != i) continue;
            if (!run.empty()) add_text(run);
            run.clear();
            add_dispute(d.who_says);
        }
    }
    if (!run.empty()) add_text(run);

    m_source_line.add_css_class("source");
    wrap(m_source_line);
    append(m_source_line);
    refresh_times(now);

    append(*Gtk::make_managed<Gauge>());
}

void ScoopCard::add_text(const std::string& text) {
    auto* l = Gtk::make_managed<Gtk::Label>(text);
    l->add_css_class("scoop-text");
    wrap(*l);
    append(*l);
}

void ScoopCard::add_dispute(const std::string& who_says) {
    auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
    row->add_css_class("disputed");
    auto* mark = Gtk::make_managed<Gtk::Label>("Disputed");
    mark->add_css_class("disputed-mark");
    mark->set_valign(Gtk::Align::START);
    row->append(*mark);
    auto* l = Gtk::make_managed<Gtk::Label>(who_says);
    wrap(*l);
    l->set_hexpand(true);
    row->append(*l);
    append(*row);
}

void ScoopCard::refresh_times(std::int64_t now) {
    std::string out;
    for (const auto& s : m_sources) {
        const auto site = model::site(s.url);
        if (site.empty()) continue;                      // never a link to anything but the web
        if (!out.empty()) out += "   \u00b7   ";
        out += "<a href=\"" + Glib::Markup::escape_text(s.url) + "\" title=\"" +
               Glib::Markup::escape_text(Glib::Markup::escape_text(s.title)) + "\">" +
               Glib::Markup::escape_text(site) + "</a> " +
               (s.time ? model::ago(now, *s.time) : std::string("(no time given)"));
    }
    if (out == m_sources_markup) return;                 // keeps the keyboard's place on a link
    m_sources_markup = out;
    m_source_line.set_markup(out);
}

}  // namespace scoops
