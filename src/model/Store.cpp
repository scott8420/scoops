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

constexpr int kVersion = 1;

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
        if (version(db) == 0) {
            Transaction t(db);
            if (version(db) == 0) exec(db, kSchema);          // another window may have just done it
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
        Statement so(m_db, "SELECT title, url, time, day_only FROM sources WHERE scoop = ? ORDER BY id");
        sc.bind(1, out.id);
        while (sc.step()) {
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
            so.reset();
            so.bind(1, s.id);
            while (so.step())
                s.sources.push_back({so.text(0), so.text(1),
                                     so.null(2) ? std::nullopt : std::optional(so.number(2)), so.number(3) != 0});
            out.scoops.push_back(std::move(s));
        }
        return out;
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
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
        Statement st(m_db, "SELECT COALESCE((SELECT dollars FROM usage ORDER BY id DESC LIMIT 1), 0), "
                           "COALESCE(SUM(CASE WHEN time >= ? THEN dollars END), 0), "
                           "COALESCE(SUM(dollars), 0) FROM usage");
        st.bind(1, month_start).step();
        return Spent{st.real(0), st.real(1), st.real(2)};
    } catch (const std::exception& e) {
        return std::unexpected(e.what());
    }
}

}  // namespace scoops::model
