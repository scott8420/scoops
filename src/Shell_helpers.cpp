#include "Shell.hpp"
#include "Log.hpp"
#include "NewsPage.hpp"
#include "model/Order.hpp"
#include "model/Sample.hpp"

#include <glibmm/miscutils.h>

#include <ctime>
#include <filesystem>

// Shell_helpers.cpp -- HELPERS. Shared by the zones and handlers.

namespace scoops {

// The page showing decides the selected row and the window's colour, whichever
// way the page was reached.
void Shell::sync_nav() {
    const std::string page = m_stack.get_visible_child_name();
    for (std::size_t i = 0; i < m_nav.size(); ++i) {
        if (m_nav[i].section || m_nav[i].id != page) continue;
        m_nav_painting = true;
        if (auto* row = m_nav_list.get_row_at_index(static_cast<int>(i))) m_nav_list.select_row(*row);
        m_nav_painting = false;
        const std::string tint = "tint-" + m_nav[i].tint;
        if (tint == m_tint_class) return;
        if (!m_tint_class.empty()) remove_css_class(m_tint_class);
        add_css_class(tint);
        m_tint_class = tint;
        return;
    }
}

// Until the first real fetch (s003) the stories are made up, and live in a file
// of their own, so none of them can end up among real news.
void Shell::load_news() {
    const auto trouble = [this](const std::string& what, const std::string& why) {
        if (auto lg = log::get(log::Area::Store)) lg->error("{}: {}", what, why);
        m_importance->set_status(what + ": " + why + ".");
    };
    const auto file = std::filesystem::path(Glib::get_user_data_dir()) / "scoops" / "sample.db";
    auto store = model::Store::open(file);
    if (!store) return trouble("Scoops could not open its story file", store.error());
    m_store = std::move(*store);

    auto batch = m_store->last_batch();
    if (batch && !*batch) {
        if (auto added = m_store->add_batch(model::sample_batch(std::time(nullptr))); !added)
            return trouble("Scoops could not save its stories", added.error());
        batch = m_store->last_batch();
    }
    if (!batch) return trouble("Scoops could not read its stories", batch.error());
    if (!*batch) return;

    m_importance->show_scoops(model::order::importance((*batch)->scoops));
    if ((*batch)->model == model::kSampleModel)
        m_importance->set_status("Sample stories, all made up. Scoops does not fetch news yet.");
    if (auto lg = log::get(log::Area::Store))
        lg->info("showing batch {}: {} scoop(s) stored", (*batch)->id, (*batch)->scoops.size());
}

}  // namespace scoops
