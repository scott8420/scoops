#include "Reader.hpp"
#include "ApiClient.hpp"
#include "Keyring.hpp"

#include <algorithm>
#include <utility>

namespace scoops {

Reader::Reader() {
    m_wake.connect(sigc::mem_fun(*this, &Reader::on_dispatch));
    m_thread = std::thread(&Reader::work, this);
}

Reader::~Reader() {
    {
        const std::lock_guard g(m_lock);
        m_quit = true;
    }
    g_cancellable_cancel(m_cancel);
    m_more.notify_one();
    m_thread.join();
    g_object_unref(m_cancel);
}

void Reader::read(model::Notes::Id id, model::DistillInput in) {
    if (waiting(id)) return;
    m_waiting.push_back(id);
    push({id, std::move(in), 0, {}});
}

void Reader::read_gauge(int ticket, model::Pass2Input in) { push({0, {}, ticket, std::move(in)}); }

void Reader::push(Job job) {
    {
        const std::lock_guard g(m_lock);
        m_jobs.push_back(std::move(job));
    }
    m_more.notify_one();
}

bool Reader::waiting(model::Notes::Id id) const {
    return std::find(m_waiting.begin(), m_waiting.end(), id) != m_waiting.end();
}

void Reader::work() {
    GMainContext* context = g_main_context_new();
    g_main_context_push_thread_default(context);
    for (;;) {
        Job job;
        {
            std::unique_lock l(m_lock);
            m_more.wait(l, [this] { return m_quit || !m_jobs.empty(); });
            if (m_quit) break;
            job = std::move(m_jobs.front());
            m_jobs.pop_front();
        }
        Result r;
        try {
            r = one(job);
        } catch (const std::exception& e) {
            r.trouble = std::string("Something went wrong inside Scoops: ") + e.what() + ".";
        }
        r.id = job.id;
        r.ticket = job.ticket;
        {
            const std::lock_guard g(m_lock);
            m_results.push_back(std::move(r));
        }
        m_wake.emit();
    }
    g_main_context_pop_thread_default(context);
    g_main_context_unref(context);
}

Reader::Result Reader::one(const Job& job) {
    Result r;
    const auto key = keyring::lookup(m_cancel);
    if (!key) { r.trouble = "The keyring would not give Scoops your key: " + key.error() + "."; return r; }
    if (key->empty()) {
        r.needs_key = true;
        r.trouble = "Scoops needs your Claude API key before it can do that.";
        return r;
    }
    ApiClient api;
    const bool gauge = job.id == 0;
    const auto& with = gauge ? job.gauge.model : job.in.model;
    const auto answer = ask(api, gauge ? model::pass2_body(job.gauge) : model::distill_body(job.in), *key, with,
                            m_cancel);
    r.usage = answer.reply.usage;
    r.model = answer.reply.model.empty() ? with : answer.reply.model;
    r.trouble = answer.trouble;
    if (!r.trouble.empty()) return r;
    if (gauge) {
        auto reads = model::read_pass2(answer.reply.text, job.gauge);
        if (reads) r.reads = std::move(*reads);
        else       r.trouble = reads.error();
        return r;
    }
    auto what = model::read_distilled(answer.reply.text, job.in);
    if (what) r.what = std::move(*what);
    else      r.trouble = what.error();
    return r;
}

void Reader::on_dispatch() {
    std::vector<Result> results;
    {
        const std::lock_guard g(m_lock);
        results.swap(m_results);
    }
    for (const auto& r : results) {
        std::erase(m_waiting, r.id);
        m_finished.emit(r);
    }
}

}  // namespace scoops
