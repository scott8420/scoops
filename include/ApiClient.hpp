#pragma once
#include "model/Reply.hpp"

#include <gio/gio.h>

#include <functional>
#include <string>
#include <string_view>

// ApiClient -- one POST to the Claude Messages API, read as it streams in.
// From Mage's Planner, moved off the window's thread: every call here blocks,
// and belongs to the thread that made the ApiClient (the Fetcher's worker).
//
// SCOOPS_API_URL points it at a local fake for tests. Only an address on this
// machine is accepted, so the key cannot be sent anywhere else that way.
namespace scoops {

class ApiClient {
public:
    ApiClient();
    ~ApiClient();
    ApiClient(const ApiClient&) = delete;
    ApiClient& operator=(const ApiClient&) = delete;

    struct Result {
        int         status = 0;          // 0 = no answer at all
        std::string error_body;          // for any status but 200
        bool        cancelled = false;
        bool        broken = false;      // 200, then the connection dropped
    };
    Result post(const std::string& body, const std::string& key, bool fallbacks, GCancellable* cancel,
                const std::function<void(std::string_view)>& on_bytes);

private:
    void* m_session;                     // SoupSession*
};

// One whole answer: posted, streamed, put together. `trouble` is empty when the
// answer finished (or paused); the reply and what it cost are there either way.
struct Answer {
    model::Reply reply;
    std::string  trouble;
};
Answer ask(ApiClient& api, const std::string& body, const std::string& key, const std::string& model_id,
           GCancellable* cancel, const std::function<void(int searches)>& on_search = {});

}  // namespace scoops
