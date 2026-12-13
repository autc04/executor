/* The names Executor looks for an application's configuration under. */
#include "gtest/gtest.h"

#include <prefs/prefs.h>

using namespace Executor;
using Names = std::vector<std::string>;

TEST(ConfigFileNames, applicationNameThenCreatorCode)
{
    /* The creator as hex, most significant byte first, as Executor has
       always named these files ('PUCK' is 0x5055434b); then the name
       little-endian builds used to write, with the bytes swapped. */
    EXPECT_EQ((Names{ "Shufflepuck.ecf", "5055434b.ecf", "4b435550.ecf" }),
              configFileNames("Shufflepuck", "PUCK"_4));
}

TEST(ConfigFileNames, noCreator)
{
    EXPECT_EQ((Names{ "ExecutorDefault.ecf" }), configFileNames("ExecutorDefault", 0));
}

TEST(ConfigFileNames, symmetricCreatorIsListedOnce)
{
    EXPECT_EQ((Names{ "App.ecf", "41424241.ecf" }), configFileNames("App", "ABBA"_4));
}
