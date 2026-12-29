#include "Details.hpp"
#include "Log.hpp"

#include <algorithm>

namespace scoops {

Details::Details(const std::filesystem::path& file, model::Store& store) : m_store(store), m_fetcher(file) {
    m_fetcher.signal_progress().connect([this](const std::string& doing) {
        m_doing = doing;
        m_changed.emit();
    });
    m_fetcher.signal_done().connect(sigc::mem_fun(*this, &Details::on_done));
}

Details::State Details::get(std::int64_t scoop) const {
    if (const auto it = m_have.find(scoop); it != m_have.end()) return {it->second, "", ""};
    if (const auto it = m_troubles.find(scoop); it != m_troubles.end()) return {std::nullopt, "", it->second};
    for (std::size_t i = 0; i < m_line.size(); ++i)
        if (m_line[i].id == scoop) return {std::nullopt, i == 0 ? m_doing : "Waiting for the story before it", ""};
    return {};
}

bool Details::load(std::int64_t scoop) {
    auto d = m_store.detail(scoop);
    if (!d) {
        if (auto lg = log::get(log::Area::Store)) lg->error("detail: {}", d.error());
        return false;
    }
    if (!*d) return false;
    m_have[scoop] = std::move(**d);
    return true;
}

void Details::want(const model::Scoop& s) {
    m_troubles.erase(s.id);
    if (m_have.contains(s.id) || load(s.id)) return;
    if (std::any_of(m_line.begin(), m_line.end(), [&](const auto& w) { return w.id == s.id; })) return;
    m_line.push_back(s);
    if (m_line.size() == 1) next();
}

void Details::next() {
    if (m_line.empty()) return;
    m_doing = "Starting";
    auto job = m_job();
    job.more = m_line.front();
    m_fetcher.start(std::move(job));
}

void Details::on_done(const Fetcher::Outcome& o) {
    const auto id = m_line.front().id;
    m_line.pop_front();
    if (!o.ok)          m_troubles[id] = o.trouble;
    else if (!load(id)) m_troubles[id] = "The longer account was saved but could not be read back.";
    if (o.needs_key) {                           // the ones behind it would fail the same way
        for (const auto& s : m_line) m_troubles[s.id] = o.trouble;
        m_line.clear();
    }
    next();
    m_changed.emit();
    m_spent.emit();                              // trouble can cost money too
    if (o.needs_key) m_needs_key.emit();
}

}  // namespace scoops
