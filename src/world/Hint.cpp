#include "world/Hint.hpp"

namespace pp {

std::string expandHintText(std::string_view text,
                           const std::function<std::optional<std::string>(std::string_view)>& resolve) {
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '{') {
            const std::size_t close = text.find('}', i + 1);
            if (close != std::string_view::npos) {
                const std::string_view token = text.substr(i + 1, close - i - 1);
                if (const auto value = resolve(token)) {
                    out += *value;
                    i = close + 1;
                    continue;
                }
            }
        }
        out += text[i++];
    }
    return out;
}

}  // namespace pp
