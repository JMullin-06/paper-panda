#include "world/Hint.hpp"

#include <gtest/gtest.h>

using namespace pp;

namespace {
std::optional<std::string> keys(std::string_view id) {
    if (id == "sprint") return "Left Shift";
    if (id == "jump") return "Space";
    return std::nullopt;
}
}  // namespace

TEST(ExpandHintText, ReplacesKnownTokens) {
    EXPECT_EQ(expandHintText("Hold {sprint} and press {jump}", keys), "Hold Left Shift and press Space");
}

TEST(ExpandHintText, LeavesPlainTextAlone) {
    EXPECT_EQ(expandHintText("Nothing to replace.", keys), "Nothing to replace.");
    EXPECT_EQ(expandHintText("", keys), "");
}

TEST(ExpandHintText, UnknownTokensStayVisibleSoTyposAreNoticed) {
    EXPECT_EQ(expandHintText("Press {jmup}", keys), "Press {jmup}");
}

TEST(ExpandHintText, UnmatchedOrEmptyBracesAreLiteral) {
    EXPECT_EQ(expandHintText("a { b", keys), "a { b");
    EXPECT_EQ(expandHintText("a {} b", keys), "a {} b");
    EXPECT_EQ(expandHintText("end {jump", keys), "end {jump");
}

TEST(ExpandHintText, RepeatedAndAdjacentTokensAndNewlinesWork) {
    EXPECT_EQ(expandHintText("{jump}{jump}\n{sprint}", keys), "SpaceSpace\nLeft Shift");
}

TEST(ExpandHintText, ResolverResultIsNotReExpanded) {
    const auto self = [](std::string_view) -> std::optional<std::string> { return "{jump}"; };
    EXPECT_EQ(expandHintText("{x}", self), "{jump}");
}
