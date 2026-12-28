#pragma once
// model/Scoop.hpp -- what one news story is, and the small helpers that turn
// its facts into words on a card. No GTK, no network, nothing about Scott.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace scoops::model {

struct Source {
    std::string title;                      // the article's own title
    std::string url;
    std::optional<std::int64_t> time;       // Unix seconds; empty = the source gave none
    bool        day_only = false;           // it named a day and no hour
    bool operator==(const Source&) const = default;
};

// A claim people disagree on: which sentence it sits in, and who says what.
struct Dispute {
    int         sentence = 0;               // index into Scoop::sentences
    std::string who_says;
    bool operator==(const Dispute&) const = default;
};

struct Scoop {
    std::int64_t             id = 0;        // given by the Store
    int                      rank = 0;      // 1 = most important
    std::string              headline;
    std::vector<std::string> sentences;
    std::vector<Dispute>     disputes;
    std::vector<std::string> broad;         // subjects of the story, not of Scott
    std::vector<std::string> finer;
    std::vector<Source>      sources;
    bool operator==(const Scoop&) const = default;
};

// One fetch.
struct Batch {
    std::int64_t       id = 0;
    std::int64_t       fetched = 0;         // Unix seconds
    std::string        model;               // the model that answered
    int                dropped = 0;
    std::vector<Scoop> scoops;
    bool operator==(const Batch&) const = default;
};

// What makes a scoop unfit to store, in plain words; empty = fine.
// RULES 8: no source link, no scoop. (That the link is REAL is model/Sources' check.)
std::string problem(const Scoop& s);

// The site a web link really goes to ("example.com"); empty if it is not an
// http or https link. Reads past "name@", so a link cannot pose as another site.
std::string site(std::string_view url);

// "just now", "5 min ago", "3 h ago", "2 days ago", then the date.
std::string ago(std::int64_t now, std::int64_t then);

// A source's time in words: ago(), or "today" and "yesterday" when all that is
// known is the day, or "no time given".
std::string when(std::int64_t now, const Source& s);

}  // namespace scoops::model
