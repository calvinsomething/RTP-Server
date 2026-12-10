#include "gtest/gtest.h"

#include <chrono>

#include "util/NPT.h"
#include "util/misc.h"

TEST(UtilTest, get_date_string)
{
    std::string date_string =
        util::get_date_string(std::chrono::system_clock::time_point(std::chrono::seconds(854033706)));

    ASSERT_EQ(date_string, "23 Jan 1997 15:35:06 GMT");
}

TEST(UtilTest, split)
{
    std::vector<std::string_view> parts = util::split("RTP/AVP;unicast;client_port=4588-4589", ';');

    ASSERT_EQ(parts.size(), 3);

    std::string_view parts_eq[] = {"RTP/AVP", "unicast", "client_port=4588-4589"};

    for (size_t i = 0; i < parts.size(); ++i)
    {
        ASSERT_EQ(parts[i], parts_eq[i]);
    }

    parts = util::split("", '-');
    ASSERT_EQ(parts.size(), 1);
    ASSERT_EQ(parts[0], "");

    parts = util::split("-", '-');
    ASSERT_EQ(parts.size(), 2);
    ASSERT_EQ(parts[0], "");
    ASSERT_EQ(parts[1], "");

    parts = util::split("---", '-');
    ASSERT_EQ(parts.size(), 4);
    for (size_t i = 0; i < parts.size(); ++i)
    {
        ASSERT_EQ(parts[i], "");
    }
}

TEST(UtilTest, format_npt_sec)
{
    NPT npt(15.25);

    ASSERT_EQ(npt.sec(), "15.25");
}

TEST(UtilTest, format_npt_hhmmss)
{
    NPT npt(/* 1h */ 1 * 3600 + /* 35m */ 35 * 60 + /* 11.5s */ 11.5);

    ASSERT_EQ(npt.hhmmss(), "1:35:11");
}

TEST(UtilTest, parse_range_header)
{
    auto [start, end] = NPT::parse_range_header("npt=0-");

    ASSERT_EQ(start.sec(), "0");
    ASSERT_FALSE(end);
}

TEST(ReplaceAllTest, next_longer_than_prev)
{
    std::string str = "11010";

    util::replace_all(str, "1", "23");

    ASSERT_EQ(str, "23230230");
}

TEST(ReplaceAllTest, next_shorter_than_prev)
{
    std::string str = "23230230";

    util::replace_all(str, "23", "1");

    ASSERT_EQ(str, "11010");
}
