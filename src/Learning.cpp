#include "Learning.hpp"
#include "Log.hpp"

#include <glibmm/main.h>

#include <ctime>

namespace scoops {

namespace verb = model::notes;

namespace {
std::int64_t now() { return static_cast<std::int64_t>(std::time(nullptr)); }
}  // namespace

Learning::Learning(model::Store& store) : m_store(store), m_notes(&store), m_journal(m_notes) {
    m_notes.set_door([this] { return m_journal.open(); });
    if (const auto why = m_notes.load(); !why.empty())
        if (auto lg = log::get(log::Area::Store)) lg->error("notes: {}", why);
    m_notes.set_on_change([this] { queue_change(); });
    m_journal.set_on_change([this] { queue_change(); });
    m_reader.signal_done().connect(sigc::mem_fun(*this, &Learning::on_read));
}

Learning::~Learning() = default;

void Learning::queue_change() {
    if (m_queued) return;
    m_queued = true;
    Glib::signal_idle().connect_once(sigc::track_object([this] {
        m_queued = false;
        m_changed.emit();
        if (const auto why = m_notes.take_trouble(); !why.empty())
            m_say.emit("Scoops could not save that: " + why + ".");
    }, *this));
}

void Learning::thumb(const model::Scoop& s, bool up) {
    verb::thumb(m_journal, m_notes, s, up, now());
    queue_change();                              // even if nothing was written: the button must show the truth
}

void Learning::hide(const model::Scoop& s) {
    if (verb::hide(m_journal, m_notes, s, now()))
        m_say.emit("Stories about \u201c" + model::main_subject(s) +
                   "\u201d stay off My interests. Ctrl+Z takes it back.");
    queue_change();
}

void Learning::show_again(const std::string& subject) { verb::show_again(m_journal, m_notes, subject); }

bool Learning::comment(const model::Scoop& s, const std::string& text) {
    // Saved first, so it is never lost; then read.
    const auto id = verb::comment(m_journal, m_notes, s, text, now());
    if (id) send(id);
    queue_change();
    return id != 0;
}

void Learning::edit_meaning(model::Notes::Id id, const std::string& m) { verb::edit_meaning(m_journal, m_notes, id, m); }
void Learning::set_weight(const model::Weight& w, int value) { verb::set_weight(m_journal, m_notes, w, value, now()); }
void Learning::erase(model::Notes::Id id) { verb::erase(m_journal, m_notes, id); }
void Learning::erase_subject(const std::string& subject) { verb::erase_subject(m_journal, m_notes, subject); }
void Learning::erase_tone(model::Notes::Id id) { verb::erase_tone(m_journal, m_notes, id); }

void Learning::undo() {
    if (const auto r = m_journal.undo(); r.done) m_say.emit("Undone: " + r.label + ".");
}
void Learning::redo() {
    if (const auto r = m_journal.redo(); r.done) m_say.emit("Done again: " + r.label + ".");
}

void Learning::read_again(model::Notes::Id id) {
    send(id);
    queue_change();
}

void Learning::send(model::Notes::Id id) {
    const auto note = m_notes.get(id);
    if (!note || note->read) return;
    m_troubles.erase(id);
    const auto scoop = m_store.scoop(note->scoop);
    if (!scoop || !*scoop) {
        m_troubles[id] = "The story it was about could not be read.";
        return;
    }
    m_reader.read(id, model::distill_input(m_model, *note, **scoop, m_notes));
}

void Learning::on_read(const Reader::Result& r) {
    if (r.usage != model::Usage{}) {
        if (const auto saved = m_store.add_usage(now(), "comment", r.model, r.usage); !saved)
            if (auto lg = log::get(log::Area::Store)) lg->error("usage not saved: {}", saved.error());
        m_spent.emit();
    }
    if (r.trouble.empty()) {
        verb::arrived(m_journal, m_notes, r.id, r.what.meaning, r.what.tone, r.what.evidence);
        if (auto lg = log::get(log::Area::Net))      // counts only: RULES 16
            lg->info("comment read: {} weight(s), {} refused", r.what.evidence.size(), r.what.refused);
    } else {
        m_troubles[r.id] = r.trouble;
        if (r.needs_key) m_needs_key.emit();
    }
    queue_change();
}

std::string Learning::trouble(model::Notes::Id id) const {
    const auto it = m_troubles.find(id);
    return it == m_troubles.end() ? "" : it->second;
}

std::string Learning::headline(std::int64_t id) {
    if (const auto it = m_headlines.find(id); it != m_headlines.end()) return it->second;
    const auto s = m_store.scoop(id);
    return m_headlines[id] = s && *s ? (*s)->headline : "";
}

}  // namespace scoops
