#pragma once
// model/Reply.hpp -- putting a streamed answer from the Messages API together,
// and wording its failures. No network here: bytes go in, a Reply comes out.
#include "model/Sources.hpp"
#include "model/Usage.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace scoops::model {

struct Reply {
    std::string      model;          // the one that answered, which may not be the one asked
    std::string      stop_reason;
    std::string      text;           // the last text block: with searches, earlier ones are chatter
    std::string      content_json;   // every block, unchanged, to send back after a pause
    std::vector<Hit> hits;           // what the web search returned
    int              failed_searches = 0;
    Usage            usage;          // with its estimated cost
};

// Server-sent events, in whatever pieces the network hands over.
class ReplyStream {
public:
    ReplyStream();
    ~ReplyStream();
    void  feed(std::string_view bytes);
    bool  complete() const;          // message_stop was seen
    // An error the stream itself carried, in plain words; empty = none.
    const std::string& error() const;
    Reply reply() const;             // what there is so far
    int   searches_so_far() const;   // cheap: asked after every piece
private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

// Why there is no answer, as one or two plain sentences.
std::string http_error_words(int status, const std::string& body);   // 0 = no answer at all
std::string stop_words(const std::string& stop_reason);              // empty for end_turn, pause_turn

}  // namespace scoops::model
