// scoops_selftest -- the headless checks. No display, no network.
//
//   ./build/scoops_selftest

#include "model/Distill.hpp"
#include "model/Look.hpp"
#include "model/More.hpp"
#include "model/Notes.hpp"
#include "model/Pass1.hpp"
#include "model/Pass2.hpp"
#include "model/Reply.hpp"
#include "model/Settings.hpp"
#include "model/Sources.hpp"
#include "model/Order.hpp"
#include "model/Sample.hpp"
#include "model/Scoop.hpp"
#include "model/Shortcuts.hpp"
#include "model/Stones.hpp"
#include "model/Store.hpp"
#include "model/Tint.hpp"
#include "model/Undo.hpp"

#include <json.hpp>
#include <sqlite3.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace model = scoops::model;

namespace {
int g_pass = 0, g_fail = 0;
void check(const std::string& name, bool ok, const std::string& detail = "") {
    if (ok) { ++g_pass; std::cout << "  PASS  " << name; }
    else    { ++g_fail; std::cout << "  FAIL  " << name; }
    if (!detail.empty()) std::cout << "  (" << detail << ")";
    std::cout << "\n";
}
}  // namespace

int main() {
    std::cout << "scoops_selftest\n";

    // ── Undo -- the one door, two pictures, gestures, merging (s046) ──────────
    {
        std::cout << "\n-- undo --\n";
        using model::Stones;
        using model::Stone;
        using Clock = model::StoneJournal::Clock;
        using SnapMap = std::vector<std::pair<std::string, Stone>>;
        const auto snap = [](const Stones& s) {
            SnapMap out;
            for (const auto& id : s.ids()) out.emplace_back(id, *s.get(id));
            return out;
        };
        const auto names = [](const Stones& s) {
            std::string out;
            for (const auto& id : s.ids()) out += s.get(id)->name + ",";
            return out;
        };
        // A fixture: three stones, LOADED (not a user choice -- not undoable).
        struct Fix {
            Stones s;
            model::StoneJournal j{s};
            std::vector<std::string> sel;
            Fix() {
                s.set_door([this] { return j.open(); });
                j.set_selection_source([this] { return sel; });
                Stones::Loading load(s);
                for (const char* n : {"Ruby", "Jade", "Onyx"}) {
                    const auto id = s.fresh_id();
                    s.put(id, Stone{n, 3, s.pos_after({})});
                }
            }
        };

        // THE GATE. Every verb the page offers, from a fresh fixture: nothing
        // written with the door shut; at least one step; undoing them all puts
        // the model back exactly; redoing them all reproduces the result.
        for (const auto& v : model::stones::verbs()) {
            Fix f;
            const auto first = f.s.ids().front();
            const auto before = snap(f.s);
            v.run(f.j, f.s, first);
            const auto after = snap(f.s);
            const auto steps = f.j.size();
            check("gate/" + v.name + ": through the one door", f.s.strays() == 0,
                  std::to_string(f.s.strays()) + " stray write(s)");
            check("gate/" + v.name + ": is a step", steps > 0 && !(after == before));
            for (std::size_t i = 0; i < steps; ++i) f.j.undo();
            check("gate/" + v.name + ": undo puts it back exactly", snap(f.s) == before);
            for (std::size_t i = 0; i < steps; ++i) f.j.redo();
            check("gate/" + v.name + ": redo reproduces it", snap(f.s) == after);
        }
        {   // ...and the gate bites: a write around the door is counted.
            Fix f;
            const auto id = f.s.ids().front();
            f.s.put(id, Stone{"sneaky", 3, 0.5});
            check("gate: a write around the door is a stray", f.s.strays() == 1);
        }

        {   // Delete comes back whole, in its place, under its id, selected.
            Fix f;
            const auto ids = f.s.ids();
            f.sel = {ids[1]};
            model::stones::remove(f.j, f.s, ids[1]);
            f.sel = {ids[2]};      // the UI selects the neighbour...
            f.j.reselect(f.sel);   // ...and tells the step
            check("delete: gone", names(f.s) == "Ruby,Onyx,", names(f.s));
            check("delete: the label names it", f.j.undo_label() == "Delete “Jade”", f.j.undo_label());
            const auto r = f.j.undo();
            check("delete: undo -- back in its place", names(f.s) == "Ruby,Jade,Onyx,", names(f.s));
            check("delete: undo -- the same id", f.s.ids()[1] == ids[1]);
            check("delete: undo hands back its selection", r.selection == std::vector<std::string>{ids[1]});
            const auto r2 = f.j.redo();
            check("delete: redo -- gone again, the neighbour selected",
                  names(f.s) == "Ruby,Onyx," && r2.selection == std::vector<std::string>{ids[2]});
        }

        {   // Created records: undo removes, redo brings back the same id.
            Fix f;
            const auto first = f.s.ids()[0];
            const auto made = model::stones::add(f.j, f.s, "Opal", first);
            check("add: just after the one given", names(f.s) == "Ruby,Opal,Jade,Onyx,", names(f.s));
            f.j.undo();
            check("add: undone", !f.s.get(made));
            f.j.redo();
            check("add: redone, same id, same place", f.s.get(made) && names(f.s) == "Ruby,Opal,Jade,Onyx,");
        }

        {   // A no-op is not a step.
            Fix f;
            const auto id = f.s.ids()[0];
            model::stones::rename(f.j, f.s, id, "Ruby");
            model::stones::remove(f.j, f.s, "nope");
            model::stones::move_up(f.j, f.s, id);   // already first
            check("no-op: nothing kept", f.j.size() == 0 && !f.j.can_undo());
        }

        {   // Merging: arrows on the slider fold into one step inside the window.
            Fix f;
            const auto id = f.s.ids()[0];
            const auto t0 = Clock::now();
            model::stones::resize(f.j, f.s, id, 4);
            f.j.run("Size", {id}, [&] { auto v = *f.s.get(id); v.size = 5; f.s.put(id, v); }, "size:" + id,
                    t0 + std::chrono::milliseconds(400));
            f.j.run("Size", {id}, [&] { auto v = *f.s.get(id); v.size = 6; f.s.put(id, v); }, "size:" + id,
                    t0 + std::chrono::milliseconds(800));
            check("merge: three presses, one step", f.j.size() == 1, std::to_string(f.j.size()));
            f.j.run("Size", {id}, [&] { auto v = *f.s.get(id); v.size = 7; f.s.put(id, v); }, "size:" + id,
                    t0 + std::chrono::seconds(10));
            check("merge: after the window, a new step", f.j.size() == 2);
            f.j.undo();
            f.j.undo();
            check("merge: two undos, back to the start", f.s.get(id)->size == 3);
            // Another stone's key never merges into this one's step.
            Fix g;
            const auto a = g.s.ids()[0], b = g.s.ids()[1];
            model::stones::resize(g.j, g.s, a, 5);
            model::stones::resize(g.j, g.s, b, 5);
            check("merge: a different key is a different step", g.j.size() == 2);
            // Nor into a step that was undone.
            model::stones::resize(g.j, g.s, b, 6);
            g.j.undo();
            model::stones::resize(g.j, g.s, b, 7);
            check("merge: never into an undone step", g.j.size() == 2 && g.j.can_undo() && !g.j.can_redo());
            // Back to where it started inside the window: the step goes away.
            Fix h;
            const auto c = h.s.ids()[0];
            model::stones::resize(h.j, h.s, c, 4);
            model::stones::resize(h.j, h.s, c, 3);
            check("merge: there and back again is no step", h.j.size() == 0);
        }

        {   // A gesture is one step, however many writes the drag made.
            Fix f;
            const auto id = f.s.ids()[0];
            model::stones::drag_begin(f.j, f.s, id);
            for (int n = 4; n <= 9; ++n) model::stones::drag_to(f.j, f.s, id, n);
            check("gesture: open while dragging", f.j.in_gesture() && f.j.size() == 0);
            model::stones::drag_end(f.j);
            check("gesture: a six-write drag is one step", f.j.size() == 1 && f.s.get(id)->size == 9);
            f.j.undo();
            check("gesture: one undo, back to the start", f.s.get(id)->size == 3);
            // Escape mid-drag: back, and nothing kept.
            model::stones::drag_begin(f.j, f.s, id);
            model::stones::drag_to(f.j, f.s, id, 7);
            f.j.cancel();
            check("gesture: cancel puts it back and keeps nothing",
                  f.s.get(id)->size == 3 && !f.j.in_gesture() && f.j.can_redo());
            // Ctrl+Z mid-drag: the drag becomes a step, then is undone.
            model::stones::drag_begin(f.j, f.s, id);
            model::stones::drag_to(f.j, f.s, id, 2);
            f.j.undo();
            check("gesture: undo mid-drag closes the drag, then undoes it",
                  !f.j.in_gesture() && f.s.get(id)->size == 3 && f.j.can_redo());
            check("gesture: no stray writes", f.s.strays() == 0);
        }

        {   // A new step forgets the redo branch; Move keeps both stones in one step.
            Fix f;
            const auto ids = f.s.ids();
            model::stones::move_down(f.j, f.s, ids[0]);
            check("move: one step for both stones", f.j.size() == 1 && names(f.s) == "Jade,Ruby,Onyx,", names(f.s));
            f.j.undo();
            check("move: undone", names(f.s) == "Ruby,Jade,Onyx,");
            model::stones::rename(f.j, f.s, ids[2], "Coal");
            check("redo branch: a new step forgets it", !f.j.can_redo() && f.j.size() == 1);
        }

        {   // The cap: the oldest step falls off; the newest still undoes.
            Fix f;
            const auto id = f.s.ids()[0];
            for (std::size_t i = 0; i < model::StoneJournal::kMax + 20; ++i)
                model::stones::rename(f.j, f.s, id, "n" + std::to_string(i));
            check("cap: kMax steps kept", f.j.size() == model::StoneJournal::kMax);
            f.j.undo();
            check("cap: the newest still undoes", f.s.get(id)->name == "n" + std::to_string(model::StoneJournal::kMax + 18));
        }

        {   // on_change: the UI hears every journal change (labels, greying).
            Fix f;
            int heard = 0;
            f.j.set_on_change([&] { ++heard; });
            model::stones::rename(f.j, f.s, f.s.ids()[0], "X");
            f.j.undo();
            f.j.redo();
            f.j.clear();
            check("on_change: step, undo, redo, clear -- four", heard == 4, std::to_string(heard));
        }
    }

    // -- Shortcuts: the registry paradigm, exercised ---------------------------
    // A seed's claim isn't a fact until a consumer exercises it. The registry's
    // whole promise is that a key and its advertised row can't drift, because
    // both read one list -- so the guard that matters is pure and lives here:
    // no two chords may collide. (App wires from this same list; ShortcutsDialog
    // renders from it.)
    {
        namespace sc = scoops::model;

        check("shortcuts: format_accel renders modifiers + key",
              sc::format_accel("<Ctrl><Shift>n") == "Ctrl+Shift+N",
              sc::format_accel("<Ctrl><Shift>n"));
        check("shortcuts: format_accel maps a named key to its glyph",
              sc::format_accel("<Ctrl>question") == "Ctrl+?",
              sc::format_accel("<Ctrl>question"));

        {
            sc::ShortcutSpec derived; derived.accels = {"<Ctrl>question", "<Ctrl>slash"};
            check("shortcuts: display_keys derives + joins accels",
                  derived.display_keys() == "Ctrl+?  /  Ctrl+/",
                  derived.display_keys());
            sc::ShortcutSpec doc; doc.keys = "Click a recent";
            check("shortcuts: display_keys prefers an explicit key string",
                  doc.display_keys() == "Click a recent");
        }

        check("shortcuts: registry is populated",
              !sc::shortcut_registry().empty(),
              std::to_string(sc::shortcut_registry().size()) + " specs");
        check("shortcuts: registry is accel-collision-free",
              sc::find_accel_collisions().empty(),
              sc::find_accel_collisions().empty()
                  ? "clean" : sc::find_accel_collisions().front());

        // Sections authored A-Z + contiguous: the dialog walks linearly and
        // starts a heading on change, so a stray out-of-order row would split a
        // section into two headings.
        {
            std::vector<std::string> secs;
            for (const auto& r : sc::shortcut_registry())
                if (secs.empty() || secs.back() != r.section) secs.push_back(r.section);
            std::vector<std::string> sorted = secs;
            std::sort(sorted.begin(), sorted.end());
            check("shortcuts: sections are contiguous and A-Z ordered", secs == sorted);
        }

        // The doc-only half of the paradigm: a gesture row documents without
        // binding (no accels), but must still show keys.
        {
            bool ok = true, saw_doc_only = false;
            for (const auto& r : sc::shortcut_registry())
                if (r.action.empty()) {
                    saw_doc_only = true;
                    if (!r.accels.empty() || r.keys.empty()) ok = false;
                }
            check("shortcuts: a doc-only row binds nothing but still displays keys",
                  ok && saw_doc_only);
        }
    }

    // -- The look: the sidebar as data, and the stylesheet's tints -------------
    {
        namespace lk = scoops::model::look;
        const auto nav = lk::scoops_nav();
        const auto problems = lk::lint(nav);
        check("look: the sidebar lints clean", problems.empty(), problems.empty() ? "" : problems.front());

        // REQUIREMENTS R2.7 and R9.2: the pages and their starting colours.
        std::string got;
        for (const auto& e : nav) if (!e.section) got += e.id + "=" + e.tint + " ";
        check("look: the pages and their starting colours",
              got == "importance=magenta interests=teal learned=violet ", got);

        auto bad = nav;
        bad.push_back({false, "importance", "", "Twice", "beige", ""});
        check("look: lint catches a duplicate page and an unknown colour", lk::lint(bad).size() == 2);

        std::ifstream in(SCOOPS_LOOK_CSS);
        std::stringstream ss;
        ss << in.rdbuf();
        const std::string css = ss.str();
        auto have = lk::css_tints(css);
        auto want = lk::tints();
        std::sort(have.begin(), have.end());
        std::sort(want.begin(), want.end());
        check("look: every colour has its rule in look.css, and none extra", have == want,
              std::to_string(have.size()) + " colours");
        check("look: no double hyphen inside a look.css comment", !lk::css_comment_has_double_hyphen(css));

        // RULES 20: a page colour never touches the gauge, disputed or source marks.
        bool clean = true;
        std::istringstream lines(css);
        for (std::string line; std::getline(lines, line);)
            if (line.find(".tint-") != std::string::npos)
                for (const char* mark : {".gauge", ".disputed", ".source"})
                    if (line.find(mark) != std::string::npos) clean = false;
        check("look: no page colour touches the gauge, disputed or source marks", clean);
    }

    // -- Scoops: the facts on a card -------------------------------------------
    {
        std::cout << "\n-- scoops --\n";
        using model::site;
        check("site: the plain host", site("https://www.Example.com:443/a?b#c") == "example.com");
        check("site: reads past a name that poses as another site",
              site("https://example.com@evil.test/x") == "evil.test" &&
              site("https://evil.test\\@example.com/") == "evil.test");
        check("site: only web links count",
              site("javascript:alert(1)").empty() && site("file:///etc/passwd").empty() &&
              site("example.com").empty() && site("https://").empty());

        const std::int64_t t = 1'800'000'000;
        check("ago: minutes, hours, days",
              model::ago(t, t - 5) == "just now" && model::ago(t, t - 300) == "5 min ago" &&
              model::ago(t, t - 7200) == "2 h ago" && model::ago(t, t - 86400) == "1 day ago" &&
              model::ago(t, t - 3 * 86400) == "3 days ago");
        check("ago: a date after a week, and for a time still to come",
              model::ago(t, t - 8 * 86400).size() == 10 && model::ago(t, t + 86400).size() == 10);

        const auto sample = model::sample_batch(t);
        bool sound = sample.scoops.size() == 15;
        std::string why;
        for (const auto& s : sample.scoops) {
            if (const auto p = model::problem(s); !p.empty()) { sound = false; why = s.headline + ": " + p; }
            if (s.sentences.size() < 2 || s.sentences.size() > 3) { sound = false; why = s.headline; }
            for (const auto& src : s.sources)
                if (const auto h = site(src.url); h != "example.com" && h != "example.org" && h != "example.net") {
                    sound = false; why = src.url;
                }
        }
        check("sample: 15 sound stories, links only to the example sites", sound, why);

        auto s = sample.scoops.front();
        s.sources.clear();
        check("problem: no source link, no scoop", model::problem(s) == "no source link");
        s = sample.scoops.front();
        s.disputes.front().sentence = 3;
        check("problem: a dispute must point at a sentence", !model::problem(s).empty());

        auto mixed = sample.scoops;
        std::reverse(mixed.begin(), mixed.end());
        const auto shown = model::order::importance(mixed);
        check("order: the top ten by importance, words untouched",
              shown == std::vector<model::Scoop>(sample.scoops.begin(), sample.scoops.begin() + 10));
    }

    // -- The story file --------------------------------------------------------
    {
        std::cout << "\n-- store --\n";
        namespace fs = std::filesystem;
        using model::Store;
        std::string tmpl = (fs::temp_directory_path() / "scoops-selftest-XXXXXX").string();
        if (!::mkdtemp(tmpl.data())) { std::cout << "no temporary folder\n"; return 1; }
        const fs::path dir = tmpl, file = dir / "new" / "scoops.db";
        const auto mode = [](const fs::path& p) {
            struct stat st{};
            return ::stat(p.c_str(), &st) == 0 ? st.st_mode & 0777 : 0u;
        };
        // The file as an outsider sees it: runs one statement, says if it worked.
        const auto raw = [&](const std::string& sql) {
            sqlite3* db = nullptr;
            sqlite3_open(file.c_str(), &db);
            const bool ok = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK;
            sqlite3_close(db);
            return ok;
        };
        // What was stored, as given: the ids are the store's own.
        const auto no_ids = [](model::Batch b) {
            b.id = 0;
            for (auto& s : b.scoops) s.id = 0;
            return b;
        };
        const auto sample = model::sample_batch(1'800'000'000);
        {
            auto st = Store::open(file);
            check("store: makes its folder and file", st.has_value(), st ? "" : st.error());
            if (!st) return 1;
            const auto none = (*st)->last_batch();
            check("store: a new file has no batch, and that is not an error", none && !*none);
            check("store: goes in", (*st)->add_batch(sample).has_value());
            const auto free = (*st)->spent(0);
            check("store: nothing spent yet", free && free->last == 0 && free->all == 0);
            model::Usage u{100, 0, 5, 50, 3, 0.25};
            const bool first = (*st)->add_usage(1000, "news", "claude-opus-5-6", u).has_value();
            u.dollars = 0.5;
            const bool second = (*st)->add_usage(2000, "news", "claude-opus-5-6", u).has_value();
            const auto sum = (*st)->spent(1500);
            check("store: the last fetch, this month, all time",
                  first && second && sum && sum->last == 0.5 && sum->month == 0.5 && sum->all == 0.75);
            check("store: only the owner can read it",
                  mode(file) == 0600 && mode(file.string() + "-wal") == 0600);

            auto bad = sample;
            bad.scoops.back().sources.clear();
            check("store: one bad scoop refuses the whole batch", !(*st)->add_batch(bad));
            bad = sample;
            bad.scoops.back().rank = 1;     // fails in the file, after 14 went in
            const auto r = (*st)->add_batch(bad);
            const auto last = (*st)->last_batch();
            check("store: a failure part way leaves the old batch whole",
                  !r && last && *last && no_ids(**last) == sample);
        }
        {
            auto st = Store::open(file);
            const auto last = st ? (*st)->last_batch() : std::unexpected(st.error());
            check("store: the same batch after closing and opening, word for word",
                  last && *last && no_ids(**last) == sample);

            check("store: the file refuses to change a headline, sentence or dispute",
                  !raw("UPDATE scoops SET headline = 'x'") && !raw("UPDATE scoops SET sentences = '[]'") &&
                  !raw("UPDATE scoops SET disputes = '[]'"));

            auto next = sample;
            next.scoops.resize(2);
            next.fetched -= 999;            // newest means last stored, whatever the clock said
            check("store: the newest batch is the one shown",
                  (*st)->add_batch(next) && no_ids(**(*st)->last_batch()) == next);

            raw("DROP TRIGGER scoop_text_is_final");
            raw("UPDATE scoops SET sentences = 'not json'");
            check("store: a damaged file is an error, not a crash", !(*st)->last_batch());
        }
        raw("PRAGMA user_version = 99");
        const auto newer = Store::open(file);
        check("store: leaves a newer Scoops' file alone", !newer, newer ? "" : newer.error());
        std::ofstream(dir / "junk.db") << std::string(4096, 'x');
        check("store: a file that is not a database is an error", !Store::open(dir / "junk.db"));
        fs::remove_all(dir);
    }

    // -- Pass 1: what it asks, and what it believes -----------------------------
    {
        std::cout << "\n-- writing the news --\n";
        using nlohmann::json;
        const std::int64_t now = 1'800'000'000;
        const auto body = model::pass1_body({"claude-opus-5-6", "2026-12-28", {}});
        const auto j = json::parse(body);
        check("pass 1: the same input gives the same request, byte for byte",
              body == model::pass1_body({"claude-opus-5-6", "2026-12-28", {}}));
        std::string keys;
        for (const auto& [k, v] : j.items()) keys += k + " ";
        check("pass 1: only the fields it should have",
              keys == "fallbacks max_tokens messages model output_config stream system tools ", keys);
        // The core rule, by structure: Pass1Input is a model, a date, and wording
        // that can only be a scoop's own. A field added to it stops this line
        // compiling, so nobody adds one by accident.
        const model::Pass1Input given{"m", "d", {}};
        const auto& [only_model, only_today, only_wording] = given;
        static_assert(std::is_same_v<decltype(given.avoid), std::vector<model::AvoidWording>>);
        check("pass 1: the request says only the date about today",
              only_model == "m" && only_today == "d" && only_wording.empty() &&
              j["messages"].size() == 1 &&
              j["messages"][0]["content"] == "Today is 2026-12-28. Write today's digest.");
        check("pass 1: searches are capped and direct",
              j["tools"][0]["max_uses"] == model::kSearchesPerRequest &&
              j["tools"][0]["allowed_callers"] == json::array({"direct"}));
        check("pass 1: Haiku is not asked to fall back",
              !json::parse(model::pass1_body({"claude-haiku-5-5", "2026-12-28", {}})).contains("fallbacks"));
        // Every object in the schema must close itself and require all it names.
        bool closed = true;
        const auto walk = [&](const auto& self, const json& n) -> void {
            if (n.is_object() && n.value("type", json()) == "object" && n.contains("properties"))
                if (n.value("additionalProperties", json(true)) != false ||
                    n["required"].size() != n["properties"].size()) closed = false;
            if (n.is_structured()) for (const auto& c : n) self(self, c);
        };
        walk(walk, j["output_config"]["format"]["schema"]);
        check("pass 1: the answer's schema is closed all the way down", closed);
        const auto more = json::parse(model::pass1_continue(body, R"([{"type":"x","s":"\u00e9"}])"));
        auto same = more;
        same["messages"].erase(1);
        check("pass 1: a pause sends the answer back and changes nothing else",
              more["messages"].size() == 2 && more["messages"][1]["role"] == "assistant" &&
              more["messages"][1]["content"][0]["s"] == "\u00e9" && same == j);

        using model::link_key;
        check("link: the same page however it is written",
              link_key("https://www.Example.com/a/?utm_source=x&id=7#top") == link_key("http://example.com/a?id=7"));
        check("link: different pages stay different",
              link_key("https://example.com/a?id=7") != link_key("https://example.com/a?id=8") &&
              link_key("https://example.com/a") != link_key("https://example.org/a") &&
              link_key("https://example.com/a") != link_key("https://example.com/A"));

        const auto age = [&](const char* w) { return model::read_age(w, now); };
        check("age: hours, days and dates",
              age("3 hours ago")->time == now - 10800 && !age("3 hours ago")->day_only &&
              age("2 days ago")->day_only && age("April 30, 2025")->day_only && age("2025-04-30T10:00:00Z") &&
              age("April 30, 2025")->time == age("2025-04-30")->time);
        check("age: anything unclear is no time, not a guess",
              !age("") && !age("recently") && !age("2 months ago") && !age("April 31, 2025") && !age("Smarch 3, 2025"));
        check("when: a day is shown as a day",
              model::when(now, {"", "", now, true}) == "today" &&
              model::when(now, {"", "", now - 86400, true}) == "yesterday" &&
              model::when(now, {"", "", std::nullopt, false}) == "no time given");

        model::SourceBook book;
        book.add({"https://www.example.com/wall", "The wall", "3 hours ago"}, now);
        book.add({"javascript:alert(1)", "Bad", ""}, now);
        const auto story = [](const std::string& head, std::vector<std::string> sentences,
                              std::vector<std::string> sources, int disputed = 0) {
            auto d = json::array();
            if (disputed) d.push_back({{"sentence", disputed}, {"who_says", "A says one thing. B says another."}});
            return json{{"headline", head}, {"sentences", sentences}, {"disputes", d}, {"broad", {"health"}},
                        {"finer", {"x"}}, {"sources", sources}};
        };
        const std::vector<std::string> two{"One.", "Two."};
        const auto read = [&](std::vector<json> stories) {
            return model::read_pass1(json{{"scoops", stories}}.dump(), book);
        };
        const auto got = read({story("made up", two, {"https://example.com/invented"}),
                               story("real", two, {"https://example.com/invented", "http://example.com/wall#x",
                                                   "https://example.com/wall"}, 2),
                               story("bad dispute", two, {"https://example.com/wall"}, 3),
                               story("long", {"1.", "2.", "3.", "4."}, {"https://example.com/wall"}),
                               story("bad link", two, {"javascript:alert(1)"})});
        check("A4: a story whose link was not in the search is dropped, and counted",
              got && got->scoops.size() == 1 && got->dropped == 4 && got->why.size() == 4);
        check("A4: a kept story shows the search's own link, title and time, once",
              got && got->scoops[0].sources ==
                         std::vector<model::Source>{{"The wall", "https://www.example.com/wall", now - 10800, false}});
        check("pass 1: ranks start at 1, disputes count from 0",
              got && got->scoops[0].rank == 1 && got->scoops[0].disputes[0].sentence == 1);
        check("pass 1: nothing usable is an error in words",
              !read({story("x", two, {"https://nowhere.test/"})}) && !read({}) && !model::read_pass1("hello", book));
        bool quiet = true;
        for (const auto& w : got->why) if (w.find("made up") != std::string::npos) quiet = false;
        check("RULES 16: the reasons for the log carry no story text", quiet);
    }

    // -- The streamed answer ----------------------------------------------------
    {
        std::cout << "\n-- reply --\n";
        const std::string stream =
            "event: message_start\r\ndata: {\"type\":\"message_start\",\"message\":{\"model\":\"claude-opus-5-6\","
            "\"usage\":{\"input_tokens\":10,\"output_tokens\":1}}}\r\n\r\n"
            "event: ping\ndata: {\"type\":\"ping\"}\n\n: a comment\n\n"
            "data: {\"type\":\"content_block_start\",\"index\":0,\"content_block\":{\"type\":\"server_tool_use\","
            "\"id\":\"s\",\"name\":\"web_search\",\"input\":{}}}\n\n"
            "data: {\"type\":\"content_block_delta\",\"index\":0,\"delta\":{\"type\":\"input_json_delta\",\"partial_json\":\"{\\\"query\\\":\"}}\n\n"
            "data: {\"type\":\"content_block_delta\",\"index\":0,\"delta\":{\"type\":\"input_json_delta\",\"partial_json\":\"\\\"q\\\"}\"}}\n\n"
            "data: {\"type\":\"content_block_stop\",\"index\":0}\n\n"
            "data: {\"type\":\"content_block_start\",\"index\":1,\"content_block\":{\"type\":\"web_search_tool_result\",\"content\":"
            "[{\"type\":\"web_search_result\",\"url\":\"https://example.com/\",\"title\":\"T\",\"page_age\":null}]}}\n\n"
            "data: {\"type\":\"content_block_start\",\"index\":2,\"content_block\":{\"type\":\"text\",\"text\":\"\"}}\n\n"
            "data: {\"type\":\"content_block_delta\",\"index\":2,\"delta\":{\"type\":\"text_delta\",\"text\":\"caf\"}}\n\n"
            "data: {\"type\":\"content_block_delta\",\"index\":2,\"delta\":{\"type\":\"text_delta\",\"text\":\"\u00e9\"}}\n\n"
            "data: {\"type\":\"something_new\"}\n\n"
            "data: {\"type\":\"message_delta\",\"delta\":{\"stop_reason\":\"end_turn\"},\"usage\":{\"input_tokens\":1000000,"
            "\"output_tokens\":100000,\"server_tool_use\":{\"web_search_requests\":2}}}\n\n"
            "data: {\"type\":\"message_stop\"}\n\n";
        const auto take = [&](std::size_t step) {
            model::ReplyStream s;
            for (std::size_t i = 0; i < stream.size(); i += step) s.feed(std::string_view(stream).substr(i, step));
            return std::pair(s.reply(), s.complete() && s.error().empty() && s.searches_so_far() == 1);
        };
        const auto [r, whole] = take(stream.size());
        check("reply: text, stop reason, pages found",
              whole && r.text == "caf\u00e9" && r.stop_reason == "end_turn" && r.hits.size() == 1 &&
              r.hits[0].page_age.empty());
        check("reply: a tool's input is put back together",
              nlohmann::json::parse(r.content_json)[0]["input"]["query"] == "q");
        bool same = true;
        for (std::size_t step : {1, 2, 7, 64})
            if (const auto [p, ok] = take(step); !ok || p.text != r.text || p.content_json != r.content_json) same = false;
        check("reply: the same however the bytes are split", same);
        check("cost: $4 and $20 a million, a cent a search", std::abs(r.usage.dollars - 6.02) < 1e-9,
              model::money(r.usage.dollars));
        check("cost: Haiku costs five times as much past 100,000 tokens",
              std::abs(model::estimate("claude-haiku-5-5", {100'000, 0, 0, 0, 0, 0}) - 0.01) < 1e-9 &&
              std::abs(model::estimate("claude-haiku-5-5", {200'000, 0, 0, 0, 0, 0}) - 0.10) < 1e-9);
        check("cost: in words", model::money(0) == "$0.00" && model::money(0.004) == "under $0.01" &&
                                model::money(1.239) == "$1.24");
        model::ReplyStream cut;
        cut.feed(std::string_view(stream).substr(0, 400));
        check("reply: a stream cut short is not complete", !cut.complete());
        model::ReplyStream bad;
        bad.feed("data: {\"type\":\"error\",\"error\":{\"type\":\"overloaded_error\",\"message\":\"x\"}}\n\n");
        check("reply: an error inside the stream", bad.error().find("overloaded") != std::string::npos);
        check("reply: only a finished or paused answer has nothing to say",
              model::stop_words("end_turn").empty() && model::stop_words("pause_turn").empty() &&
              !model::stop_words("refusal").empty() && !model::stop_words("schema_enforcement_failed").empty() &&
              !model::stop_words("").empty());
    }

    // -- What Scott likes --------------------------------------------------------
    {
        std::cout << "\n-- notes --\n";
        namespace fs = std::filesystem;
        namespace nt = model::notes;
        using model::Axis;
        using model::Note;
        using model::Notes;
        using nlohmann::json;
        const auto stories = model::sample_batch(1'800'000'000).scoops;

        // A scoop, and one of each kind of record already there.
        struct Fix {
            Notes n;
            model::NoteJournal j{n};
            model::Scoop s;
            Fix() {
                s.id = 7;
                s.rank = 1;
                s.headline = "Card fees hammered by the new cap";
                s.sentences = {"Fees fall to 1 percent.", "Banks object."};
                s.broad = {"business"};
                s.finer = {"card fees", "banks"};
                n.set_door([this] { return j.open(); });
                const Notes::Arriving g(n);
                n.put(n.fresh_id(), Note{Note::Kind::Comment, 7, 1, "Good, and overdue. Hammered is loaded.", true,
                                         "Supports the cap.", "hammered",
                                         {{"card fees", Axis::View, 2, "Card fees should be capped"},
                                          {"card fees", Axis::Interest, 1, ""}}});
                n.put(n.fresh_id(), Note{Note::Kind::Hide, 8, 2, "golf", true, "", "", {}});
                n.put(n.fresh_id(), Note{Note::Kind::Color, 0, 3, "learned", true, "rose", "", {}});
            }
        };
        const auto value = [](const Notes& n, const std::string& subject, Axis axis) {
            for (const auto& w : model::weights(n))
                if (w.axis == axis && model::same_subject(w.subject, subject)) return w.value;
            return 0;
        };

        for (const auto& v : nt::verbs()) {
            Fix f;
            const auto before = f.n.all();
            v.run(f.j, f.n, f.s);
            const auto after = f.n.all();
            const auto steps = f.j.size();
            f.j.undo();
            const bool back = f.n.all() == before;
            f.j.redo();
            check("A7: " + v.name + " is one step, undone and redone exactly",
                  steps == 1 && before != after && back && f.n.all() == after && f.n.strays() == 0);
        }
        {
            Fix f;
            const auto only_interest = [&] {
                for (const auto& [id, n] : f.n.all())
                    if (id != 1) for (const auto& e : n.evidence) if (e.axis == Axis::View) return false;
                return value(f.n, "card fees", Axis::View) == 2;
            };
            nt::thumb(f.j, f.n, f.s, true, 9);
            check("thumb: moves each finer subject by one, and not the broad one",
                  value(f.n, "card fees", Axis::Interest) == 2 && value(f.n, "Banks", Axis::Interest) == 1 &&
                  value(f.n, "business", Axis::Interest) == 0 && nt::thumb_of(f.n, 7) == 1);
            check("A8: a thumb moves interest only", only_interest());
            nt::thumb(f.j, f.n, f.s, false, 9);
            check("thumb: the other one takes its place",
                  value(f.n, "card fees", Axis::Interest) == 0 && nt::thumb_of(f.n, 7) == -1 && f.n.all().size() == 4);
            nt::thumb(f.j, f.n, f.s, false, 9);
            check("thumb: a lit one pressed again is taken back", nt::thumb_of(f.n, 7) == 0 && f.n.all().size() == 3);
            const auto w = model::weights(f.n).size();
            nt::hide(f.j, f.n, f.s, 9);
            check("A8: Not interested moves no weight at all",
                  model::weights(f.n).size() == w && model::hidden_subjects(f.n).size() == 2 && only_interest());
            check("hide: the same subject twice is not a step", !nt::hide(f.j, f.n, f.s, 9));
            auto plain = f.s;
            plain.finer.clear();
            check("thumb: a story with no finer subject uses the broad ones",
                  model::thumb_subjects(plain) == plain.broad && model::main_subject(plain) == "business");
        }
        {
            Fix f;
            nt::thumb(f.j, f.n, f.s, true, 9);
            nt::erase(f.j, f.n, 1);
            check("A9: erasing a comment takes back exactly what it added",
                  value(f.n, "card fees", Axis::View) == 0 && value(f.n, "card fees", Axis::Interest) == 1);
        }
        {
            Fix f;
            const auto interest = [&] {
                for (const auto& w : model::weights(f.n)) if (w.axis == Axis::Interest && w.subject == "card fees") return w;
                return model::Weight{};
            };
            for (int i = 0; i < 9; ++i) {
                auto s = f.s;
                s.id = 100 + i;
                nt::thumb(f.j, f.n, s, true, 9);
            }
            check("weight: held at five", value(f.n, "card fees", Axis::Interest) == 5);
            nt::set_weight(f.j, f.n, interest(), -3, 9);
            check("weight: set by hand is what it then is", value(f.n, "card fees", Axis::Interest) == -3);
            const auto records = f.n.all().size();
            nt::set_weight(f.j, f.n, interest(), 2, 9);
            check("weight: set again replaces, and does not pile up",
                  value(f.n, "card fees", Axis::Interest) == 2 && f.n.all().size() == records);
        }
        {   // The answer comes after the comment, sometimes after an undo.
            Fix f;
            const auto id = nt::comment(f.j, f.n, f.s, "More of this.", 9);
            check("comment: saved before it is read", id && !f.n.get(id)->read && f.n.get(id)->text == "More of this.");
            nt::arrived(f.j, f.n, id, "Wants more.", "", {{"banks", Axis::Interest, 1, ""}});
            check("comment: the answer is no step of its own",
                  f.j.size() == 1 && f.n.strays() == 0 && value(f.n, "banks", Axis::Interest) == 1);
            f.j.undo();
            check("comment: undone with all it added", !f.n.get(id) && value(f.n, "banks", Axis::Interest) == 0);
            f.j.redo();
            check("comment: redone already read", f.n.get(id)->read && value(f.n, "banks", Axis::Interest) == 1);
            const auto two = nt::comment(f.j, f.n, f.s, "And this.", 9);
            f.j.undo();
            nt::arrived(f.j, f.n, two, "Wants more.", "", {});
            check("comment: an answer never brings back an undone comment", !f.n.get(two));
            f.j.redo();
            check("comment: ...but is there if it is redone", f.n.get(two) && f.n.get(two)->read);
        }

        // Order.
        namespace od = model::order;
        const auto ranks = [](const std::vector<model::Scoop>& v) {
            std::string out;
            for (const auto& s : v) out += std::to_string(s.rank) + " ";
            return out;
        };
        const auto liked = stories.at(13).finer.empty() ? stories.at(13).broad.front() : stories.at(13).finer.front();
        const auto mine = od::interests(stories, {{liked, 4}}, {});
        check("My interests: the top three, then what weighs most",
              mine.size() == 10 && mine[0].rank == 1 && mine[1].rank == 2 && mine[2].rank == 3 && mine[3].rank == 14,
              ranks(mine));
        check("A3: the words of a scoop are the same whichever page picks it", mine[3] == stories[13]);
        check("My interests: with nothing learned it is Importance",
              od::interests(stories, {}, {}) == od::importance(stories));
        const auto top = model::main_subject(stories[0]);
        const auto without = od::interests(stories, {{top, 5}}, {top});
        check("My interests: a hidden subject goes, even from the top three",
              without.size() == 10 && without[0].rank != 1, ranks(without));
        check("A5: Importance does not take weights at all",
              std::is_same_v<decltype(&od::importance), std::vector<model::Scoop> (*)(std::vector<model::Scoop>)>);

        // Tone: only words of the scoop.
        Fix f;
        using model::AvoidWording;
        check("tone: only wording that is in the story, letter for letter",
              AvoidWording::from("hammered", f.s) && !AvoidWording::from("Hammered", f.s) &&
              !AvoidWording::from("I support the cap", f.s));
        check("tone: whole words, and nothing that could leave its quotes",
              !AvoidWording::from("hammer", f.s) && !AvoidWording::from("a\"b", f.s) && !AvoidWording::from("", f.s));
        check("tone: the fixed sentence",
              AvoidWording::from("hammered", f.s)->sentence() == "Avoid wording like \"hammered\".");

        // Reading a comment.
        Note note;
        note.text = "Overdue. Hammered is loaded.";
        const auto in = model::distill_input("claude-haiku-5-5", note, f.s, f.n);
        const auto j = json::parse(model::distill_body(in));
        const auto ask = json::parse(j["messages"][0]["content"].get<std::string>());
        check("distiller: one comment, its story and the known subjects, and no tools",
              !j.contains("tools") && ask["comment"] == note.text && ask["story"]["headline"] == f.s.headline &&
              ask["known_subjects"] == json::array({"card fees"}) &&
              ask.size() == 4);
        check("R8.2: no position, weight or other comment goes along with a comment",
              [&] {
                  Notes known;
                  known.put(1, Note{Note::Kind::Comment, 7, 1, "XQZtext", true, "XQZmeaning", "",
                                    {{"card fees", Axis::View, 2, "XQZposition"}}});
                  const auto sent = model::distill_body(model::distill_input("claude-haiku-5-5", note, f.s, known));
                  return sent.find("XQZ") == std::string::npos && sent.find("known_subjects") != std::string::npos;
              }());
        const auto weigh = [](const char* subject, const char* kind, int step, const char* position) {
            return json{{"subject", subject}, {"kind", kind}, {"step", step}, {"position", position}};
        };
        const auto answer = [&](std::vector<json> w, const char* wording) {
            return model::read_distilled(json{{"meaning", " Supports it. "}, {"weights", w}, {"wording", wording}}.dump(), in);
        };
        const auto good = answer({weigh("Card Fees", "view", 2, "Card fees should be capped"),
                                  weigh("banks", "interest", -1, "stray")}, "hammered");
        check("distiller: a sound answer, with the spelling already known",
              good && good->meaning == "Supports it." && good->refused == 0 && good->tone == "hammered" &&
              good->evidence == std::vector<model::Evidence>{{"card fees", Axis::View, 2, "Card fees should be capped"},
                                                             {"banks", Axis::Interest, -1, ""}});
        const auto odd = answer({weigh("a", "view", 1, ""), weigh("b", "interest", 5, ""), weigh("", "interest", 1, ""),
                                 weigh("c", "mood", 1, ""), weigh("d", "interest", 0, "")}, "my own opinion");
        check("distiller: whatever breaks a rule is left out",
              odd && odd->evidence.empty() && odd->tone.empty() && odd->refused == 6);
        check("distiller: nothing learned is a good answer", answer({}, "") && answer({}, "")->evidence.empty());
        check("distiller: an answer in no form is an error in words",
              !model::read_distilled("hello", in) && !model::read_distilled("{}", in));

        // The file.
        std::string tmpl = (fs::temp_directory_path() / "scoops-selftest-XXXXXX").string();
        if (!::mkdtemp(tmpl.data())) return 1;
        const fs::path dir = tmpl, file = dir / "scoops.db";
        const auto raw = [&](const std::string& sql) {
            sqlite3* db = nullptr;
            sqlite3_open(file.c_str(), &db);
            const bool ok = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK;
            sqlite3_close(db);
            return ok;
        };
        const auto on_disk = [&](const std::string& words) {
            for (const auto& e : fs::directory_iterator(dir)) {
                std::ifstream f2(e.path(), std::ios::binary);
                const std::string all((std::istreambuf_iterator<char>(f2)), {});
                if (all.find(words) != std::string::npos) return true;
            }
            return false;
        };
        const auto sample = model::sample_batch(1'800'000'000);
        {
            auto st = model::Store::open(file);
            check("store: a batch to carry over goes in", st && (*st)->add_batch(sample).has_value());
        }
        check("store: made into a file of the last version",
              raw("DROP TABLE evidence; DROP TABLE notes; DROP TABLE gauge; DROP TABLE colors; DROP TABLE details; PRAGMA user_version = 1"));
        {
            auto st = model::Store::open(file);
            const auto last = st ? (*st)->last_batch() : std::unexpected(st.error());
            check("store: an older file is brought up to date and keeps its news",
                  last && *last && (**last).scoops.size() == 15 && (*st)->notes() && (*st)->notes()->empty());
            if (!last || !*last) return 1;
            auto& store = **st;
            const auto s = (**last).scoops.front();
            check("store: one scoop by its number",
                  store.scoop(s.id) && *store.scoop(s.id) == s && store.scoop(99999) && !*store.scoop(99999));

            Notes n(&store);
            model::NoteJournal jr(n);
            n.set_door([&] { return jr.open(); });
            const model::Pass1Input bare{"claude-haiku-5-5", "2026-12-28", {}};
            const auto quiet = model::pass1_body(bare);
            const auto now_body = [&] {
                return model::pass1_body({"claude-haiku-5-5", "2026-12-28", model::tone_notes(n, store)});
            };
            // Marker words in every place Scott's side has.
            const auto id = nt::comment(jr, n, s, "XQZcomment about this", 9);
            nt::arrived(jr, n, id, "XQZmeaning", "XQZtone",
                        {{"XQZsubject", Axis::View, 2, "XQZposition"}, {"XQZlike", Axis::Interest, 1, ""}});
            nt::thumb(jr, n, s, true, 9);
            nt::hide(jr, n, s, 9);
            nt::set_weight(jr, n, model::weights(n).front(), 5, 9);
            check("A1: weights, thumbs and views stored change nothing in the news request", now_body() == quiet);
            check("A2: no word from Scott's side is in the news request", now_body().find("XQZ") == std::string::npos);
            const auto word = s.headline.substr(0, s.headline.find(' '));
            const auto two = nt::comment(jr, n, s, "XQZ " + word + " is loaded", 9);
            nt::arrived(jr, n, two, "XQZmeaning", word, {});
            const auto with = json::parse(now_body());
            auto same = with;
            same["messages"] = json::parse(quiet)["messages"];
            check("A2: wording to avoid goes in as the fixed sentence and nothing else",
                  same == json::parse(quiet) && with["messages"][0]["content"] ==
                      "Today is 2026-12-28. Write today's digest.\nAvoid wording like \"" + word + "\".");

            Notes again(&store);
            check("store: every note comes back as it was", again.load().empty() && again.all() == n.all());
            check("RULES 16: a comment is in the file while it is kept", on_disk("XQZcomment"));
            nt::erase(jr, n, id);
            check("store: an erased comment is gone from the disk, and its evidence",
                  !on_disk("XQZcomment") && !on_disk("XQZposition") && !store.notes()->contains(id));
            jr.undo();
            check("store: undone, it is all back", store.notes() && *store.notes() == n.all() && n.get(id));

            raw("DROP TABLE evidence; DROP TABLE notes");
            const auto held = n.all();
            nt::erase(jr, n, two);
            check("store: a write that fails changes nothing and says so",
                  n.all() == held && !n.take_trouble().empty() && n.take_trouble().empty());
        }
        fs::remove_all(dir);
    }

    // -- The gauge ---------------------------------------------------------------
    {
        std::cout << "\n-- gauge --\n";
        namespace fs = std::filesystem;
        namespace nt = model::notes;
        using model::Axis;
        using model::Note;
        using model::Notes;
        using model::Read;
        using nlohmann::json;
        auto stories = model::sample_batch(1'800'000'000).scoops;
        stories.resize(3);
        for (std::size_t i = 0; i < stories.size(); ++i) stories[i].id = 11 + static_cast<int>(i);

        Notes n;
        model::NoteJournal j(n);
        n.set_door([&] { return j.open(); });
        check("A6: with no views there is no mark, so nothing is sent",
              model::views(n).empty() && model::views_mark(model::views(n)).empty());
        nt::thumb(j, n, stories[0], true, 1);
        nt::hide(j, n, stories[1], 1);
        check("A8: a thumb and Not interested make no view", model::views_mark(model::views(n)).empty());
        {
            const Notes::Arriving g(n);
            n.put(n.fresh_id(), Note{Note::Kind::Comment, 11, 1, "XQZcomment", true, "XQZmeaning", "XQZtone",
                                     {{"card fees", Axis::View, 2, "Card fees should be capped"},
                                      {"XQZliked", Axis::Interest, 2, ""}}, std::nullopt});
        }
        const auto held = model::views(n);
        const auto mark = model::views_mark(held);
        check("gauge: the views are subject, position and weight",
              held == std::vector<model::ViewWeight>{{"card fees", "Card fees should be capped", 2}} && !mark.empty());
        nt::thumb(j, n, stories[1], true, 1);
        check("A8: a thumb does not make the gauge read again", model::views_mark(model::views(n)) == mark);

        const model::Pass2Input in{"claude-haiku-5-5", stories, held};
        const auto body = model::pass2_body(in);
        const auto req = json::parse(body);
        const auto ask = json::parse(req["messages"][0]["content"].get<std::string>());
        check("pass 2: stories and views, no tools, and nothing else of Scott's",
              !req.contains("tools") && ask.size() == 2 && ask["stories"].size() == 3 && ask["views"].size() == 1 &&
              ask["views"][0]["weight"] == 2 && body.find("XQZ") == std::string::npos);
        const auto& item = req["output_config"]["format"]["schema"]["properties"]["reads"]["items"];
        check("pass 2: the answer has room for an id, a score and a reason only",
              item["properties"].size() == 3 && item["additionalProperties"] == false && item["required"].size() == 3 &&
              item["properties"]["score"]["anyOf"].size() == 2 &&
              item["properties"]["score"]["anyOf"][1]["type"] == "null", item["properties"]["score"].dump());

        const auto before = stories;
        const auto got = model::read_pass2(R"({"scoops":[{"id":11,"headline":"Changed"}],"reads":[
            {"id":11,"score":-1,"reason":" You are for a cap on\n card fees. ","headline":"Changed","sentences":["x"]},
            {"id":12,"score":null,"reason":"Perhaps you would like it."},
            {"id":99,"score":2,"reason":"Not a story here."},
            {"id":13,"score":7,"reason":"Too far."}]})", in);
        check("A3: extra fields are ignored, and the stories stay word for word",
              got && got->size() == 3 && in.scoops == before);
        check("pass 2: a sound read is kept, on one line",
              got && (*got)[0] == Read{11, -1, "You are for a cap on card fees."});
        check("RULES 9: no score, a score out of range or a missing story is no read",
              got && (*got)[1] == Read{12, std::nullopt, ""} && (*got)[2] == Read{13, std::nullopt, ""});
        const auto bare = model::read_pass2(R"({"reads":[{"id":11,"score":1,"reason":" "}]})", in);
        check("R3.3: a score with no reason is no read", bare && !(*bare)[0].score);
        check("pass 2: an answer in no form is an error in words",
              !model::read_pass2("hello", in) && !model::read_pass2("{}", in));
        check("opposing: only the Opposes side", model::opposes(-1) && model::opposes(-2) && !model::opposes(0) &&
              !model::opposes(1) && !model::opposes(std::nullopt));

        // Corrections.
        const auto weight = [&] {
            for (const auto& v : model::views(n)) if (v.subject == "card fees") return v.weight;
            return 99;
        };
        const Read wrong{11, -1, "You are for a cap, and this Card Fees vote goes against it."};
        const auto start = n.all();
        const auto id = nt::correct(j, n, stories[0], 1, wrong, 5);
        check("correct: moves the one view the read named, and needs no request",
              id && n.get(id)->read && n.get(id)->gauge == 1 && n.get(id)->text == "Gauge set to Agrees" && weight() == 0);
        const auto next = nt::correct(j, n, stories[0], 2, std::nullopt, 6);
        check("correct: a second one takes the place of the first",
              next && next != id && !n.get(id) && nt::correction_of(n, 11) == next && weight() == 2);
        check("correct: without a read to go by, it waits for the distiller",
              !n.get(next)->read && n.get(next)->evidence.empty());
        check("correct: the same again is no step", nt::correct(j, n, stories[0], 2, std::nullopt, 7) == 0);
        j.undo();
        const bool first_back = nt::correction_of(n, 11) == id && weight() == 0;
        j.undo();
        check("A7: corrections undone one by one, exactly", first_back && n.all() == start && n.strays() == 0);
        const auto even = nt::correct(j, n, stories[1], 0, std::nullopt, 8);
        check("correct: Neutral with nothing to go by teaches nothing and asks nothing",
              n.get(even)->read && n.get(even)->evidence.empty());
        const Read vague{11, 1, "This fits."};
        const auto asked = nt::correct(j, n, stories[0], -1, vague, 9);
        check("correct: a read that names no view is left to the distiller", !n.get(asked)->read && weight() == 2);

        // The file.
        std::string tmpl = (fs::temp_directory_path() / "scoops-selftest-XXXXXX").string();
        if (!::mkdtemp(tmpl.data())) return 1;
        const fs::path dir = tmpl, file = dir / "scoops.db";
        const auto raw = [&](const std::string& sql) {
            sqlite3* db = nullptr;
            sqlite3_open(file.c_str(), &db);
            const bool ok = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK;
            sqlite3_close(db);
            return ok;
        };
        std::int64_t scoop = 0;
        std::map<Notes::Id, Note> kept;
        {
            auto st = model::Store::open(file);
            if (!st || !(*st)->add_batch(model::sample_batch(1'800'000'000))) return 1;
            scoop = (**(*st)->last_batch()).scoops.front().id;
            Notes m(st->get());
            const Notes::Arriving g(m);
            m.put(m.fresh_id(), Note{Note::Kind::Comment, scoop, 1, "Good.", true, "Likes it.", "",
                                     {{"card fees", Axis::View, 2, "Card fees should be capped"}}, std::nullopt});
            kept = m.all();
        }
        check("store: made into a file of s004",
              raw("DROP TABLE colors; DROP TABLE details; DROP TABLE gauge; ALTER TABLE notes DROP COLUMN gauge; PRAGMA user_version = 2"));
        {
            auto st = model::Store::open(file);
            check("store: a file of s004 is brought up to date and keeps its notes",
                  st && (*st)->notes() && *(*st)->notes() == kept);
            if (!st) return 1;
            auto& store = **st;
            const std::vector<Read> reads{{scoop, -2, "XQZreason"}, {scoop + 1, std::nullopt, ""}};
            const bool put = store.put_reads(reads, "m1").empty();
            const auto back = store.reads("m1");
            check("store: reads come back as they were", put && back && back->size() == 2 && back->at(scoop) == reads[0] &&
                                                             back->at(scoop + 1) == reads[1]);
            check("store: reads made against other views do not count", store.reads("m2") && store.reads("m2")->empty());
            store.put_reads({}, "");
            bool gone = true;
            for (const auto& e : fs::directory_iterator(dir)) {
                std::ifstream f(e.path(), std::ios::binary);
                const std::string all((std::istreambuf_iterator<char>(f)), {});
                if (all.find("XQZreason") != std::string::npos) gone = false;
            }
            check("store: dropped reads leave no reason on the disk", gone);
            Notes m(&store);
            model::NoteJournal jr(m);
            m.load();
            auto s = **store.scoop(scoop);
            nt::correct(jr, m, s, -2, std::nullopt, 3);
            Notes again(&store);
            check("store: a correction comes back with its stop",
                  again.load().empty() && again.all() == m.all() && nt::correction_of(again, scoop));
        }
        fs::remove_all(dir);
    }

    // -- Tell me more, and page colors --------------------------------------------
    {
        std::cout << "\n-- tell me more --\n";
        namespace fs = std::filesystem;
        namespace tn = model::tint;
        using nlohmann::json;
        const std::int64_t now = 1'800'000'000;
        auto s = model::sample_batch(now).scoops.front();
        // By structure, as for pass 1: a field added here stops this compiling.
        const model::MoreInput in{"claude-haiku-5-5", "2026-12-28", s, {}};
        const auto& [only_model, only_today, only_scoop, only_wording] = in;
        static_assert(std::is_same_v<decltype(in.avoid), std::vector<model::AvoidWording>>);
        const auto body = model::more_body(in);
        const auto j = json::parse(body);
        check("A2: Tell me more is told the story, the date and wording to avoid, and that is all it can be",
              only_model == in.model && only_today == in.today && only_scoop == s && only_wording.empty() &&
              j["messages"].size() == 1 && j["tools"][0]["max_uses"] == model::kSearchesForMore &&
              j["tools"][0]["allowed_callers"] == json::array({"direct"}));
        const auto word = s.headline.substr(0, s.headline.find(' '));
        const auto with = model::more_body({in.model, in.today, s, {*model::AvoidWording::from(word, s)}});
        check("more: wording to avoid goes in as the fixed sentence",
              json::parse(with)["messages"][0]["content"].get<std::string>() ==
                  j["messages"][0]["content"].get<std::string>() + "\nAvoid wording like \"" + word + "\".");

        model::SourceBook book;
        book.add({"https://www.example.com/wall", "The wall", "3 hours ago"}, now);
        const auto read = [&](json paragraphs, json disputes, json sources) {
            return model::read_more(json{{"paragraphs", paragraphs}, {"disputes", disputes}, {"sources", sources}}.dump(), book);
        };
        const auto two = json::array({"One.", "Two."});
        const auto link = json::array({"https://example.com/made-up", "http://example.com/wall#x"});
        const auto got = read(two, json::array({{{"paragraph", 2}, {"who_says", "A says one thing."}}}), link);
        check("more: a sound account, with only the links the search returned",
              got && got->paragraphs.size() == 2 && got->disputes == std::vector<model::Dispute>{{1, "A says one thing."}} &&
              got->sources == std::vector<model::Source>{{"The wall", "https://www.example.com/wall", now - 10800, false}});
        check("more: no real link, nothing in it, or a stray dispute is an error in words",
              !read(two, json::array(), json::array({"https://example.com/made-up"})) &&
              !read(json::array(), json::array(), link) && !read(json::array({" "}), json::array(), link) &&
              !read(two, json::array({{{"paragraph", 3}, {"who_says", "x"}}}), link) && !model::read_more("hello", book));

        std::string tmpl = (fs::temp_directory_path() / "scoops-selftest-XXXXXX").string();
        if (!::mkdtemp(tmpl.data()) || !got) return 1;
        const fs::path dir = tmpl, file = dir / "scoops.db";
        const auto raw = [&](const std::string& sql) {
            sqlite3* db = nullptr;
            sqlite3_open(file.c_str(), &db);
            const bool ok = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK;
            sqlite3_close(db);
            return ok;
        };
        {
            auto st = model::Store::open(file);
            if (!st || !(*st)->add_batch(model::sample_batch(now))) return 1;
        }
        check("store: made into a file of s005", raw("DROP TABLE colors; DROP TABLE details; PRAGMA user_version = 3"));
        {
            auto st = model::Store::open(file);
            if (!st) return 1;
            auto& store = **st;
            const auto last = store.last_batch();
            check("store: a file of s005 is brought up to date and keeps its news",
                  last && *last && (**last).scoops.size() == 15);
            auto d = *got;
            d.scoop = (**last).scoops.front().id;
            d.time = now;
            d.model = "claude-haiku-5-5";
            check("store: no longer account yet, and that is not an error", store.detail(d.scoop) && !*store.detail(d.scoop));
            const bool put = store.add_detail(d).empty();
            const auto back = store.detail(d.scoop);
            check("store: a longer account comes back as it was", put && back && *back && **back == d);
            check("store: a longer account is final",
                  !store.add_detail(d).empty() && !raw("UPDATE details SET paragraphs = '[]'"));

            model::Notes n(&store);
            model::NoteJournal jr(n);
            model::notes::color(jr, n, "importance", "sky", 1);
            model::notes::color(jr, n, "learned", "#336699", 2);
            check("colors: kept by page, and not counted as learning",
                  model::page_colors(n) == std::map<std::string, std::string>{{"importance", "sky"}, {"learned", "#336699"}} &&
                  !model::anything_learned(n) && model::weights(n).empty());
            model::Notes again(&store);
            check("A14: colors come back after closing", again.load().empty() && again.all() == n.all());
            model::notes::starting_colors(jr, n);
            const bool none = model::page_colors(n).empty();
            jr.undo();
            check("colors: the starting colors in one step, and back", none && n.all() == again.all());
            check("colors: the same color again is no step", !model::notes::color(jr, n, "learned", "#336699", 50));
        }
        fs::remove_all(dir);

        check("tint: only #rrggbb is read", tn::parse("#1a2B3c") && !tn::parse("1a2b3c") && !tn::parse("#12345") &&
              !tn::parse("#12345g") && !tn::parse("red") && tn::hex(*tn::parse("#1a2B3c")) == "#1a2b3c");
        bool readable = true;
        std::string worst;
        for (int r = 0; r <= 255; r += 51)
            for (int g = 0; g <= 255; g += 51)
                for (int b = 0; b <= 255; b += 51) {
                    const auto c = tn::readable({r / 255.0, g / 255.0, b / 255.0});
                    if (tn::white_contrast(c) < 4.5 || tn::white_contrast(tn::brightest(c)) < 4.5) {
                        readable = false;
                        worst = tn::hex(c);
                    }
                }
        check("R9.4: white text reads at 4.5 to 1 on any color of your own", readable, worst);
        check("tint: a color that already reads well is left alone",
              tn::hex(tn::readable(*tn::parse("#203050"))) == "#203050");
        const auto css = tn::own_css({{"importance", "#ffff00"}, {"interests", "sky"}, {"learned", "nonsense"}});
        bool clean = css.find("window.look.tint-own-importance {") != std::string::npos &&
                     css.find("interests") == std::string::npos && css.find("learned") == std::string::npos;
        for (const char* mark : {".gauge", ".disputed", ".source"})
            if (css.find(mark) != std::string::npos) clean = false;
        check("RULES 20: a color of your own touches the page and its button, and no mark", clean);
    }

    // -- Settings ---------------------------------------------------------------
    {
        std::cout << "\n-- settings --\n";
        namespace fs = std::filesystem;
        std::string tmpl = (fs::temp_directory_path() / "scoops-selftest-XXXXXX").string();
        if (!::mkdtemp(tmpl.data())) return 1;
        const fs::path dir = tmpl, file = dir / "new" / "settings.json";
        check("settings: none yet gives the defaults, and no fetching by itself",
              model::load_settings(file) == model::Settings{} && !model::Settings{}.auto_fetch);
        const model::Settings mine{"claude-opus-5-6", "claude-sonnet-5-6", "claude-opus-5-6", true};
        check("settings: come back as saved", model::save_settings(file, mine).empty() && model::load_settings(file) == mine);
        std::ofstream(file) << R"({"news_model":"gpt","auto_fetch":"yes"})";
        check("settings: nonsense gives the defaults", model::load_settings(file) == model::Settings{});
        fs::remove_all(dir);

        const std::int64_t now = 1'800'000'000, h = 3600;
        const model::Settings on{"claude-opus-5-6", "claude-haiku-5-5", "claude-haiku-5-5", true};
        check("due: only when turned on, after a first batch, and four hours on",
              model::fetch_due(on, now, now - 4 * h, 0) && !model::fetch_due(on, now, now - 3 * h, 0) &&
              !model::fetch_due(on, now, 0, 0) && !model::fetch_due({}, now, now - 9 * h, 0));
        check("due: a failed try waits its four hours too", !model::fetch_due(on, now, now - 9 * h, now - h));
    }

    std::cout << "-----------------------------------------------\n";
    std::cout << g_pass << " pass / " << g_fail << " fail\n";
    return g_fail == 0 ? 0 : 1;
}
