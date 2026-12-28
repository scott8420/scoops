#pragma once
#include "Reader.hpp"
#include "model/Notes.hpp"
#include "model/Store.hpp"

#include <sigc++/connection.h>
#include <sigc++/signal.h>
#include <sigc++/trackable.h>

#include <map>
#include <string>

// Learning -- what the cards and the What I've learned page talk to: Scott's
// notes, their journal, the gauge, and the Reader that reads his comments and it. It has no
// widgets. Everything here is for the window's thread.
namespace scoops {

class Learning : public sigc::trackable {
public:
    explicit Learning(model::Store& store);      // the store must outlive it
    ~Learning();

    const model::Notes& notes() const { return m_notes; }
    void set_models(const std::string& comments, const std::string& gauge) { m_model = comments; m_gauge_model = gauge; }

    // The stories showing. Reads their gauges if that has not been done for the
    // views Scott has now; with no views nothing is sent (A6).
    void set_scoops(const std::vector<model::Scoop>& scoops);
    struct GaugeState {
        std::optional<int> score;            // Scott's own setting, or what was read
        std::string        reason;
        bool               by_scott = false;
        bool               reading = false;
        std::string        trouble;          // why there is no read, if it went wrong
    };
    GaugeState gauge(std::int64_t scoop) const;
    void       correct(const model::Scoop& s, int stop);
    void       take_back_correction(std::int64_t scoop);
    void       read_gauge_again();

    // Scott's choices. Each is one step to undo.
    void thumb(const model::Scoop& s, bool up);
    void hide(const model::Scoop& s);
    void show_again(const std::string& subject);
    bool comment(const model::Scoop& s, const std::string& text);    // false = could not be saved
    void edit_meaning(model::Notes::Id id, const std::string& meaning);
    void set_weight(const model::Weight& w, int value);
    void erase(model::Notes::Id id);
    void erase_subject(const std::string& subject);
    void erase_tone(model::Notes::Id id);
    void color(const std::string& page, const std::string& value);   // empty = its starting color
    void starting_colors();
    void undo();
    void redo();
    std::string undo_label() const { return m_journal.undo_label(); }   // empty = nothing to undo
    std::string redo_label() const { return m_journal.redo_label(); }

    void        redraw() { queue_change(); }
    void        read_again(model::Notes::Id id); // Scott pressed Try again
    bool        reading(model::Notes::Id id) const { return m_reader.waiting(id); }
    std::string trouble(model::Notes::Id id) const;   // why a comment is not read yet
    std::string headline(std::int64_t scoop);    // of any stored scoop

    // Something changed: draw again. Comes once, a moment later, however many
    // changes there were, so a button is never destroyed under its own press.
    sigc::signal<void()>&                   signal_changed()   { return m_changed; }
    sigc::signal<void(const std::string&)>& signal_say()       { return m_say; }        // one plain sentence
    sigc::signal<void()>&                   signal_needs_key() { return m_needs_key; }
    sigc::signal<void()>&                   signal_spent()     { return m_spent; }

private:
    void queue_change();
    void send(model::Notes::Id id);
    void on_read(const Reader::Result& r);
    void on_gauge(const Reader::Result& r);
    void check_views();                          // changed? then the reads no longer hold
    void ask_gauge();

    model::Store&                       m_store;
    model::Notes                        m_notes;
    model::NoteJournal                  m_journal;
    std::string                         m_model, m_gauge_model;
    std::vector<model::Scoop>           m_scoops;
    std::map<std::int64_t, model::Read> m_reads;       // all against the views of m_mark
    std::string                         m_mark;        // model::views_mark; empty = no views
    int                                 m_ticket = 0;  // the reading that still counts
    bool                                m_reading_gauge = false;
    std::string                         m_gauge_trouble;
    sigc::connection                    m_gauge_timer;
    std::map<model::Notes::Id, std::string> m_troubles;
    std::map<std::int64_t, std::string> m_headlines;
    bool                                m_queued = false;
    sigc::signal<void()>                   m_changed, m_needs_key, m_spent;
    sigc::signal<void(const std::string&)> m_say;
    Reader                              m_reader;       // last: stops first
};

}  // namespace scoops
