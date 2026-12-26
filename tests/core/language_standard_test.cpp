#include <gtest/gtest.h>

#if defined(_MSVC_LANG)
#define AUDIO_TOOLKIT_CXX_LANGUAGE_LEVEL _MSVC_LANG
#else
#define AUDIO_TOOLKIT_CXX_LANGUAGE_LEVEL __cplusplus
#endif

#if AUDIO_TOOLKIT_CXX_LANGUAGE_LEVEL < 202002L
#error "Audio Toolkit native tests require C++20 or newer"
#endif

TEST(LanguageStandard, UsesCpp20)
{
    EXPECT_GE(AUDIO_TOOLKIT_CXX_LANGUAGE_LEVEL, 202002L);
}
