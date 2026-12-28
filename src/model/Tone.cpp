#include "model/Tone.hpp"

#include <algorithm>
#include <cctype>

namespace scoops::model {

std::optional<AvoidWording> AvoidWording::from(const std::string& phrase, const Scoop& scoop) {
    if (phrase.size() < 2 || phrase.size() > 100) return std::nullopt;     // a wording, not a paragraph
    if (std::any_of(phrase.begin(), phrase.end(), [](unsigned char c) { return c < 0x20 || c == '"'; }))
        return std::nullopt;                                               // stays inside its quotes
    const auto letter = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; };
    const auto in = [&](const std::string& text) {
        for (auto at = text.find(phrase); at != std::string::npos; at = text.find(phrase, at + 1)) {
            const auto end = at + phrase.size();                           // whole words only
            if ((at == 0 || !letter(text[at - 1]) || !letter(phrase.front())) &&
                (end == text.size() || !letter(text[end]) || !letter(phrase.back())))
                return true;
        }
        return false;
    };
    const bool found = in(scoop.headline) || std::any_of(scoop.sentences.begin(), scoop.sentences.end(), in) ||
                       std::any_of(scoop.disputes.begin(), scoop.disputes.end(),
                                   [&](const Dispute& d) { return in(d.who_says); });
    if (!found) return std::nullopt;
    return AvoidWording(phrase);
}

}  // namespace scoops::model
