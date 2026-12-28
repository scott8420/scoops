#pragma once
// model/Tone.hpp -- the one thing from Scott's comments that may reach the news
// request: wording to avoid. It can only be made from words found, letter for
// letter, in a stored scoop, so Scott's own words, meanings, subjects and views
// cannot get through (R5.8, RULES 14).
#include "model/Scoop.hpp"

#include <optional>
#include <string>

namespace scoops::model {

class AvoidWording {
public:
    static std::optional<AvoidWording> from(const std::string& phrase, const Scoop& scoop);
    const std::string& phrase() const { return m_phrase; }
    // Exactly what is sent.
    std::string sentence() const { return "Avoid wording like \"" + m_phrase + "\"."; }
    bool operator==(const AvoidWording&) const = default;
private:
    explicit AvoidWording(std::string p) : m_phrase(std::move(p)) {}
    std::string m_phrase;
};

}  // namespace scoops::model
