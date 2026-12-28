#pragma once
#include "Reader.hpp"
#include "model/Notes.hpp"
#include "model/Store.hpp"

#include <sigc++/signal.h>
#include <sigc++/trackable.h>

#include <map>
#include <string>

// Learning -- what the cards and the What I've learned page talk to: Scott's
// notes, their journal, and the Reader that reads his comments. It has no
// widgets. Everything here is for the window's thread.
namespace scoops {

class Learning : public sigc::trackable {
public:
    explicit Learning(model::Store& store);      // the store must outlive it
    ~Learning();

    const model::Notes& notes() const { return m_notes; }
    void set_reader_model(const std::string& id) { m_model = id; }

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

    model::Store&                       m_store;
    model::Notes                        m_notes;
    model::NoteJournal                  m_journal;
    std::string                         m_model;
    std::map<model::Notes::Id, std::string> m_troubles;
    std::map<std::int64_t, std::string> m_headlines;
    bool                                m_queued = false;
    sigc::signal<void()>                   m_changed, m_needs_key, m_spent;
    sigc::signal<void(const std::string&)> m_say;
    Reader                              m_reader;       // last: stops first
};

}  // namespace scoops
