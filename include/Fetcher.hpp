#pragma once
#include "model/Tone.hpp"

#include <gio/gio.h>
#include <glibmm/dispatcher.h>
#include <sigc++/signal.h>

#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// Fetcher -- getting the news, or more on one story, on a thread of its own (RULES 22): the key from
// the keyring, the request, the link check, and the answer into the story file.
// The window hears about it through two signals, on its own thread.
//
// Destroying it cancels a fetch under way and waits for the thread to end.
namespace scoops {

class Fetcher {
public:
    explicit Fetcher(std::filesystem::path story_file);
    ~Fetcher();

    struct Outcome {
        bool        ok = false;
        bool        needs_key = false;
        std::string trouble;             // one or two plain sentences when !ok
    };

    struct Job {
        std::string                      model;
        std::vector<model::AvoidWording> avoid;    // scoop wording, and all it is told of Scott
        std::optional<model::Scoop>      more = {};   // Tell me more on this one, instead of the news
    };
    // False if one is already running: a second press does nothing.
    bool start(Job job);
    bool busy() const { return m_busy; }

    sigc::signal<void(const std::string& doing)>& signal_progress() { return m_progress; }
    sigc::signal<void(const Outcome&)>&           signal_done()     { return m_finished; }

private:
    void    work(Job job);     // the thread
    Outcome fetch(const Job& job);
    void    say(const std::string& doing);
    void    on_dispatch();

    std::filesystem::path m_file;
    std::thread           m_thread;
    GCancellable*         m_cancel = nullptr;
    bool                  m_busy = false;        // the window's thread only

    std::mutex            m_lock;                // guards the next two
    std::string           m_doing;
    std::vector<Outcome>  m_outcome;             // none or one

    Glib::Dispatcher                         m_wake;
    sigc::signal<void(const std::string&)>   m_progress;
    sigc::signal<void(const Outcome&)>       m_finished;
};

}  // namespace scoops
