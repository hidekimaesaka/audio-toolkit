#include <gtest/gtest.h>

#if __cplusplus < 202002L
#error "Audio Toolkit native tests require C++20 or newer"
#endif

TEST(LanguageStandard, UsesCpp20)
{
    EXPECT_GE(__cplusplus, 202002L);
}
