#include "model/Notes.hpp"
#include "model/Store.hpp"

#include <algorithm>
#include <cctype>

namespace scoops::model {

std::string Notes::load() {
    if (!m_store) return "";
    auto all = m_store->notes();
    if (!all) return all.error();
    m_items = std::move(*all);
    m_last = m_items.empty() ? 0 : m_items.rbegin()->first;
    return "";
}

std::optional<Note> Notes::get(const Id& id) const {
    const auto it = m_items.find(id);
    if (it == m_items.end()) return std::nullopt;
    return it->second;
}

void Notes::put(const Id& id, const std::optional<Note>& v) {
    if (m_arriving == 0 && m_door && !m_door()) ++m_strays;
    if (m_store)
        if (const auto why = m_store->put_note(id, v); !why.empty()) {
            m_trouble = why;
            return;                          // memory never claims what the file does not hold
        }
    if (v) m_items[id] = *v;
    else   m_items.erase(id);
    if (m_changed) m_changed();
}

bool same_subject(std::string_view a, std::string_view b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
        return std::tolower(x) == std::tolower(y);
    });
}

std::vector<Weight> weights(const Notes& n) {
    std::vector<Weight> out;
    for (const auto& [id, note] : n.all())
        for (const auto& e : note.evidence) {
            auto it = std::find_if(out.begin(), out.end(), [&](const Weight& w) {
                return w.axis == e.axis && same_subject(w.subject, e.subject) && same_subject(w.position, e.position);
            });
            if (it == out.end()) {
                const auto named = std::find_if(out.begin(), out.end(), [&](const Weight& w) {
                    return same_subject(w.subject, e.subject);
                });
                out.push_back({named == out.end() ? e.subject : named->subject, e.axis, e.position, 0, 0, {}});
                it = out.end() - 1;
            }
            it->sum += e.step;
            if (it->from.empty() || it->from.back() != id) it->from.push_back(id);
        }
    for (auto& w : out) w.value = std::clamp(w.sum, -kMostWeight, kMostWeight);
    std::stable_sort(out.begin(), out.end(), [](const Weight& a, const Weight& b) {
        if (!same_subject(a.subject, b.subject))
            return std::lexicographical_compare(a.subject.begin(), a.subject.end(), b.subject.begin(), b.subject.end(),
                                                [](unsigned char x, unsigned char y) {
                                                    return std::tolower(x) < std::tolower(y);
                                                });
        return a.axis < b.axis;
    });
    return out;
}

std::vector<std::string> hidden_subjects(const Notes& n) {
    std::vector<std::string> out;
    for (const auto& [id, note] : n.all())
        if (note.kind == Note::Kind::Hide) out.push_back(note.text);
    return out;
}

std::map<std::string, std::string> page_colors(const Notes& n) {
    std::map<std::string, std::string> out;
    for (const auto& [id, note] : n.all())
        if (note.kind == Note::Kind::Color) out[note.text] = note.meaning;
    return out;
}

bool anything_learned(const Notes& n) {
    return std::any_of(n.all().begin(), n.all().end(),
                       [](const auto& e) { return e.second.kind != Note::Kind::Color; });
}

std::vector<std::string> thumb_subjects(const Scoop& s) { return s.finer.empty() ? s.broad : s.finer; }

std::string main_subject(const Scoop& s) {
    const auto all = thumb_subjects(s);
    return all.empty() ? "" : all.front();
}

std::vector<AvoidWording> tone_notes(const Notes& n, const Store& store) {
    std::vector<AvoidWording> out;
    for (const auto& [id, note] : n.all()) {
        if (note.tone.empty()) continue;
        const auto scoop = store.scoop(note.scoop);
        if (!scoop || !*scoop) continue;
        if (auto a = AvoidWording::from(note.tone, **scoop); a && std::find(out.begin(), out.end(), *a) == out.end())
            out.push_back(std::move(*a));
    }
    if (out.size() > 20) out.erase(out.begin(), out.end() - 20);
    return out;
}

namespace notes {

namespace {
std::string quoted(const std::string& s) { return "\u201c" + s + "\u201d"; }

bool is_thumb(const Note& n) { return n.kind == Note::Kind::Up || n.kind == Note::Kind::Down; }

std::optional<Notes::Id> thumb_note(const Notes& n, std::int64_t scoop) {
    for (const auto& [id, note] : n.all())
        if (is_thumb(note) && note.scoop == scoop) return id;
    return std::nullopt;
}
}  // namespace

int thumb_of(const Notes& n, std::int64_t scoop) {
    const auto id = thumb_note(n, scoop);
    return !id ? 0 : n.get(*id)->kind == Note::Kind::Up ? 1 : -1;
}

bool thumb(NoteJournal& j, Notes& n, const Scoop& s, bool up, std::int64_t now) {
    const auto kind = up ? Note::Kind::Up : Note::Kind::Down;
    const std::string name = up ? "Thumbs up" : "Thumbs down";
    const auto old = thumb_note(n, s.id);
    if (old && n.get(*old)->kind == kind)
        return j.run(up ? "Take back thumbs up" : "Take back thumbs down", {*old}, [&] { n.put(*old, std::nullopt); });
    Note note;
    note.kind = kind;
    note.scoop = s.id;
    note.time = now;
    for (const auto& subject : thumb_subjects(s)) note.evidence.push_back({subject, Axis::Interest, up ? 1 : -1, ""});
    if (old) return j.run(name, {*old}, [&] { n.put(*old, note); });
    return j.run(name, {}, [&] {
        const auto id = n.fresh_id();
        n.put(id, note);
        return std::vector<Notes::Id>{id};
    });
}

bool hide(NoteJournal& j, Notes& n, const Scoop& s, std::int64_t now) {
    const auto subject = main_subject(s);
    if (subject.empty()) return false;
    for (const auto& h : hidden_subjects(n))
        if (same_subject(h, subject)) return false;
    return j.run("Not interested in " + quoted(subject), {}, [&] {
        Note note;
        note.kind = Note::Kind::Hide;
        note.scoop = s.id;
        note.time = now;
        note.text = subject;
        const auto id = n.fresh_id();
        n.put(id, note);
        return std::vector<Notes::Id>{id};
    });
}

bool show_again(NoteJournal& j, Notes& n, const std::string& subject) {
    std::vector<Notes::Id> ids;
    for (const auto& [id, note] : n.all())
        if (note.kind == Note::Kind::Hide && same_subject(note.text, subject)) ids.push_back(id);
    return j.run("Show " + quoted(subject) + " again", ids, [&] {
        for (const auto id : ids) n.put(id, std::nullopt);
    });
}

Notes::Id comment(NoteJournal& j, Notes& n, const Scoop& s, const std::string& text, std::int64_t now) {
    Notes::Id made = 0;
    j.run("Comment", {}, [&] {
        Note note;
        note.scoop = s.id;
        note.time = now;
        note.text = text;
        note.read = false;
        made = n.fresh_id();
        n.put(made, note);
        return std::vector<Notes::Id>{made};
    });
    return n.get(made) ? made : 0;
}

std::optional<Notes::Id> correction_of(const Notes& n, std::int64_t scoop) {
    for (const auto& [id, note] : n.all())
        if (note.gauge && note.scoop == scoop) return id;
    return std::nullopt;
}

namespace {
bool names(const std::string& sentence, const std::string& subject) {
    return std::search(sentence.begin(), sentence.end(), subject.begin(), subject.end(),
                       [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); }) !=
           sentence.end();
}
}  // namespace

Notes::Id correct(NoteJournal& j, Notes& n, const Scoop& s, int stop, const std::optional<Read>& read,
                  std::int64_t now) {
    stop = std::clamp(stop, -kMostStop, kMostStop);
    const auto old = correction_of(n, s.id);
    if (old && n.get(*old)->gauge == stop) return 0;
    Note note;
    note.scoop = s.id;
    note.time = now;
    note.text = "Gauge set to " + stop_name(stop);
    note.gauge = stop;
    note.read = stop == 0;
    if (note.read) note.meaning = "This story is neutral to you.";

    if (read && read->score && *read->score != 0) {
        std::vector<Weight> about;
        for (const auto& w : weights(n))
            if (w.axis == Axis::View && names(read->reason, w.subject)) about.push_back(w);
        if (about.size() == 1 && about[0].value != 0) {
            // The read and the weight say which way the story goes for the position.
            const int way = (*read->score > 0) == (about[0].value > 0) ? 1 : -1;
            const int step = std::clamp(way * (stop - *read->score), -2, 2);
            if (step) note.evidence = {{about[0].subject, Axis::View, step, about[0].position}};
            note.meaning = "The gauge had your view on " + about[0].subject + " wrong for this story.";
            note.read = true;
        }
    }
    Notes::Id made = 0;
    j.run(note.text, old ? std::vector<Notes::Id>{*old} : std::vector<Notes::Id>{}, [&] {
        if (old) n.put(*old, std::nullopt);
        made = n.fresh_id();                 // a new one: an answer on its way to the old one is not for this
        n.put(made, note);
        return std::vector<Notes::Id>{made};
    });
    return n.get(made) ? made : 0;
}

bool edit_meaning(NoteJournal& j, Notes& n, Notes::Id id, const std::string& meaning) {
    auto note = n.get(id);
    if (!note || note->kind != Note::Kind::Comment) return false;
    note->meaning = meaning;
    return j.run("Edit meaning", {id}, [&] { n.put(id, note); });
}

bool set_weight(NoteJournal& j, Notes& n, const Weight& w, int value, std::int64_t now) {
    value = std::clamp(value, -kMostWeight, kMostWeight);
    std::optional<Notes::Id> mine;           // the record of an earlier Set
    int others = 0;
    for (const auto& [id, note] : n.all())
        for (const auto& e : note.evidence) {
            if (e.axis != w.axis || !same_subject(e.subject, w.subject) || !same_subject(e.position, w.position))
                continue;
            if (note.kind == Note::Kind::Set) mine = id;
            else others += e.step;
        }
    Note note;
    note.kind = Note::Kind::Set;
    note.time = now;
    note.evidence = {{w.subject, w.axis, value - others, w.position}};
    const bool nothing = value == others;    // back to what the rest adds up to
    const std::string label = "Set " + quoted(w.subject);
    const std::string key = label + (w.axis == Axis::View ? " view " + w.position : " interest");
    if (mine) return j.run(label, {*mine}, [&] { n.put(*mine, nothing ? std::nullopt : std::optional(note)); }, key);
    if (nothing) return false;
    return j.run(label, {}, [&] {
        const auto id = n.fresh_id();
        n.put(id, note);
        return std::vector<Notes::Id>{id};
    }, key);
}

bool color(NoteJournal& j, Notes& n, const std::string& page, const std::string& value, std::int64_t now) {
    std::optional<Notes::Id> old;
    for (const auto& [id, note] : n.all())
        if (note.kind == Note::Kind::Color && note.text == page) old = id;
    std::optional<Note> next;
    if (!value.empty()) {
        next.emplace();
        next->kind = Note::Kind::Color;
        next->time = old ? n.get(*old)->time : now;      // the same color again is no step
        next->text = page;
        next->meaning = value;
    }
    const std::string label = "Page color", key = "color " + page;
    if (old) return j.run(label, {*old}, [&] { n.put(*old, next); }, key);
    if (!next) return false;
    return j.run(label, {}, [&] {
        const auto id = n.fresh_id();
        n.put(id, next);
        return std::vector<Notes::Id>{id};
    }, key);
}

bool starting_colors(NoteJournal& j, Notes& n) {
    std::vector<Notes::Id> ids;
    for (const auto& [id, note] : n.all())
        if (note.kind == Note::Kind::Color) ids.push_back(id);
    return j.run("Starting colors", ids, [&] {
        for (const auto id : ids) n.put(id, std::nullopt);
    });
}

bool erase(NoteJournal& j, Notes& n, Notes::Id id) {
    if (!n.get(id)) return false;
    return j.run("Erase", {id}, [&] { n.put(id, std::nullopt); });
}

bool erase_subject(NoteJournal& j, Notes& n, const std::string& subject) {
    std::vector<std::pair<Notes::Id, std::optional<Note>>> next;
    std::vector<Notes::Id> ids;
    for (const auto& [id, note] : n.all()) {
        Note left = note;
        std::erase_if(left.evidence, [&](const Evidence& e) { return same_subject(e.subject, subject); });
        if (left == note) continue;
        ids.push_back(id);
        const bool gone = left.evidence.empty() && note.kind != Note::Kind::Comment;
        next.emplace_back(id, gone ? std::nullopt : std::optional(left));
    }
    return j.run("Erase " + quoted(subject), ids, [&] {
        for (const auto& [id, v] : next) n.put(id, v);
    });
}

bool erase_tone(NoteJournal& j, Notes& n, Notes::Id id) {
    auto note = n.get(id);
    if (!note) return false;
    note->tone.clear();
    return j.run("Erase tone note", {id}, [&] { n.put(id, note); });
}

void arrived(NoteJournal& j, Notes& n, Notes::Id id, const std::string& meaning, const std::string& tone,
             const std::vector<Evidence>& evidence) {
    const auto fill = [&](Note& note) {
        if (note.read || note.kind != Note::Kind::Comment) return;
        note.read = true;
        note.meaning = meaning;
        note.tone = tone;
        note.evidence = evidence;
    };
    j.rewrite(id, fill);                     // also when the comment has been undone meanwhile
    if (auto note = n.get(id)) {
        fill(*note);
        const Notes::Arriving g(n);
        n.put(id, note);
    }
}

const std::vector<Verb>& verbs() {
    // The fixture has a read comment (1) with a tone note, and a hidden subject.
    static const std::vector<Verb> table = {
        {"thumbs up",      [](NoteJournal& j, Notes& n, const Scoop& s) { thumb(j, n, s, true, 9); }},
        {"thumbs down",    [](NoteJournal& j, Notes& n, const Scoop& s) { thumb(j, n, s, false, 9); }},
        {"not interested", [](NoteJournal& j, Notes& n, const Scoop& s) { hide(j, n, s, 9); }},
        {"show again",     [](NoteJournal& j, Notes& n, const Scoop&) { show_again(j, n, hidden_subjects(n).front()); }},
        {"comment",        [](NoteJournal& j, Notes& n, const Scoop& s) { comment(j, n, s, "Good.", 9); }},
        {"set the gauge",  [](NoteJournal& j, Notes& n, const Scoop& s) { correct(j, n, s, 1, std::nullopt, 9); }},
        {"edit meaning",   [](NoteJournal& j, Notes& n, const Scoop&) { edit_meaning(j, n, 1, "Something else."); }},
        {"set weight",     [](NoteJournal& j, Notes& n, const Scoop&) { set_weight(j, n, weights(n).front(), -4, 9); }},
        {"page color",     [](NoteJournal& j, Notes& n, const Scoop&) { color(j, n, "importance", "sky", 9); }},
        {"starting colors", [](NoteJournal& j, Notes& n, const Scoop&) { starting_colors(j, n); }},
        {"erase",          [](NoteJournal& j, Notes& n, const Scoop&) { erase(j, n, 1); }},
        {"erase subject",  [](NoteJournal& j, Notes& n, const Scoop&) { erase_subject(j, n, weights(n).front().subject); }},
        {"erase tone",     [](NoteJournal& j, Notes& n, const Scoop&) { erase_tone(j, n, 1); }},
    };
    return table;
}

}  // namespace notes
}  // namespace scoops::model
