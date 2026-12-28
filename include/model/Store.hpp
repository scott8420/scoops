#pragma once
// model/Store.hpp -- the story file (SQLite). The only code that writes SQLite.
//
// The file is readable by its owner only (0600). A batch goes in whole or not
// at all. Scoop text is insert-only: a trigger in the file itself refuses any
// change to a headline, sentence or dispute (ARCHITECTURE section 3).
//
// One Store is one connection: use it from the thread that opened it.
#include "model/More.hpp"
#include "model/Notes.hpp"
#include "model/Scoop.hpp"
#include "model/Usage.hpp"

#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

struct sqlite3;

namespace scoops::model {

class Store {
public:
    template <class T> using Result = std::expected<T, std::string>;   // or one plain reason

    // Opens the file, making it and its folder if need be.
    static Result<std::unique_ptr<Store>> open(const std::filesystem::path& file);
    ~Store();
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;

    // Stores one fetch and gives back its id. Refuses the whole batch if any
    // scoop has a problem().
    Result<std::int64_t> add_batch(const Batch& batch);

    // The newest fetch, scoops in rank order. Empty when there is none yet.
    Result<std::optional<Batch>> last_batch() const;

    // One scoop from any batch; empty if there is none with that id.
    Result<std::optional<Scoop>> scoop(std::int64_t id) const;

    // Tell me more, kept so that opening it again is free. Final, like a scoop:
    // a second one for the same scoop is refused. Empty when there is none.
    Result<std::optional<Detail>> detail(std::int64_t scoop) const;
    std::string add_detail(const Detail& d);

    // What Scott said and pressed. Leaving out the value erases the record and
    // its evidence, and overwrites them in the file. Empty = done, or why not.
    Result<std::map<Notes::Id, Note>> notes() const;
    std::string put_note(Notes::Id id, const std::optional<Note>& note);

    // What the gauge request said, as long as it was read against these views
    // (Pass2.hpp, views_mark). Putting replaces every read there was, so none is
    // left over from views Scott has changed or erased. Empty = done, or why not.
    Result<std::map<std::int64_t, Read>> reads(const std::string& mark) const;
    std::string put_reads(const std::vector<Read>& reads, const std::string& mark);

    // What a fetch used, whether or not it brought anything back: a failed
    // request can still be billed. `purpose` is which request it was ("news",
    // "comment", "gauge", "more").
    Result<std::int64_t> add_usage(std::int64_t time, const std::string& purpose, const std::string& model,
                                   const Usage& usage);
    // last: the last fetch of news. month and all: every request.
    struct Spent { double last = 0, month = 0, all = 0; };   // estimated dollars
    Result<Spent> spent(std::int64_t month_start) const;

private:
    explicit Store(sqlite3* db) : m_db(db) {}
    sqlite3* m_db;
};

}  // namespace scoops::model
