#include "model/Store.hpp"

#include <json.hpp>
#include <sqlite3.h>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace scoops::model {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr int kVersion = 4;

constexpr const char* kSchema = R"sql(
CREATE TABLE batches (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  fetched INTEGER NOT NULL,
  model TEXT NOT NULL,
  dropped INTEGER NOT NULL DEFAULT 0);
CREATE TABLE scoops (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  batch INTEGER NOT NULL REFERENCES batches(id) ON DELETE CASCADE,
  rank INTEGER NOT NULL,
  headline TEXT NOT NULL,
  sentences TEXT NOT NULL,
  disputes TEXT NOT NULL,
  subjects TEXT NOT NULL,
  UNIQUE (batch, rank));
CREATE TABLE sources (
  id INTEGER PRIMARY KEY,
  scoop INTEGER NOT NULL REFERENCES scoops(id) ON DELETE CASCADE,
  title TEXT NOT NULL,
  url TEXT NOT NULL,
  time INTEGER,
  day_only INTEGER NOT NULL DEFAULT 0);
CREATE TABLE usage (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  time INTEGER NOT NULL,
  purpose TEXT NOT NULL,
  model TEXT NOT NULL,
  input INTEGER NOT NULL,
  cache_write INTEGER NOT NULL,
  cache_read INTEGER NOT NULL,
  output INTEGER NOT NULL,
  searches INTEGER NOT NULL,
  dollars REAL NOT NULL);
CREATE INDEX sources_scoop ON sources(scoop);
CREATE TRIGGER scoop_text_is_final
  BEFORE UPDATE OF headline, sentences, disputes ON scoops
  BEGIN SELECT RAISE(ABORT, 'scoop text cannot be changed'); END;
PRAGMA user_version = 1;
)sql";

// s004. scoop is empty for a weight set by hand.
constexpr const char* kSchema2 = R"sql(
CREATE TABLE notes (
  id INTEGER PRIMARY KEY,
  kind TEXT NOT NULL CHECK (kind IN ('comment', 'up', 'down', 'hide', 'set')),
  scoop INTEGER REFERENCES scoops(id),
  time INTEGER NOT NULL,
  text TEXT NOT NULL,
  read INTEGER NOT NULL,
  meaning TEXT NOT NULL,
  tone TEXT NOT NULL);
CREATE TABLE evidence (
  id INTEGER PRIMARY KEY,
  note INTEGER NOT NULL REFERENCES notes(id) ON DELETE CASCADE,
  subject TEXT NOT NULL,
  axis TEXT NOT NULL CHECK (axis IN ('interest', 'view')),
  step INTEGER NOT NULL,
  position TEXT NOT NULL);
CREATE INDEX evidence_note ON evidence(note);
PRAGMA user_version = 2;
)sql";

// s005. A correction is a comment that also says where the gauge was set.
constexpr const char* kSchema3 = R"sql(
ALTER TABLE notes ADD COLUMN gauge INTEGER CHECK (gauge BETWEEN -2 AND 2);
CREATE TABLE gauge (
  scoop INTEGER PRIMARY KEY REFERENCES scoops(id) ON DELETE CASCADE,
  score INTEGER CHECK (score BETWEEN -2 AND 2),
  reason TEXT NOT NULL,
  views TEXT NOT NULL);
PRAGMA user_version = 3;
)sql";

// s006. colors: a note of its own kind, kept apart because it is not learning.
constexpr const char* kSchema4 = R"sql(
CREATE TABLE colors (
  id INTEGER PRIMARY KEY,
  time INTEGER NOT NULL,
  page TEXT NOT NULL UNIQUE,
  color TEXT NOT NULL);
CREATE TABLE details (
  scoop INTEGER PRIMARY KEY REFERENCES scoops(id) ON DELETE CASCADE,
  time INTEGER NOT NULL,
  model TEXT NOT NULL,
  paragraphs TEXT NOT NULL,
  disputes TEXT NOT NULL,
  sources TEXT NOT NULL);
CREATE TRIGGER detail_is_final BEFORE UPDATE ON details
BEGIN SELECT RAISE(ABORT, 'the longer account is final'); END;
PRAGMA user_version = 4;
)sql";

constexpr const char* kKinds[] = {"comment", "up", "down", "hide", "set"};   // Note::Kind, in order

// Inside this file errors are thrown; the public functions turn them into a
// plain reason, so nothing escapes to the window.
[[noreturn]] void fail(sqlite3* db) { throw std::runtime_error(sqlite3_errmsg(db)); }

void exec(sqlite3* db, const char* sql) {
    if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr) != SQLITE_OK) fail(db);
}

class Statement {
public:
    Statement(sqlite3* db, const char* sql) : m_db(db) {
        if (sqlite3_prepare_v2(db, sql, -1, &m_st, nullptr) != SQLITE_OK) fail(db);
    }
    ~Statement() { sqlite3_finalize(m_st); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    Statement& bind(int i, std::int64_t v) { return ok(sqlite3_bind_int64(m_st, i, v)); }
    Statement& bind(int i, double v) { return ok(sqlite3_bind_double(m_st, i, v)); }
    Statement& bind(int i, const std::string& v) {
        return ok(sqlite3_bind_text64(m_st, i, v.data(), v.size(), SQLITE_TRANSIENT, SQLITE_UTF8));
    }
    Statement& bind(int i, const std::optional<std::int64_t>& v) {
        return v ? bind(i, *v) : ok(sqlite3_bind_null(m_st, i));
    }
    bool step() {
        const int rc = sqlite3_step(m_st);
        if (rc != SQLITE_ROW && rc != SQLITE_DONE) fail(m_db);
        return rc == SQLITE_ROW;
    }
    void reset() { sqlite3_reset(m_st); }

    std::int64_t number(int i) const { return sqlite3_column_int64(m_st, i); }
    double       real(int i) const { return sqlite3_column_double(m_st, i); }
    bool         null(int i) const { return sqlite3_column_type(m_st, i) == SQLITE_NULL; }
    std::string  text(int i) const {
        const auto* p = reinterpret_cast<const char*>(sqlite3_column_text(m_st, i));
        return p ? std::string(p, static_cast<std::size_t>(sqlite3_column_bytes(m_st, i))) : "";
    }

private:
    Statement& ok(int rc) {
        if (rc != SQLITE_OK) fail(m_db);
        return *this;
    }
    sqlite3*      m_db;
    sqlite3_stmt* m_st = nullptr;
};

// All or nothing: rolls back unless commit() was reached.
class Transaction {
public:
    explicit Transaction(sqlite3* db) : m_db(db) { exec(db, "BEGIN IMMEDIATE"); }
    ~Transaction() { if (!m_done) sqlite3_exec(m_db, "ROLLBACK", nullptr, nullptr, nullptr); }
    void commit() { exec(m_db, "COMMIT"); m_done = true; }
private:
    sqlite3* m_db;
    bool     m_done = false;
};

int version(sqlite3* db) {
    Statement st(db, "PRAGMA user_version");
    st.step();
    return static_cast<int>(st.number(0));
}

// The write-ahead file still holds the old pages: empty it, so erased words are
// gone from the disk and not only from the table. If the fetch is reading just
// now it is left for the next time.
void empty_wal(sqlite3* db) {
    sqlite3_wal_checkpoint_v2(db, nullptr, SQLITE_CHECKPOINT_TRUNCATE, nullptr, nullptr);
}

std::optional<std::int64_t> whole(const std::optional<int>& n) {
    return n ? std::optional<std::int64_t>(*n) : std::nullopt;
}

// From a row of: id, rank, headline, sentences, disputes, subjects.
Scoop read_scoop(sqlite3* db, const Statement& sc) {
    Scoop s;
    s.id        = sc.number(0);
    s.rank      = static_cast<int>(sc.number(1));
    s.headline  = sc.text(2);
    s.sentences = json::parse(sc.text(3)).get<std::vector<std::string>>();
    for (const auto& d : json::parse(sc.text(4)))
        s.disputes.push_back({d.at("sentence").get<int>(), d.at("who_says").get<std::string>()});
    const auto subjects = json::parse(sc.text(5));
    subjects.at("broad").get_to(s.broad);
    subjects.at("finer").get_to(s.finer);
    Statement so(db, "SELECT title, url, time, day_only FROM sources WHERE scoop = ? ORDER BY id");
    so.bind(1, s.id);
    while (so.step())
        s.sources.push_back({so.text(0), so.text(1),
                             so.null(2) ? std::nullopt : std::optional(so.number(2)), so.number(3) != 0});
    return s;
}

// SQLite would make the file with everyone's read bit on; make it first. Its
// -wal and -shm files copy the mode of this one.
void make_private(const fs::path& file) {
    if (file.has_parent_path()) fs::create_directories(file.parent_path());
    const int fd = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0) throw std::runtime_error(std::strerror(errno));
    const int rc = ::fchmod(fd, 0600);
    const int why = errno;
    ::close(fd);
    if (rc != 0) throw std::runtime_error(std::strerror(why));
}

}  // namespace

Store::~Store() { sqlite3_close(m_db); }

Store::Result<std::unique_ptr<Store>> Store::open(const fs::path& file) {
    try {
        make_private(file);
        sqlite3* db = nullptr;
        const int rc = sqlite3_open_v2(file.c_str(), &db, SQLITE_OPEN_READWRITE, nullptr);
        std::unique_ptr<Store> store(new Store(db));          // closes db whatever happens next
        if (rc != SQLITE_OK) return std::unexpected(db ? sqlite3_errmsg(db) : "out of memory");
        sqlite3_busy_timeout(db, 3000);
        exec(db, "PRAGMA journal_mode = WAL; PRAGMA foreign_keys = ON; PRAGMA secure_delete = ON;");
        if (version(db) < kVersion) {
            Transaction t(db);
            if (version(db) == 0) exec(db, kSchema);          // asked again inside: the other
            if (version(db) == 1) exec(db, kSchema2);         // connection may have just done it
            if (version(db) == 2) exec(db, kSchema3);
            if (version(db) == 3) exec(db, kSchema4);
            t.commit();
        }
        if (version(db) != kVersion) return std::unexpected("it was made by a newer Scoops");
        return store;
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

Store::Result<std::int64_t> Store::add_batch(const Batch& batch) {
    for (const auto& s : batch.scoops)
        if (const auto why = problem(s); !why.empty())
            return std::unexpected("story " + std::to_string(s.rank) + " has " + why);
    try {
        Transaction t(m_db);
        Statement b(m_db, "INSERT INTO batches (fetched, model, dropped) VALUES (?, ?, ?)");
        b.bind(1, batch.fetched).bind(2, batch.model).bind(3, std::int64_t{batch.dropped}).step();
        const std::int64_t batch_id = sqlite3_last_insert_rowid(m_db);

        Statement sc(m_db, "INSERT INTO scoops (batch, rank, headline, sentences, disputes, subjects) "
                           "VALUES (?, ?, ?, ?, ?, ?)");
        Statement so(m_db, "INSERT INTO sources (scoop, title, url, time, day_only) VALUES (?, ?, ?, ?, ?)");
        for (const auto& s : batch.scoops) {
            auto disputes = json::array();
            for (const auto& d : s.disputes)
                disputes.push_back({{"sentence", d.sentence}, {"who_says", d.who_says}});
            sc.reset();
            sc.bind(1, batch_id).bind(2, std::int64_t{s.rank}).bind(3, s.headline)
              .bind(4, json(s.sentences).dump()).bind(5, disputes.dump())
              .bind(6, json{{"broad", s.broad}, {"finer", s.finer}}.dump()).step();
            const std::int64_t scoop_id = sqlite3_last_insert_rowid(m_db);
            for (const auto& src : s.sources) {
                so.reset();
                so.bind(1, scoop_id).bind(2, src.title).bind(3, src.url).bind(4, src.time)
                  .bind(5, std::int64_t{src.day_only}).step();
            }
        }
        t.commit();
        return batch_id;
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

Store::Result<std::optional<Batch>> Store::last_batch() const {
    try {
        Statement b(m_db, "SELECT id, fetched, model, dropped FROM batches ORDER BY id DESC LIMIT 1");
        if (!b.step()) return std::nullopt;
        Batch out;
        out.id      = b.number(0);
        out.fetched = b.number(1);
        out.model   = b.text(2);
        out.dropped = static_cast<int>(b.number(3));

        Statement sc(m_db, "SELECT id, rank, headline, sentences, disputes, subjects "
                           "FROM scoops WHERE batch = ? ORDER BY rank");
        sc.bind(1, out.id);
        while (sc.step()) out.scoops.push_back(read_scoop(m_db, sc));
        return out;
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

Store::Result<std::optional<Scoop>> Store::scoop(std::int64_t id) const {
    try {
        Statement sc(m_db, "SELECT id, rank, headline, sentences, disputes, subjects FROM scoops WHERE id = ?");
        if (!sc.bind(1, id).step()) return std::nullopt;
        return read_scoop(m_db, sc);
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

Store::Result<std::optional<Detail>> Store::detail(std::int64_t scoop) const {
    try {
        Statement st(m_db, "SELECT time, model, paragraphs, disputes, sources FROM details WHERE scoop = ?");
        if (!st.bind(1, scoop).step()) return std::nullopt;
        Detail d;
        d.scoop = scoop;
        d.time = st.number(0);
        d.model = st.text(1);
        d.paragraphs = json::parse(st.text(2)).get<std::vector<std::string>>();
        for (const auto& e : json::parse(st.text(3)))
            d.disputes.push_back({e.at("paragraph").get<int>(), e.at("who_says").get<std::string>()});
        for (const auto& e : json::parse(st.text(4)))
            d.sources.push_back({e.at("title").get<std::string>(), e.at("url").get<std::string>(),
                                 e.at("time").is_null() ? std::nullopt : std::optional(e.at("time").get<std::int64_t>()),
                                 e.at("day_only").get<bool>()});
        return d;
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

std::string Store::add_detail(const Detail& d) {
    try {
        auto disputes = json::array(), sources = json::array();
        for (const auto& e : d.disputes) disputes.push_back({{"paragraph", e.sentence}, {"who_says", e.who_says}});
        for (const auto& s : d.sources)
            sources.push_back({{"title", s.title}, {"url", s.url}, {"time", s.time ? json(*s.time) : json()},
                               {"day_only", s.day_only}});
        Statement(m_db, "INSERT INTO details (scoop, time, model, paragraphs, disputes, sources) "
                        "VALUES (?, ?, ?, ?, ?, ?)")
            .bind(1, d.scoop).bind(2, d.time).bind(3, d.model).bind(4, json(d.paragraphs).dump())
            .bind(5, disputes.dump()).bind(6, sources.dump()).step();
        return "";
    } catch (const std::exception& e) {
        return e.what();
    }
}

Store::Result<std::map<Notes::Id, Note>> Store::notes() const {
    try {
        std::map<Notes::Id, Note> out;
        Statement st(m_db, "SELECT id, kind, scoop, time, text, read, meaning, tone, gauge FROM notes");
        while (st.step()) {
            Note n;
            const auto kind = st.text(1);
            for (int i = 0; i < 5; ++i) if (kind == kKinds[i]) n.kind = static_cast<Note::Kind>(i);
            n.scoop   = st.number(2);
            n.time    = st.number(3);
            n.text    = st.text(4);
            n.read    = st.number(5) != 0;
            n.meaning = st.text(6);
            n.tone    = st.text(7);
            if (!st.null(8)) n.gauge = static_cast<int>(st.number(8));
            out.emplace(st.number(0), std::move(n));
        }
        Statement co(m_db, "SELECT id, time, page, color FROM colors");
        while (co.step()) {
            Note n;
            n.kind    = Note::Kind::Color;
            n.time    = co.number(1);
            n.text    = co.text(2);
            n.meaning = co.text(3);
            out.emplace(co.number(0), std::move(n));
        }
        Statement ev(m_db, "SELECT note, subject, axis, step, position FROM evidence ORDER BY id");
        while (ev.step())
            out.at(ev.number(0)).evidence.push_back({ev.text(1), ev.text(2) == "view" ? Axis::View : Axis::Interest,
                                                     static_cast<int>(ev.number(3)), ev.text(4)});
        return out;
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

std::string Store::put_note(Notes::Id id, const std::optional<Note>& note) {
    try {
        {
            Transaction t(m_db);
            Statement(m_db, "DELETE FROM notes WHERE id = ?").bind(1, id).step();    // its evidence goes too
            Statement(m_db, "DELETE FROM colors WHERE id = ?").bind(1, id).step();
            if (note && note->kind == Note::Kind::Color) {
                Statement(m_db, "INSERT INTO colors (id, time, page, color) VALUES (?, ?, ?, ?)")
                    .bind(1, id).bind(2, note->time).bind(3, note->text).bind(4, note->meaning).step();
            } else if (note) {
                Statement st(m_db, "INSERT INTO notes (id, kind, scoop, time, text, read, meaning, tone, gauge) "
                                   "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
                st.bind(1, id).bind(2, std::string(kKinds[static_cast<int>(note->kind)]))
                  .bind(3, note->scoop ? std::optional(note->scoop) : std::nullopt).bind(4, note->time)
                  .bind(5, note->text).bind(6, std::int64_t{note->read}).bind(7, note->meaning)
                  .bind(8, note->tone).bind(9, whole(note->gauge)).step();
                Statement ev(m_db, "INSERT INTO evidence (note, subject, axis, step, position) VALUES (?, ?, ?, ?, ?)");
                for (const auto& e : note->evidence) {
                    ev.reset();
                    ev.bind(1, id).bind(2, e.subject).bind(3, std::string(e.axis == Axis::View ? "view" : "interest"))
                      .bind(4, std::int64_t{e.step}).bind(5, e.position).step();
                }
            }
            t.commit();
        }
        empty_wal(m_db);
        return "";
    } catch (const std::exception& e) {
        return e.what();
    }
}

Store::Result<std::map<std::int64_t, Read>> Store::reads(const std::string& mark) const {
    try {
        std::map<std::int64_t, Read> out;
        Statement st(m_db, "SELECT scoop, score, reason FROM gauge WHERE views = ?");
        st.bind(1, mark);
        while (st.step())
            out[st.number(0)] = {st.number(0),
                                 st.null(1) ? std::nullopt : std::optional(static_cast<int>(st.number(1))), st.text(2)};
        return out;
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

std::string Store::put_reads(const std::vector<Read>& reads, const std::string& mark) {
    try {
        {
            Transaction t(m_db);
            exec(m_db, "DELETE FROM gauge");
            Statement st(m_db, "INSERT INTO gauge (scoop, score, reason, views) VALUES (?, ?, ?, ?)");
            for (const auto& r : reads) {
                st.reset();
                st.bind(1, r.scoop).bind(2, whole(r.score)).bind(3, r.reason).bind(4, mark).step();
            }
            t.commit();
        }
        empty_wal(m_db);
        return "";
    } catch (const std::exception& e) {
        return e.what();
    }
}

Store::Result<std::int64_t> Store::add_usage(std::int64_t time, const std::string& purpose,
                                             const std::string& model, const Usage& u) {
    try {
        Statement st(m_db, "INSERT INTO usage (time, purpose, model, input, cache_write, cache_read, output, "
                           "searches, dollars) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
        st.bind(1, time).bind(2, purpose).bind(3, model).bind(4, u.input).bind(5, u.cache_write)
          .bind(6, u.cache_read).bind(7, u.output).bind(8, u.searches).bind(9, u.dollars).step();
        return sqlite3_last_insert_rowid(m_db);
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

Store::Result<Store::Spent> Store::spent(std::int64_t month_start) const {
    try {
        Statement st(m_db, "SELECT COALESCE((SELECT dollars FROM usage WHERE purpose = 'news' ORDER BY id DESC LIMIT 1), 0), "
                           "COALESCE(SUM(CASE WHEN time >= ? THEN dollars END), 0), "
                           "COALESCE(SUM(dollars), 0) FROM usage");
        st.bind(1, month_start).step();
        return Spent{st.real(0), st.real(1), st.real(2)};
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

}  // namespace scoops::model
