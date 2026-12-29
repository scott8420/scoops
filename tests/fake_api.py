#!/usr/bin/env python3
"""A stand-in for the Claude Messages API, for trying Scoops without paying.

    tests/fake_api.py [port]
    SCOOPS_API_URL=http://127.0.0.1:8765/ok ./build/scoops

The path picks what happens: /ok (a pause, then news, one story with a made-up
link), /slow, /unread (news works, comments and the gauge do not), /401, /429, /drop, /refusal, /nolinks, /moved. Any key will do.
Every request is checked for the fields the real API would insist on. All the
stories are invented.
"""
import json, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HITS = [
    {"type": "web_search_result", "url": "https://www.example.com/wall?utm_source=x", "title": "Council backs flood wall",
     "encrypted_content": "abc", "page_age": "3 hours ago"},
    {"type": "web_search_result", "url": "https://example.org/rates", "title": "Rate decision",
     "encrypted_content": "def", "page_age": "December 28, 2026"},
    {"type": "web_search_result", "url": "https://example.net/trains", "title": "Trains collide",
     "encrypted_content": "ghi", "page_age": None},
]


def story(headline, sentences, sources, disputes=()):
    return {"headline": headline, "sentences": sentences, "disputes": list(disputes), "broad": ["world affairs"],
            "finer": [headline.split()[0] + " " + headline.split()[1]], "sources": sources}


NEWS = [
    story("Port Alder approves a flood wall", ["The council voted 11 to 4 to build it.", "The city says it protects 60,000 homes."],
          ["https://example.com/wall"], [{"sentence": 2, "who_says": "The city says 60,000. Residents say 41,000."}]),
    story("Merrow holds its rate at 3.5 percent", ["The bank left its rate alone.", "It meets again on February 9."],
          ["https://example.org/rates#top"]),
    story("A story with an invented link", ["This one must not be shown.", "Its link was never searched."],
          ["https://example.com/made-up"]),
    story("Two trains collide at Kestrel Junction", ["They met at low speed.", "Fourteen workers were hurt."],
          ["https://example.net/trains", "https://example.com/also-made-up"]),
]


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def plain(self, status, body, headers=()):
        data = json.dumps(body).encode()
        self.send_response(status)
        for k, v in headers:
            self.send_header(k, v)
        self.send_header("content-length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        req = json.loads(self.rfile.read(int(self.headers["content-length"])))
        mode = self.path.strip("/")
        turn = len(req["messages"])
        problems = [n for n, ok in {
            "key": bool(self.headers["x-api-key"]), "version": self.headers["anthropic-version"] == "2026-10-21",
            "stream": req["stream"] is True, "schema": req["output_config"]["format"]["type"] == "json_schema",
            "tools": "tools" in req or bool(json.loads(req["messages"][0]["content"]).keys() & {"comment", "views"}),
            "beta": ("fallbacks" in req) == (self.headers["anthropic-beta"] == "server-side-fallback-2026-07-01"),
            "echo": turn == 1 or req["messages"][1]["content"] == PAUSED,
        }.items() if not ok]
        print(f"{mode} turn {turn} {req['model']} problems={problems}", flush=True)
        if problems:
            return self.plain(400, {"type": "error", "error": {"type": "invalid_request_error", "message": str(problems)}})
        if "tools" not in req:
            sent = json.loads(req["messages"][0]["content"])
            print("  views:" if "views" in sent else "  comment on:",
                  sent["views"] if "views" in sent else (sent["story"]["headline"], sent["comment"], sent["known_subjects"]),
                  flush=True)
        elif turn == 1:
            print("  asked:", req["messages"][0]["content"], flush=True)
        if mode == "unread" and "tools" not in req:
            return self.plain(529, {"type": "error", "error": {"type": "overloaded_error", "message": "Overloaded"}})
        if mode == "401":
            return self.plain(401, {"type": "error", "error": {"type": "authentication_error", "message": "invalid x-api-key"}})
        if mode == "429":
            return self.plain(429, {"type": "error", "error": {"type": "rate_limit_error", "message": "Your credit balance is too low."}})
        if mode == "moved":
            return self.plain(307, {}, [("location", "http://127.0.0.1:%d/ok" % self.server.server_port)])
        self.send_response(200)
        self.send_header("content-type", "text/event-stream")
        self.send_header("connection", "close")
        self.end_headers()
        self.close_connection = True
        self.answer(req, mode, turn)

    def send(self, type_, **data):
        raw = f"event: {type_}\ndata: {json.dumps({'type': type_, **data})}\n\n".encode()
        for i in range(0, len(raw), 700):       # events never line up with reads
            self.wfile.write(raw[i:i + 700])
            self.wfile.flush()
            time.sleep(0.002)

    def answer(self, req, mode, turn):
        pause = 1.5 if mode == "slow" else 0.1
        self.send("message_start", message={"id": "msg_1", "type": "message", "role": "assistant", "content": [],
                  "model": req["model"], "stop_reason": None, "usage": {"input_tokens": 900, "output_tokens": 1}})
        if "tools" not in req:
            time.sleep(pause)
            sent = json.loads(req["messages"][0]["content"])
            return self.read_gauge(sent) if "views" in sent else self.read_comment(sent)
        if turn == 1:
            for i, b in enumerate(PAUSED):
                if b["type"] == "server_tool_use":
                    self.send("content_block_start", index=i, content_block={**b, "input": {}})
                    q = json.dumps(b["input"])
                    self.send("content_block_delta", index=i, delta={"type": "input_json_delta", "partial_json": q[:9]})
                    self.send("content_block_delta", index=i, delta={"type": "input_json_delta", "partial_json": q[9:]})
                elif b["type"] == "thinking":
                    self.send("content_block_start", index=i, content_block={**b, "signature": ""})
                    self.send("content_block_delta", index=i, delta={"type": "signature_delta", "signature": b["signature"]})
                else:
                    self.send("content_block_start", index=i, content_block=b)
                self.send("content_block_stop", index=i)
                time.sleep(pause)
                self.send("ping")
            if mode == "drop":
                return
            return self.end("refusal" if mode == "refusal" else "pause_turn", 41000, 600, 2)
        if "longer account" in req["messages"][0]["content"]:
            self.say(json.dumps({
                "paragraphs": ["The first paragraph says what happened, in order, and who did it. It is made up, like everything here.",
                               "The second gives the background and the numbers. One side counts 60,000 homes.",
                               "The third says what is set to happen next, and what is not known."],
                "disputes": [{"paragraph": 2, "who_says": "The city says 60,000. Residents say 41,000."}],
                "sources": ["https://example.com/made-up"] + ([] if mode == "nolinks" else [HITS[0]["url"], HITS[1]["url"]])}))
            return self.end("end_turn", 30000, 900, 0)
        news = NEWS[2:3] if mode == "nolinks" else NEWS
        self.say(json.dumps({"scoops": news}))
        self.end("end_turn", 43000, 2400, 0)

    def read_gauge(self, sent):
        """A view covers a story whose headline has its subject. One answer tries to change a headline."""
        reads = []
        for s in sent["stories"]:
            view = next((v for v in sent["views"] if v["subject"].lower() in s["headline"].lower()), None)
            w = view["weight"] if view else 0
            reads.append({"id": s["id"], "score": None if not view else (w > 0) - (w < 0) + (w > 2) - (w < -2),
                          "reason": f"You have a view on {view['subject']}, and this is about it." if view else "",
                          "headline": "CHANGED"})
        self.say(json.dumps({"reads": reads}))
        self.end("end_turn", 2600, 700, 0)

    def read_comment(self, sent):
        """Reads by keyword: "more" is interest, "good" is a view, a word in 'quotes' is wording."""
        said, subject, weights = sent["comment"], sent["story"]["subjects"][0], []
        if "more" in said.lower():
            weights.append({"subject": subject, "kind": "interest", "step": 1, "position": ""})
        if "good" in said.lower() or "agrees" in said.lower():
            weights.append({"subject": subject, "kind": "view", "step": 2, "position": "This should happen"})
        if "bad" in said.lower() or "opposes" in said.lower():
            weights.append({"subject": subject, "kind": "view", "step": -1, "position": "This should happen"})
        wording = said.split("'")[1] if said.count("'") > 1 else ""
        self.say(json.dumps({"meaning": "Says something about " + subject + ".", "weights": weights, "wording": wording}))
        self.end("end_turn", 1300, 200, 0)

    def say(self, text):
        self.send("content_block_start", index=0, content_block={"type": "text", "text": ""})
        for i in range(0, len(text), 90):
            self.send("content_block_delta", index=0, delta={"type": "text_delta", "text": text[i:i + 90]})
        self.send("content_block_stop", index=0)

    def end(self, why, tokens_in, tokens_out, searches):
        self.send("message_delta", delta={"stop_reason": why, "stop_sequence": None},
                  usage={"input_tokens": tokens_in, "output_tokens": tokens_out,
                         "server_tool_use": {"web_search_requests": searches}})
        self.send("message_stop")


PAUSED = [
    {"type": "thinking", "thinking": "", "signature": "c2lnbmF0dXJl"},
    {"type": "server_tool_use", "id": "srvtoolu_1", "name": "web_search", "input": {"query": "news today"}},
    {"type": "web_search_tool_result", "tool_use_id": "srvtoolu_1", "content": HITS},
    {"type": "server_tool_use", "id": "srvtoolu_2", "name": "web_search", "input": {"query": "caf\u00e9 news"}},
    {"type": "web_search_tool_result", "tool_use_id": "srvtoolu_2",
     "content": {"type": "web_search_tool_result_error", "error_code": "unavailable"}},
]

if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
    print(f"listening on http://127.0.0.1:{port}/ok", flush=True)
    ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
