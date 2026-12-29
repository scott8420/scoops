#include "LearnedPage.hpp"
#include "Learning.hpp"
#include "ScoopCard.hpp"

#include <gtkmm/entry.h>
#include <gtkmm/root.h>

#include <ctime>
#include <utility>

namespace scoops {

namespace {
Gtk::Label* text(const std::string& words, const char* css) {
    auto* l = Gtk::make_managed<Gtk::Label>(words);
    l->add_css_class(css);
    l->set_xalign(0.0f);
    l->set_wrap(true);
    l->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    l->set_hexpand(true);
    return l;
}

Gtk::Box* new_card(int gap) {
    auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, gap);
    card->add_css_class("card");
    return card;
}

std::string quoted(const std::string& s) { return "\u201c" + s + "\u201d"; }

Gtk::Widget* named(Gtk::Widget& in, const Glib::ustring& name) {
    for (auto* c = in.get_first_child(); c; c = c->get_next_sibling()) {
        if (c->get_name() == name) return c;
        if (auto* found = named(*c, name)) return found;
    }
    return nullptr;
}
}  // namespace

LearnedPage::LearnedPage(const std::string& title, const std::string& sub) {
    set_name("learned");
    set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    m_column.add_css_class("news-column");
    m_column.append(*text(title, "hero-title"));
    m_column.append(*text(sub, "hero-sub"));
    m_column.append(m_list);
    set_child(m_clamp);
    signal_map().connect(sigc::mem_fun(*this, &LearnedPage::draw));
}

void LearnedPage::set_learning(Learning& l) { m_learning = &l; }

void LearnedPage::refresh() {
    if (get_mapped()) draw();
}

Gtk::Button* LearnedPage::button(const std::string& label, const std::string& name, const std::string& tip,
                                 std::function<void()> press) {
    auto* b = Gtk::make_managed<Gtk::Button>(label);
    b->set_name(name);
    b->add_css_class("ghost");
    b->add_css_class("small");
    b->set_valign(Gtk::Align::CENTER);
    if (!tip.empty()) b->set_tooltip_text(tip);
    b->signal_clicked().connect(std::move(press));
    return b;
}

void LearnedPage::heading(const std::string& title, const std::string& sub) {
    auto* head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
    head->set_margin_top(10);
    head->append(*text(title, "scoop-headline"));
    head->append(*text(sub, "card-sub"));
    m_list.append(*head);
}

void LearnedPage::draw() {
    if (!m_learning) return;
    // Where the keyboard was, to put it back after.
    Glib::ustring focus;
    for (auto* w = get_root() ? get_root()->get_focus() : nullptr; w && w != this; w = w->get_parent())
        if (const auto n = w->get_name(); n.find("learned.") == 0) { focus = n; break; }

    while (auto* c = m_list.get_first_child()) m_list.remove(*c);
    const auto& notes = m_learning->notes();
    if (!model::anything_learned(notes)) {
        m_list.append(*text("Nothing yet. Press a thumb or leave a comment on a story, and what Scoops "
                            "learns from it shows up here.", "dim"));
        return;
    }

    const auto all = model::weights(notes);
    if (!all.empty()) {
        heading("Subjects", "Interest decides the order on My interests. For and against move the gauge, and go only to the request "
                            "that reads it. Neither one is ever sent to the request that writes the news.");
        for (std::size_t i = 0; i < all.size();) {
            std::vector<model::Weight> one;
            const auto start = i;
            while (i < all.size() && model::same_subject(all[i].subject, all[start].subject)) one.push_back(all[i++]);
            draw_subject(one);
        }
    }

    Gtk::Box* card = nullptr;
    for (const auto& subject : model::hidden_subjects(notes)) {
        if (!card) {
            heading("Not interested", "Stories on these stay off My interests. Importance still has them.");
            m_list.append(*(card = new_card(10)));
        }
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
        row->append(*text(subject, "scoop-text"));
        row->append(*button("Show again", "learned.show." + subject, "",
                            [this, subject] { m_learning->show_again(subject); }));
        card->append(*row);
    }

    card = nullptr;
    for (const auto& [id, n] : notes.all()) {
        if (n.tone.empty()) continue;
        if (!card) {
            heading("Wording to avoid", "Words from a story that you objected to. Each line below goes to the request "
                                        "that writes the news, exactly as you see it. It is the only thing from this "
                                        "page that does.");
            m_list.append(*(card = new_card(10)));
        }
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
        row->append(*text("Avoid wording like \"" + n.tone + "\".", "scoop-text"));
        row->append(*button("Erase", "learned.tone." + std::to_string(id), "Stop sending this",
                            [this, id] { m_learning->erase_tone(id); }));
        card->append(*row);
    }

    bool any = false;
    for (auto it = notes.all().rbegin(); it != notes.all().rend(); ++it) {     // newest first
        if (it->second.kind != model::Note::Kind::Comment) continue;
        if (!std::exchange(any, true)) heading("Your comments", "Erasing one takes back what was learned from it.");
        draw_comment(it->first, it->second);
    }
    if (focus.empty()) return;
    auto* w = named(m_list, focus);
    if (!w && m_editing) w = named(m_list, "learned.entry." + std::to_string(m_editing));   // just opened
    if (w) w->grab_focus();
}

void LearnedPage::draw_subject(const std::vector<model::Weight>& weights) {
    const auto& subject = weights.front().subject;
    auto* card = new_card(8);
    auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    top->append(*text(subject, "card-title"));
    const bool open = m_open.contains(subject);
    top->append(*button(open ? "Close" : "Why?", "learned.open." + subject, "The comments and thumbs behind it",
                        [this, subject] {
                            if (!m_open.erase(subject)) m_open.insert(subject);
                            m_learning->redraw();
                        }));
    top->append(*button("Erase", "learned.erase." + subject, "Forget this subject. Your comments stay.",
                        [this, subject] { m_learning->erase_subject(subject); }));
    card->append(*top);

    for (const auto& w : weights) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        const bool view = w.axis == model::Axis::View;
        const std::string says =
            view ? (w.value > 0 ? "For " : w.value < 0 ? "Against " : "Neither for nor against ") + quoted(w.position)
                 : (w.value > 0 ? "More of this" : w.value < 0 ? "Less of this" : "No more, no less");
        row->append(*text(says, "scoop-text"));
        const std::string name = "learned." + std::string(view ? "view." : "interest.") + subject + "." + w.position;
        auto* less = button("\u2212", name + ".less", view ? "More against" : "Less of this",
                            [this, w] { m_learning->set_weight(w, w.value - 1); });
        auto* more = button("+", name + ".more", view ? "More for" : "More of this",
                            [this, w] { m_learning->set_weight(w, w.value + 1); });
        less->set_sensitive(w.value > -model::kMostWeight);
        more->set_sensitive(w.value < model::kMostWeight);
        auto* number = Gtk::make_managed<Gtk::Label>(signed_number(w.value));
        number->add_css_class("weight");
        number->set_width_chars(3);
        row->append(*less);
        row->append(*number);
        row->append(*more);
        card->append(*row);
    }
    if (open) {
        std::set<model::Notes::Id> behind;
        for (const auto& w : weights) behind.insert(w.from.begin(), w.from.end());
        for (const auto id : behind)
            if (const auto n = m_learning->notes().get(id)) draw_behind(*card, id, *n, subject);
    }
    m_list.append(*card);
}

void LearnedPage::draw_behind(Gtk::Box& in, model::Notes::Id id, const model::Note& note, const std::string& subject) {
    using Kind = model::Note::Kind;
    auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
    row->add_css_class("comment");
    auto* words = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
    const auto headline = note.scoop ? m_learning->headline(note.scoop) : "";
    words->append(*text(note.kind == Kind::Comment ? "You: " + note.text
                        : note.kind == Kind::Set   ? "You set it by hand."
                        : (note.kind == Kind::Up ? "Thumbs up on " : "Thumbs down on ") + quoted(headline),
                        "scoop-text"));
    if (note.kind == Kind::Comment) words->append(*text("On " + quoted(headline), "card-sub"));
    for (const auto& e : note.evidence)
        if (model::same_subject(e.subject, subject))
            words->append(*text(std::string(e.axis == model::Axis::View ? "For or against: " : "Interest: ") +
                                signed_number(e.step), "card-sub"));
    row->append(*words);
    row->append(*button("Erase", "learned.behind." + subject + "." + std::to_string(id),
                        "Erase this and what it added", [this, id] { m_learning->erase(id); }));
    in.append(*row);
}

void LearnedPage::draw_comment(model::Notes::Id id, const model::Note& note) {
    const auto n = std::to_string(id);
    auto* card = new_card(5);
    auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    top->append(*text(note.text, "card-title"));
    card->append(*top);
    card->append(*text("On " + quoted(m_learning->headline(note.scoop)) + ", " +
                       model::ago(static_cast<std::int64_t>(std::time(nullptr)), note.time), "card-sub"));

    if (!note.read) {
        const auto why = m_learning->trouble(id);
        const bool reading = m_learning->reading(id);
        card->append(*text(reading ? "Claude is reading it\u2026"
                                   : "Saved, not read yet." + (why.empty() ? "" : " " + why), "scoop-text"));
        if (!reading)
            top->append(*button("Try again", "learned.again." + n, "", [this, id] { m_learning->read_again(id); }));
    } else if (m_editing == id) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        auto* entry = Gtk::make_managed<Gtk::Entry>();
        entry->set_name("learned.entry." + n);
        entry->set_text(m_draft);
        entry->set_hexpand(true);
        entry->signal_changed().connect([this, entry] { m_draft = entry->get_text(); });
        const auto save = [this, id] {
            m_editing = 0;
            m_learning->edit_meaning(id, m_draft);
            m_learning->redraw();
        };
        entry->signal_activate().connect(save);
        row->append(*entry);
        row->append(*button("Save", "learned.save." + n, "", save));
        row->append(*button("Cancel", "learned.cancel." + n, "", [this] {
            m_editing = 0;
            m_learning->redraw();
        }));
        card->append(*row);
    } else {
        card->append(*text("Taken to mean: " + note.meaning, "scoop-text"));
        for (const auto& e : note.evidence)
            card->append(*text("Learned: " + weight_words(e.subject, e.axis, e.position, e.step) + ".", "card-sub"));
        top->append(*button("Edit meaning", "learned.edit." + n, "", [this, id, meaning = note.meaning] {
            m_editing = id;
            m_draft = meaning;
            m_learning->redraw();
        }));
    }
    top->append(*button("Erase", "learned.comment." + n, "Erase it and what was learned from it",
                        [this, id] { m_learning->erase(id); }));
    m_list.append(*card);
}

}  // namespace scoops
