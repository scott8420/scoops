#pragma once
// model/Sources.hpp -- is a link real? (RULES 8)
//
// The model writes its own list of links, and that list is only a claim. The
// pages the web search returned are the evidence. A link counts if the search
// returned it in this same fetch, and the card then shows the SEARCH's address,
// title and time, not the model's.
#include "model/Scoop.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace scoops::model {

// One page the search returned.
struct Hit {
    std::string url;
    std::string title;
    std::string page_age;    // as the search words it: "April 30, 2025", "3 hours ago"; may be empty
};

// Two addresses for the same page give the same key: no scheme, "www.",
// fragment, closing slash or tracking parameters. Empty if not a web link.
std::string link_key(std::string_view url);

// page_age as a time. day_only when it names a day and no hour.
struct Age { std::int64_t time; bool day_only; };
std::optional<Age> read_age(std::string_view words, std::int64_t now);

class SourceBook {
public:
    void add(const Hit& hit, std::int64_t now);
    std::optional<Source> find(std::string_view url) const;
    std::size_t size() const { return m_by_key.size(); }
private:
    std::map<std::string, Source> m_by_key;
};

}  // namespace scoops::model
