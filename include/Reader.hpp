#pragma once
#include "model/Distill.hpp"
#include "model/Pass2.hpp"
#include "model/Usage.hpp"

#include <gio/gio.h>
#include <glibmm/dispatcher.h>
#include <sigc++/signal.h>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Reader -- the two requests that know Scott, one after another, on a thread of
// their own (RULES 22): reading a comment, and reading the gauge. It never sees
// the news request, and it touches no file. What it learns goes back as a signal on the
// window's thread.
namespace scoops {

class Reader {
public:
    Reader();
    ~Reader();                               // cancels what is running and waits

    struct Result {
        model::Notes::Id id = 0;             // the comment; 0 = this is the gauge
        model::Distilled what;
        int              ticket = 0;         // the gauge: as given to read_gauge
        std::vector<model::Read> reads;
        std::string      trouble;            // empty = read
        bool             needs_key = false;
        std::string      model;              // for the cost, trouble or not
        model::Usage     usage;
    };
    void read(model::Notes::Id id, model::DistillInput in);
    void read_gauge(int ticket, model::Pass2Input in);
    bool waiting(model::Notes::Id id) const; // asked for, not answered; the window's thread only

    sigc::signal<void(const Result&)>& signal_done() { return m_finished; }

private:
    struct Job {
        model::Notes::Id    id = 0;
        model::DistillInput in;
        int                 ticket = 0;
        model::Pass2Input   gauge;
    };
    void   push(Job job);
    void   work();                           // the thread
    Result one(const Job& job);
    void   on_dispatch();

    GCancellable*                     m_cancel = g_cancellable_new();
    std::vector<model::Notes::Id>     m_waiting;     // the window's thread only
    std::mutex                        m_lock;        // guards the next three
    std::deque<Job>                   m_jobs;
    std::vector<Result>               m_results;
    bool                              m_quit = false;
    std::condition_variable           m_more;
    Glib::Dispatcher                  m_wake;
    sigc::signal<void(const Result&)> m_finished;
    std::thread                       m_thread;      // last: it uses the rest
};

}  // namespace scoops
