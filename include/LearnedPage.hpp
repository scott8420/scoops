#pragma once
#include "model/Notes.hpp"
#include "widgets/Clamp.hpp"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

#include <functional>
#include <set>
#include <string>

// LearnedPage -- "What I've learned": every subject with its weights and what is
// behind them, the comments, the hidden subjects, and the wording to avoid with
// exactly what is sent. All of it can be changed or erased here (R5.6 to R5.8).
//
// It is drawn afresh after each change; what is open, what is being typed, the
// focus and the scroll are carried over.
namespace scoops {

class Learning;

class LearnedPage : public Gtk::ScrolledWindow {
public:
    LearnedPage(const std::string& title, const std::string& sub);
    void set_learning(Learning& l);
    void refresh();                          // does nothing until the page is showing

private:
    void draw();
    void heading(const std::string& title, const std::string& sub);
    void draw_subject(const std::vector<model::Weight>& weights);   // one subject's
    void draw_comment(model::Notes::Id id, const model::Note& note);
    void draw_behind(Gtk::Box& in, model::Notes::Id id, const model::Note& note, const std::string& subject);
    // A small button whose name finds it again after a redraw.
    Gtk::Button* button(const std::string& label, const std::string& name, const std::string& tip,
                        std::function<void()> press);

    Learning*             m_learning = nullptr;
    Gtk::Box              m_column{Gtk::Orientation::VERTICAL, 14};
    widgets::Clamp        m_clamp{m_column, 820};
    Gtk::Box              m_list{Gtk::Orientation::VERTICAL, 14};
    std::set<std::string> m_open;            // subjects opened up
    model::Notes::Id      m_editing = 0;     // the comment whose meaning is being typed
    std::string           m_draft;
};

}  // namespace scoops
