#pragma once
#include "Fetcher.hpp"
#include "model/Store.hpp"

#include <sigc++/signal.h>

#include <deque>
#include <functional>
#include <map>
#include <string>

// Details -- Tell me more. Keeps what has been fetched, and fetches the rest one
// story at a time on a Fetcher of its own, so it can run beside a Refresh. On
// the side that writes news: it knows no note, view or weight.
namespace scoops {

class Details {
public:
    Details(const std::filesystem::path& file, model::Store& store);   // the store must outlive it

    // Makes the job to send: the model, and wording to avoid.
    void set_asking(std::function<Fetcher::Job()> job) { m_job = std::move(job); }

    struct State {
        std::optional<model::Detail> detail;
        std::string                  doing;      // "Searching for more on this story"
        std::string                  trouble;    // the last try failed
    };
    State get(std::int64_t scoop) const;
    void  want(const model::Scoop& s);           // from the story file if it is there; else asks

    sigc::signal<void()>& signal_changed()   { return m_changed; }
    sigc::signal<void()>& signal_needs_key() { return m_needs_key; }
    sigc::signal<void()>& signal_spent()     { return m_spent; }

private:
    void next();
    void on_done(const Fetcher::Outcome& o);
    bool load(std::int64_t scoop);

    model::Store&                         m_store;
    std::function<Fetcher::Job()>         m_job;
    std::map<std::int64_t, model::Detail> m_have;
    std::map<std::int64_t, std::string>   m_troubles;
    std::deque<model::Scoop>              m_line;      // the first is being fetched
    std::string                           m_doing;
    sigc::signal<void()>                  m_changed, m_needs_key, m_spent;
    Fetcher                               m_fetcher;   // last: stops first
};

}  // namespace scoops
