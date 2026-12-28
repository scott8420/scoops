#pragma once
// model/Notes.hpp -- everything Scott has said or pressed, and the weights that
// follow from it.
//
// One record holds one thing Scott did (a comment, a thumb, Not interested, a
// weight set by hand, a page color) together with the evidence it gave. Weights are never
// stored: they are the sum of the evidence, so erasing or undoing a record
// takes back exactly what it added (REQUIREMENTS A7, A9).
//
// Every change Scott makes goes through the journal (Undo.hpp), by the verbs at
// the bottom. Nothing that builds the news request may include this header
// (RULES 1): of all this, only tone_notes() goes there, and that is scoop text.
#include "model/Gauge.hpp"
#include "model/Scoop.hpp"
#include "model/Tone.hpp"
#include "model/Undo.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace scoops::model {

class Store;

enum class Axis { Interest, View };          // less or more of it; against or for a position

struct Evidence {
    std::string subject;
    Axis        axis = Axis::Interest;
    int         step = 0;
    std::string position;                    // View only: what a plus is FOR
    bool operator==(const Evidence&) const = default;
};

struct Note {
    enum class Kind { Comment, Up, Down, Hide, Set, Color };
    Kind                  kind = Kind::Comment;
    std::int64_t          scoop = 0;         // 0 for Set and Color
    std::int64_t          time = 0;
    std::string           text;              // Comment: Scott's words. Hide: the subject. Color: the page
    bool                  read = true;       // Comment: false until the distiller has answered
    std::string           meaning;           // Comment: the distilled line. Color: the color (Tint.hpp)
    std::string           tone;              // Comment: scoop wording Scott objected to
    std::vector<Evidence> evidence;
    std::optional<int>    gauge = {};        // Comment: where Scott set this story's gauge
    bool operator==(const Note&) const = default;
};

// The records, in memory and written through to the story file. Meets the
// journal's contract.
class Notes {
public:
    using Id    = std::int64_t;
    using Value = Note;

    explicit Notes(Store* store = nullptr) : m_store(store) {}
    std::string load();                                  // empty, or why not

    std::optional<Note> get(const Id& id) const;
    void put(const Id& id, const std::optional<Note>& v);
    const std::map<Id, Note>& all() const { return m_items; }   // oldest first
    Id   fresh_id() { return ++m_last; }                 // never used twice in a run

    void set_door(std::function<bool()> open) { m_door = std::move(open); }
    int  strays() const { return m_strays; }             // writes that missed the door
    void set_on_change(std::function<void()> f) { m_changed = std::move(f); }
    // The last write that did not reach the file, in plain words; reading clears it.
    std::string take_trouble() { return std::exchange(m_trouble, {}); }

    // The distiller's answer is not a choice of Scott's: it goes in under this.
    struct Arriving {
        explicit Arriving(Notes& n) : m_n(n) { ++m_n.m_arriving; }
        ~Arriving() { --m_n.m_arriving; }
        Notes& m_n;
    };

private:
    Store*                 m_store;
    std::map<Id, Note>     m_items;
    Id                     m_last = 0;
    int                    m_strays = 0, m_arriving = 0;
    std::function<bool()>  m_door;
    std::function<void()>  m_changed;
    std::string            m_trouble;
};

using NoteJournal = Journal<Notes>;

// -- What it adds up to -------------------------------------------------------
inline constexpr int kMostWeight = 5;

struct Weight {
    std::string            subject;
    Axis                   axis;
    std::string            position;
    int                    value = 0;        // held between -5 and +5
    int                    sum = 0;          // before holding
    std::vector<Notes::Id> from;
};

bool same_subject(std::string_view a, std::string_view b);     // letter case aside
// By subject, interest before views. A subject keeps the spelling it had first.
std::vector<Weight>      weights(const Notes& n);
std::vector<std::string> hidden_subjects(const Notes& n);

// What a thumb moves: the finer names, or the broad subjects if there are none.
std::vector<std::string> thumb_subjects(const Scoop& s);
// What Not interested hides: the first of those.
std::string              main_subject(const Scoop& s);

// Wording Scott objected to, newest last, twenty at most: what the news request
// is sent. Made again from the stored scoops, so nothing else can be in it.
std::vector<AvoidWording> tone_notes(const Notes& n, const Store& store);

// The pages whose color Scott changed, by page id.
std::map<std::string, std::string> page_colors(const Notes& n);
// Whether there is anything but colors.
bool anything_learned(const Notes& n);

// -- The verbs: every choice Scott can make here ------------------------------
namespace notes {
// Pressing a lit thumb takes it back; pressing the other one swaps them.
bool      thumb(NoteJournal& j, Notes& n, const Scoop& s, bool up, std::int64_t now);
int       thumb_of(const Notes& n, std::int64_t scoop);        // +1, -1 or 0
bool      hide(NoteJournal& j, Notes& n, const Scoop& s, std::int64_t now);
bool      show_again(NoteJournal& j, Notes& n, const std::string& subject);
Notes::Id comment(NoteJournal& j, Notes& n, const Scoop& s, const std::string& text, std::int64_t now);
// Scott's word on a story's gauge, kept as a comment ("Gauge set to Agrees") that
// takes the place of an earlier one. If the read he corrects names exactly one of
// his views, that view moves by up to 2 towards what he says, here and now;
// otherwise it is left unread, for the distiller. Neutral then teaches nothing.
Notes::Id correct(NoteJournal& j, Notes& n, const Scoop& s, int stop, const std::optional<Read>& read, std::int64_t now);
std::optional<Notes::Id> correction_of(const Notes& n, std::int64_t scoop);
bool      edit_meaning(NoteJournal& j, Notes& n, Notes::Id id, const std::string& meaning);
// Kept as one record of its own per weight, so it too can be seen and erased.
bool      set_weight(NoteJournal& j, Notes& n, const Weight& w, int value, std::int64_t now);
// An empty value goes back to the page's starting color. Trying one after the
// other for a page, quickly, is one step.
bool      color(NoteJournal& j, Notes& n, const std::string& page, const std::string& value, std::int64_t now);
bool      starting_colors(NoteJournal& j, Notes& n);
bool      erase(NoteJournal& j, Notes& n, Notes::Id id);
bool      erase_subject(NoteJournal& j, Notes& n, const std::string& subject);   // comments stay, without it
bool      erase_tone(NoteJournal& j, Notes& n, Notes::Id id);

// The distiller answered. Not a step of its own: undoing the comment takes the
// answer with it, and redoing brings both back without asking again.
void      arrived(NoteJournal& j, Notes& n, Notes::Id id, const std::string& meaning, const std::string& tone,
                  const std::vector<Evidence>& evidence);

// Every verb, runnable on a fixture: the selftest walks it. Add a verb here in
// the change that adds its button.
struct Verb {
    std::string name;
    std::function<void(NoteJournal&, Notes&, const Scoop&)> run;
};
const std::vector<Verb>& verbs();
}  // namespace notes

}  // namespace scoops::model
