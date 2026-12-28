#include "ApiClient.hpp"
#include "Log.hpp"

#include <libsoup/soup.h>

#include <array>
#include <cstdlib>
#include <memory>

namespace scoops {

namespace {
struct Unref { void operator()(gpointer p) const { g_object_unref(p); } };
template <class T> using Ref = std::unique_ptr<T, Unref>;

constexpr const char* kUrl = "https://api.anthropic.com/v1/messages";

std::string endpoint() {
    const char* env = std::getenv("SCOOPS_API_URL");
    if (!env || !*env) return kUrl;
    GUri* uri = g_uri_parse(env, G_URI_FLAGS_NONE, nullptr);
    const std::string host = uri && g_uri_get_host(uri) ? g_uri_get_host(uri) : "";
    if (uri) g_uri_unref(uri);
    if (host == "127.0.0.1" || host == "localhost" || host == "::1") return env;
    if (auto lg = log::get(log::Area::Net)) lg->warn("SCOOPS_API_URL ignored: not on this machine");
    return kUrl;
}
}  // namespace

ApiClient::ApiClient() : m_session(soup_session_new()) {
    auto* s = static_cast<SoupSession*>(m_session);
    soup_session_set_timeout(s, 180);    // seconds of silence; the API pings about every 30
    soup_session_set_user_agent(s, "Scoops");
}

ApiClient::~ApiClient() { g_object_unref(m_session); }

ApiClient::Result ApiClient::post(const std::string& body, const std::string& key, bool fallbacks,
                                  GCancellable* cancel,
                                  const std::function<void(std::string_view)>& on_bytes) {
    Result out;
    Ref<SoupMessage> msg(soup_message_new("POST", endpoint().c_str()));
    if (!msg) return out;
    soup_message_add_flags(msg.get(), SOUP_MESSAGE_NO_REDIRECT);   // the key goes to one place only
    auto* h = soup_message_get_request_headers(msg.get());
    soup_message_headers_append(h, "x-api-key", key.c_str());
    soup_message_headers_append(h, "anthropic-version", "2026-10-21");
    if (fallbacks) soup_message_headers_append(h, "anthropic-beta", "server-side-fallback-2026-07-01");
    GBytes* bytes = g_bytes_new(body.data(), body.size());
    soup_message_set_request_body_from_bytes(msg.get(), "application/json", bytes);
    g_bytes_unref(bytes);

    // RULES 16: sizes and statuses only, never headers or bodies.
    auto lg = log::get(log::Area::Net);
    if (lg) lg->info("request: {} bytes", body.size());

    GError* err = nullptr;
    Ref<GInputStream> in(soup_session_send(static_cast<SoupSession*>(m_session), msg.get(), cancel, &err));
    if (in) out.status = static_cast<int>(soup_message_get_status(msg.get()));

    std::size_t total = 0;
    std::array<char, 16384> buf;
    while (!err) {
        const auto n = g_input_stream_read(in.get(), buf.data(), buf.size(), cancel, &err);
        if (n <= 0) break;
        total += static_cast<std::size_t>(n);
        const std::string_view piece(buf.data(), static_cast<std::size_t>(n));
        if (out.status == 200) on_bytes(piece);
        else if (out.error_body.size() < 65536) out.error_body += piece;
    }
    if (err) {
        out.cancelled = g_error_matches(err, G_IO_ERROR, G_IO_ERROR_CANCELLED);
        out.broken = !out.cancelled && out.status == 200;
        if (lg && !out.cancelled) lg->warn("network: {}", err->message);
        g_error_free(err);
    }
    if (lg) lg->info("answer: HTTP {}, {} bytes", out.status, total);
    return out;
}

Answer ask(ApiClient& api, const std::string& body, const std::string& key, const std::string& model_id,
           GCancellable* cancel, const std::function<void(int)>& on_search) {
    const auto* info = model::find_model(model_id);
    model::ReplyStream stream;
    int seen = 0;
    const auto http = api.post(body, key, info && info->fallbacks, cancel, [&](std::string_view bytes) {
        stream.feed(bytes);
        if (on_search && stream.searches_so_far() != seen) on_search(seen = stream.searches_so_far());
    });
    Answer a{stream.reply(), ""};
    const auto& r = a.reply;
    if (auto lg = log::get(log::Area::Net))
        lg->info("{}: {}, {} tokens in, {} out, {} searches ({} failed), {} pages", model_id,
                 r.stop_reason.empty() ? "no stop reason" : r.stop_reason,
                 r.usage.input + r.usage.cache_read + r.usage.cache_write, r.usage.output, r.usage.searches,
                 r.failed_searches, r.hits.size());
    if (http.cancelled)              a.trouble = "It was stopped.";
    else if (http.status != 200)     a.trouble = model::http_error_words(http.status, http.error_body);
    else if (!stream.error().empty()) a.trouble = stream.error();
    else if (http.broken || !stream.complete())
        a.trouble = "The connection dropped before the answer was finished. Try again.";
    else a.trouble = model::stop_words(r.stop_reason);
    return a;
}

}  // namespace scoops
