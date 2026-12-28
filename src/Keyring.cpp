#include "Keyring.hpp"

#include <libsecret/secret.h>

#include <memory>

namespace scoops::keyring {

namespace {
const SecretSchema* schema() {
    static const SecretSchema s = [] {
        SecretSchema x{};
        x.name = "io.github.scott8420.Scoops.ApiKey";
        x.flags = SECRET_SCHEMA_NONE;
        x.attributes[0] = {"service", SECRET_SCHEMA_ATTRIBUTE_STRING};
        return x;
    }();
    return &s;
}
constexpr const char* kService = "anthropic-api";

std::string take(GError* err) {
    if (!err) return "";
    std::string why = err->message;
    g_error_free(err);
    return why.empty() ? "the keyring did not say why" : why;
}

using Done = sigc::slot<void(const std::string&)>;
using Saved = sigc::slot<void(bool, const std::string&)>;
}  // namespace

std::expected<std::string, std::string> lookup(GCancellable* cancel) {
    GError* err = nullptr;
    gchar* pw = secret_password_lookup_sync(schema(), cancel, &err, "service", kService, nullptr);
    if (err) return std::unexpected(take(err));
    std::string key = pw ? pw : "";
    if (pw) secret_password_free(pw);
    return key;
}

void store(const std::string& key, Done done) {
    secret_password_store(schema(), SECRET_COLLECTION_DEFAULT, "Scoops: Claude API key", key.c_str(), nullptr,
        [](GObject*, GAsyncResult* res, gpointer data) {
            const std::unique_ptr<Done> cb(static_cast<Done*>(data));
            GError* err = nullptr;
            secret_password_store_finish(res, &err);
            (*cb)(take(err));
        }, new Done(std::move(done)), "service", kService, nullptr);
}

void clear(Done done) {
    secret_password_clear(schema(), nullptr, [](GObject*, GAsyncResult* res, gpointer data) {
        const std::unique_ptr<Done> cb(static_cast<Done*>(data));
        GError* err = nullptr;
        secret_password_clear_finish(res, &err);
        (*cb)(take(err));
    }, new Done(std::move(done)), "service", kService, nullptr);
}

void has_key(Saved done) {
    secret_password_search(schema(), SECRET_SEARCH_NONE, nullptr,
        [](GObject*, GAsyncResult* res, gpointer data) {
            const std::unique_ptr<Saved> cb(static_cast<Saved*>(data));
            GError* err = nullptr;
            GList* found = secret_password_search_finish(res, &err);
            const bool saved = found != nullptr;
            g_list_free_full(found, g_object_unref);
            (*cb)(saved, take(err));
        }, new Saved(std::move(done)), "service", kService, nullptr);
}

}  // namespace scoops::keyring
