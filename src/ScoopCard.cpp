#include "ScoopCard.hpp"
#include "Gauge.hpp"
#include "Details.hpp"
#include "Learning.hpp"
#include "model/Usage.hpp"

#include <glibmm/markup.h>
#include <gtkmm/image.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>

namespace scoops {

namespace {
void wrap(Gtk::Label& l) {
    l.set_xalign(0.0f);
    l.set_wrap(true);
    l.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
}

// A pressed thumb turns into a check mark, so it is not told by color only
// (RULES 21), and stays the same size, so nothing moves under the pointer.
void paint_thumb(Gtk::Button& b, const char* icon, const char* words, bool lit) {
    auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
    auto* image = Gtk::make_managed<Gtk::Image>();
    image->set_from_icon_name(lit ? "object-select-symbolic" : icon);
    row->append(*image);
    row->append(*Gtk::make_managed<Gtk::Label>(words));
    b.set_child(*row);
    b.set_tooltip_text(lit ? "Press again to take it back" : "About the subject, not whether you agree");
    if (lit) b.add_css_class("lit"); else b.remove_css_class("lit");
}

std::string source_links(const std::vector<model::Source>& sources, std::int64_t now) {
    std::string out;
    for (const auto& s : sources) {
        const auto site = model::site(s.url);
        if (site.empty()) continue;                      // never a link to anything but the web
        if (!out.empty()) out += "   \u00b7   ";
        out += "<a href=\"" + Glib::Markup::escape_text(s.url) + "\" title=\"" +
               Glib::Markup::escape_text(Glib::Markup::escape_text(s.title)) + "\">" +
               Glib::Markup::escape_text(site) + "</a> " + model::when(now, s);
    }
    return out;
}
}  // namespace

std::string signed_number(int n) {
    return n > 0 ? "+" + std::to_string(n) : n < 0 ? "\u2212" + std::to_string(std::abs(n)) : "0";
}

std::string weight_words(const std::string& subject, model::Axis axis, const std::string& position, int value) {
    if (axis == model::Axis::Interest) return subject + ", interest " + signed_number(value);
    return subject + ", " + (value < 0 ? "against" : "for") + " \u201c" + position + "\u201d " + signed_number(value);
}

ScoopCard::ScoopCard(const model::Scoop& scoop, Learning& learning, Details& details, std::int64_t now)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 8), m_scoop(scoop), m_learning(learning), m_details(details),
      m_gauge({[this](int stop) { m_learning.correct(m_scoop, stop); },
               [this] { m_learning.take_back_correction(m_scoop.id); },
               [this] { m_learning.read_gauge_again(); }}) {
    set_name("card." + std::to_string(scoop.id));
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
            if (!run.empty()) add_text(*this, run);
            run.clear();
            add_dispute(*this, d.who_says);
        }
    }
    if (!run.empty()) add_text(*this, run);

    m_source_line.add_css_class("source");
    wrap(m_source_line);
    append(m_source_line);
    refresh_times(now);

    m_tell.add_css_class("ghost");
    m_tell.add_css_class("small");
    m_tell.set_halign(Gtk::Align::START);
    m_tell.signal_clicked().connect([this] {
        m_open = !m_open;
        if (m_open) m_details.want(m_scoop);
        refresh_more();
    });
    append(m_tell);
    m_more.add_css_class("more");
    append(m_more);
    append(m_gauge);
    add_choices();
}

void ScoopCard::add_choices() {
    auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    row->add_css_class("choices");
    for (auto* b : {&m_up, &m_down, &m_hide, &m_say}) {
        b->add_css_class("ghost");
        b->add_css_class("small");
        row->append(*b);
    }
    append(*row);
    m_up.signal_clicked().connect([this] { m_learning.thumb(m_scoop, true); });
    m_down.signal_clicked().connect([this] { m_learning.thumb(m_scoop, false); });
    m_hide.signal_clicked().connect([this] {
        if (m_hide.has_css_class("lit")) m_learning.show_again(model::main_subject(m_scoop));
        else                             m_learning.hide(m_scoop);
    });
    m_hide.set_visible(!model::main_subject(m_scoop).empty());

    append(m_comments);
    m_words.set_hexpand(true);
    m_words.set_max_length(1000);
    m_words.set_placeholder_text("What do you think of this story?");
    m_words.signal_activate().connect(sigc::mem_fun(*this, &ScoopCard::on_send));
    auto* send = Gtk::make_managed<Gtk::Button>("Send");
    send->add_css_class("ghost");
    send->add_css_class("small");
    send->signal_clicked().connect(sigc::mem_fun(*this, &ScoopCard::on_send));
    m_write.append(m_words);
    m_write.append(*send);
    m_write.set_visible(false);
    append(m_write);
    m_say.set_tooltip_text("Claude reads your comment and learns from it. It costs a fraction of a cent.");
    m_say.signal_clicked().connect([this] {
        m_write.set_visible(!m_write.get_visible());
        if (m_write.get_visible()) m_words.grab_focus();
    });
    refresh_choices();
}

void ScoopCard::on_send() {
    std::string words = m_words.get_text();
    const auto space = [](unsigned char c) { return std::isspace(c) != 0; };
    words.erase(words.begin(), std::find_if_not(words.begin(), words.end(), space));
    while (!words.empty() && space(static_cast<unsigned char>(words.back()))) words.pop_back();
    if (words.empty()) return;
    if (!m_learning.comment(m_scoop, words)) return;     // not saved: the words stay in the box
    m_words.set_text("");
    m_write.set_visible(false);
}

void ScoopCard::refresh_gauge() {
    const auto g = m_learning.gauge(m_scoop.id);
    Gauge::Reading r{g.score, "", g.reason, g.by_scott, false};
    if (g.score)        r.words = model::stop_name(*g.score);
    else if (g.reading) r.words = "Reading\u2026";
    else                r.words = "No read yet";
    if (!g.trouble.empty()) {
        r.why = g.trouble + " Click the gauge for another try.";
        r.again = true;
    }
    m_gauge.show_reading(r);
}

void ScoopCard::refresh_choices() {
    refresh_gauge();
    refresh_more();
    const auto& notes = m_learning.notes();
    const int thumb = model::notes::thumb_of(notes, m_scoop.id);
    paint_thumb(m_up, "scoops-thumb-up-symbolic", "More like this", thumb > 0);
    paint_thumb(m_down, "scoops-thumb-down-symbolic", "Less like this", thumb < 0);

    const auto subject = model::main_subject(m_scoop);
    const auto hidden = model::hidden_subjects(notes);
    const bool off = std::any_of(hidden.begin(), hidden.end(),
                                 [&](const auto& h) { return model::same_subject(h, subject); });
    m_hide.set_label(off ? "Hidden from My interests" : "Not interested");
    m_hide.set_tooltip_text(off ? "Show stories about \u201c" + subject + "\u201d again"
                                : "Keep stories about \u201c" + subject + "\u201d off My interests");
    if (off) m_hide.add_css_class("lit"); else m_hide.remove_css_class("lit");

    // Built again only when something about them changed.
    std::vector<std::pair<model::Notes::Id, const model::Note*>> mine;
    std::string shown;
    for (const auto& [id, n] : notes.all()) {
        if (n.kind != model::Note::Kind::Comment || n.scoop != m_scoop.id) continue;
        mine.emplace_back(id, &n);
        shown += std::to_string(id) + '\n' + n.text + '\n' + n.meaning + '\n' + n.tone + '\n' +
                 (n.read ? "read" : m_learning.reading(id) ? "reading" : m_learning.trouble(id)) + '\n';
        for (const auto& e : n.evidence) shown += weight_words(e.subject, e.axis, e.position, e.step) + '\n';
    }
    if (shown == m_comments_shown) return;
    m_comments_shown = shown;
    while (auto* c = m_comments.get_first_child()) m_comments.remove(*c);
    for (const auto& [id, n] : mine) show_comment(id, *n);
    m_comments.set_visible(!mine.empty());
}

void ScoopCard::show_comment(model::Notes::Id id, const model::Note& note) {
    auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
    box->add_css_class("comment");
    const auto line = [box](const std::string& words, const char* css) {
        auto* l = Gtk::make_managed<Gtk::Label>(words);
        l->add_css_class(css);
        wrap(*l);
        box->append(*l);
    };
    line("You: " + note.text, "scoop-text");
    if (note.read) {
        line("Taken to mean: " + note.meaning, "card-sub");
        for (const auto& e : note.evidence)
            line("Learned: " + weight_words(e.subject, e.axis, e.position, e.step) + ".", "card-sub");
        if (!note.tone.empty()) line("Wording to avoid: \u201c" + note.tone + "\u201d", "card-sub");
        if (note.evidence.empty() && note.tone.empty()) line("Nothing learned from it.", "card-sub");
    } else if (m_learning.reading(id)) {
        line("Claude is reading it\u2026", "card-sub");
    } else {
        const auto why = m_learning.trouble(id);
        line("Saved, not read yet." + (why.empty() ? "" : " " + why), "card-sub");
        auto* again = Gtk::make_managed<Gtk::Button>("Try again");
        again->add_css_class("ghost");
        again->add_css_class("small");
        again->set_halign(Gtk::Align::START);
        again->signal_clicked().connect([this, id] { m_learning.read_again(id); });
        box->append(*again);
    }
    m_comments.append(*box);
}

void ScoopCard::add_text(Gtk::Box& to, const std::string& text) {
    auto* l = Gtk::make_managed<Gtk::Label>(text);
    l->add_css_class("scoop-text");
    wrap(*l);
    to.append(*l);
}

void ScoopCard::add_dispute(Gtk::Box& to, const std::string& who_says) {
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
    to.append(*row);
}

void ScoopCard::refresh_times(std::int64_t now) {
    if (const auto out = source_links(m_scoop.sources, now); out != m_sources_markup) {
        m_sources_markup = out;              // only when changed: keeps the keyboard's place on a link
        m_source_line.set_markup(out);
    }
    if (m_more_sources)
        if (const auto d = m_details.get(m_scoop.id).detail)
            if (const auto out = source_links(d->sources, now); out != m_more_sources->get_label().raw())
                m_more_sources->set_markup(out);
}

void ScoopCard::refresh_more() {
    const auto state = m_details.get(m_scoop.id);
    // Trouble closes nothing and is not retried by itself: the button offers it.
    const bool failed = !state.trouble.empty();
    if (failed) m_open = false;              // so the next press asks again
    m_tell.set_label(m_open ? "Show less" : failed ? "Try again" : "Tell me more");
    m_tell.set_tooltip_text(state.detail ? "" : "Claude searches for a longer account of this story. "
                                                "It costs a few cents, once.");
    const std::string shown = !m_open && !failed ? "" : state.detail ? "detail" : state.doing + "\n" + state.trouble;
    m_more.set_visible(m_open || failed);
    if (shown == m_more_shown) return;
    m_more_shown = shown;
    m_more_sources = nullptr;
    while (auto* c = m_more.get_first_child()) m_more.remove(*c);
    if (!state.detail) {
        if (!shown.empty()) add_text(m_more, failed ? state.trouble : state.doing + "\u2026");
        return;
    }
    const auto& d = *state.detail;
    for (int i = 0; i < static_cast<int>(d.paragraphs.size()); ++i) {
        add_text(m_more, d.paragraphs[static_cast<std::size_t>(i)]);
        for (const auto& e : d.disputes)
            if (e.sentence == i) add_dispute(m_more, e.who_says);
    }
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    m_more_sources = Gtk::make_managed<Gtk::Label>();
    m_more_sources->add_css_class("source");
    wrap(*m_more_sources);
    m_more_sources->set_markup(source_links(d.sources, now));
    m_more.append(*m_more_sources);
    auto* by = Gtk::make_managed<Gtk::Label>("Written " + model::ago(now, d.time) + " by " + model::model_name(d.model) + ".");
    by->add_css_class("card-sub");
    wrap(*by);
    m_more.append(*by);
}

}  // namespace scoops
