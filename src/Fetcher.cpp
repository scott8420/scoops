#include "Fetcher.hpp"
#include "ApiClient.hpp"
#include "Keyring.hpp"
#include "Log.hpp"
#include "model/More.hpp"
#include "model/Pass1.hpp"
#include "model/Reply.hpp"
#include "model/Store.hpp"

#include <ctime>
#include <utility>

namespace scoops {

namespace {
std::int64_t now() { return static_cast<std::int64_t>(std::time(nullptr)); }

std::string today() {
    const auto t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[16];
    return {buf, std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm)};
}
}  // namespace

Fetcher::Fetcher(std::filesystem::path story_file) : m_file(std::move(story_file)) {
    m_wake.connect(sigc::mem_fun(*this, &Fetcher::on_dispatch));
}

Fetcher::~Fetcher() {
    if (m_cancel) g_cancellable_cancel(m_cancel);
    if (m_thread.joinable()) m_thread.join();
    if (m_cancel) g_object_unref(m_cancel);
}

bool Fetcher::start(Job job) {
    if (m_busy) return false;
    if (m_thread.joinable()) m_thread.join();    // the last one, already finished
    if (m_cancel) g_object_unref(m_cancel);
    m_cancel = g_cancellable_new();
    m_busy = true;
    m_thread = std::thread(&Fetcher::work, this, std::move(job));
    return true;
}

void Fetcher::work(Job job) {
    GMainContext* context = g_main_context_new();        // libsoup's, for this thread
    g_main_context_push_thread_default(context);
    Outcome out;
    try {
        out = fetch(job);
    } catch (const std::exception& e) {
        out = {false, false, std::string("Something went wrong inside Scoops: ") + e.what() + "."};
    }
    g_main_context_pop_thread_default(context);
    g_main_context_unref(context);
    if (auto lg = log::get(log::Area::Net))
        lg->info("fetch {}", out.ok ? "finished" : "failed: " + out.trouble);
    {
        const std::lock_guard g(m_lock);
        m_outcome.assign(1, std::move(out));
    }
    m_wake.emit();
}

void Fetcher::say(const std::string& doing) {
    {
        const std::lock_guard g(m_lock);
        if (m_doing == doing) return;
        m_doing = doing;
    }
    m_wake.emit();
}

void Fetcher::on_dispatch() {
    std::string doing;
    std::vector<Outcome> outcome;
    {
        const std::lock_guard g(m_lock);
        doing.swap(m_doing);
        outcome.swap(m_outcome);
    }
    if (!doing.empty() && outcome.empty()) m_progress.emit(doing);
    if (!outcome.empty()) {
        m_busy = false;
        m_finished.emit(outcome.front());
    }
}

// The two requests that write news, and only those. It opens the story file to
// keep what they bring; it never reads the notes.
Fetcher::Outcome Fetcher::fetch(const Job& job) {
    const auto lg = log::get(log::Area::Net);
    const auto stop = [](std::string why) { return Outcome{false, false, std::move(why)}; };

    // The story file first: no point paying for news that cannot be kept.
    auto store = model::Store::open(m_file);
    if (!store) return stop("Scoops could not open its story file: " + store.error() + ".");

    say("Asking the keyring for your key");
    const auto key = keyring::lookup(m_cancel);
    if (!key) return stop("The keyring would not give Scoops your key: " + key.error() + ".");
    if (key->empty()) return {false, true, "Scoops needs your Claude API key before it can fetch news."};

    const bool more = job.more.has_value();
    const std::string doing = more ? "Searching for more on this story" : "Searching for today's news";
    auto body = more ? model::more_body({job.model, today(), *job.more, job.avoid})
                     : model::pass1_body({job.model, today(), job.avoid});

    ApiClient api;
    model::SourceBook book;
    model::Usage used;
    std::string answered = job.model, trouble, text;
    int searches = 0;
    say(doing);

    for (int turn = 0;; ++turn) {
        const auto [reply, why] = ask(api, body, *key, job.model, m_cancel, [&](int seen) {
            seen += searches;
            say(doing + " (" + std::to_string(seen) + (seen == 1 ? " search" : " searches") + " so far)");
        });
        used += reply.usage;                                 // counted even if it failed: it may be billed
        if (!reply.model.empty()) answered = reply.model;
        for (const auto& h : reply.hits) book.add(h, now());
        if (trouble = why; !trouble.empty()) break;
        if (reply.stop_reason == "end_turn") { text = reply.text; break; }
        if (turn == model::kMaxPauses) {
            trouble = "The search went on too long, so Scoops stopped it.";
            break;
        }
        searches += static_cast<int>(reply.usage.searches);
        body = model::pass1_continue(body, reply.content_json);
    }

    if (used != model::Usage{})
        if (const auto saved = (*store)->add_usage(now(), more ? "more" : "news", answered, used); !saved && lg)
            lg->error("usage not saved: {}", saved.error());
    if (!trouble.empty()) return stop(trouble);

    say("Checking the sources");
    if (more) {
        auto detail = model::read_more(text, book);
        if (!detail) return stop(detail.error());
        detail->scoop = job.more->id;
        detail->time = now();
        detail->model = answered;
        if (const auto bad = (*store)->add_detail(*detail); !bad.empty())
            return stop("Scoops could not save the longer account: " + bad + ".");
        return {true, false, ""};
    }
    auto news = model::read_pass1(text, book);
    if (!news) return stop(news.error());
    if (lg) {
        lg->info("{} stories kept, {} dropped", news->scoops.size(), news->dropped);
        for (const auto& w : news->why) lg->info("dropped {}", w);
    }
    model::Batch batch{0, now(), answered, news->dropped, std::move(news->scoops)};
    if (const auto saved = (*store)->add_batch(batch); !saved)
        return stop("Scoops could not save the news: " + saved.error() + ".");
    return {true, false, ""};
}

}  // namespace scoops
