#include "model/Reply.hpp"

#include <json.hpp>

#include <map>

namespace scoops::model {

using nlohmann::json;

namespace {
std::string str(const json& j, const char* key) {
    if (!j.is_object()) return "";
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : "";
}
std::int64_t num(const json& j, const char* key) {
    if (!j.is_object()) return 0;
    const auto it = j.find(key);
    return it != j.end() && it->is_number_integer() ? it->get<std::int64_t>() : 0;
}
void append(json& block, const char* key, const std::string& more) {
    block[key] = str(block, key) + more;
}
std::string error_words(const std::string& type, const std::string& message) {
    if (type == "overloaded_error") return "Claude is overloaded right now. Try again in a minute.";
    if (type == "rate_limit_error") return "Too many requests for now. Try again in a minute.";
    return "The Claude API stopped part way." + (message.empty() ? "" : " It said: " + message);
}
}  // namespace

struct ReplyStream::Impl {
    std::string buffer;                          // bytes after the last whole line
    std::string data;                            // the event being read
    json message = json::object();
    std::map<std::int64_t, json> blocks;         // by index, in order
    std::map<std::int64_t, std::string> inputs;  // a tool's input arrives as pieces of JSON text
    bool stopped = false;
    int  searches = 0;
    std::string error;

    void line(std::string_view l) {
        if (l.ends_with('\r')) l.remove_suffix(1);
        if (l.empty()) {
            if (!data.empty()) event();
            data.clear();
        } else if (l.starts_with("data:")) {
            l.remove_prefix(5);
            if (l.starts_with(' ')) l.remove_prefix(1);
            if (!data.empty()) data += '\n';
            data += l;
        }                                        // event: repeats data's type; the rest is not for us
    }

    void event() {
        const auto e = json::parse(data, nullptr, false);
        if (!e.is_object()) { error = "The answer from the Claude API was not readable."; return; }
        const auto type = str(e, "type");
        const auto i = num(e, "index");
        if (type == "message_start" && e.contains("message") && e["message"].is_object()) {
            message = e["message"];
        } else if (type == "content_block_start" && e.contains("content_block")) {
            blocks[i] = e["content_block"];
            if (str(blocks[i], "type") == "server_tool_use" && str(blocks[i], "name") == "web_search") ++searches;
        } else if (type == "content_block_delta" && e.contains("delta") && blocks.contains(i)) {
            const auto& d = e["delta"];
            auto& b = blocks[i];
            const auto kind = str(d, "type");
            if (kind == "text_delta")            append(b, "text", str(d, "text"));
            else if (kind == "thinking_delta")   append(b, "thinking", str(d, "thinking"));
            else if (kind == "signature_delta")  append(b, "signature", str(d, "signature"));
            else if (kind == "input_json_delta") inputs[i] += str(d, "partial_json");
            else if (kind == "citations_delta" && d.contains("citation")) {
                if (!b.contains("citations") || !b["citations"].is_array()) b["citations"] = json::array();
                b["citations"].push_back(d["citation"]);
            }
        } else if (type == "content_block_stop" && blocks.contains(i) && !inputs[i].empty()) {
            auto input = json::parse(inputs[i], nullptr, false);
            if (!input.is_discarded()) blocks[i]["input"] = std::move(input);
        } else if (type == "message_delta") {
            if (e.contains("delta") && e["delta"].is_object()) message.update(e["delta"]);
            if (e.contains("usage") && e["usage"].is_object()) {
                auto& u = message["usage"];
                if (!u.is_object()) u = json::object();
                for (const auto& [k, v] : e["usage"].items())
                    if (!v.is_null()) u[k] = v;  // running totals, so the newest wins
            }
        } else if (type == "message_stop") {
            stopped = true;
        } else if (type == "error") {
            const auto err = e.value("error", json::object());
            error = error_words(str(err, "type"), str(err, "message"));
        }                                        // ping, and kinds not invented yet
    }
};

ReplyStream::ReplyStream() : m(std::make_unique<Impl>()) {}
ReplyStream::~ReplyStream() = default;

void ReplyStream::feed(std::string_view bytes) {
    m->buffer += bytes;
    std::size_t from = 0;
    for (std::size_t nl; (nl = m->buffer.find('\n', from)) != std::string::npos; from = nl + 1)
        m->line(std::string_view(m->buffer).substr(from, nl - from));
    m->buffer.erase(0, from);
}

int ReplyStream::searches_so_far() const { return m->searches; }
bool ReplyStream::complete() const { return m->stopped; }
const std::string& ReplyStream::error() const { return m->error; }

Reply ReplyStream::reply() const {
    Reply r;
    r.model = str(m->message, "model");
    r.stop_reason = str(m->message, "stop_reason");
    auto content = json::array();
    for (const auto& [i, b] : m->blocks) {
        content.push_back(b);
        const auto type = str(b, "type");
        if (type == "text") {
            r.text = str(b, "text");
        } else if (type == "web_search_tool_result" && b.contains("content")) {
            if (!b["content"].is_array()) { ++r.failed_searches; continue; }
            for (const auto& h : b["content"])
                if (str(h, "type") == "web_search_result")
                    r.hits.push_back({str(h, "url"), str(h, "title"), str(h, "page_age")});
        }
    }
    r.content_json = content.dump(-1, ' ', false, json::error_handler_t::replace);
    const auto u = m->message.value("usage", json::object());
    r.usage.input       = num(u, "input_tokens");
    r.usage.cache_write = num(u, "cache_creation_input_tokens");
    r.usage.cache_read  = num(u, "cache_read_input_tokens");
    r.usage.output      = num(u, "output_tokens");
    if (u.is_object() && u.contains("server_tool_use"))
        r.usage.searches = num(u["server_tool_use"], "web_search_requests");
    if (r.usage != Usage{}) r.usage.dollars = estimate(r.model, r.usage);
    return r;
}

std::string http_error_words(int status, const std::string& body) {
    const auto j = json::parse(body, nullptr, false);
    const std::string msg = j.is_object() && j.contains("error") ? str(j["error"], "message") : "";
    std::string out;
    switch (status) {
        case 0:   return "Scoops could not reach the Claude API. Check the internet connection.";
        case 401: return "The API key was not accepted. Check it under Claude and cost in the menu.";
        case 403: out = "This API key may not use that model."; break;
        case 429: out = "Too many requests, or out of credit for now. Try again in a minute."; break;
        case 529: return "Claude is overloaded right now. Try again in a minute.";
        default:  out = "The Claude API said no (" + std::to_string(status) + ")."; break;
    }
    return msg.empty() ? out : out + " It said: " + msg;
}

std::string stop_words(const std::string& stop) {
    if (stop == "end_turn" || stop == "pause_turn") return "";
    if (stop == "refusal")    return "Claude declined to write this batch. Try again later.";
    if (stop == "max_tokens") return "The answer ran too long and was cut off.";
    if (stop == "schema_enforcement_failed")
        return "The answer came back in the wrong shape. Refresh usually fixes it.";
    return "Claude stopped before finishing (" + (stop.empty() ? std::string("no reason given") : stop) + ").";
}

}  // namespace scoops::model
