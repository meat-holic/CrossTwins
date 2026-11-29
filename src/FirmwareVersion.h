#pragma once

#if defined(CROSSTWINS_USE_BUILD_VERSION) && defined(CROSSPOINT_VERSION)
#define CROSSTWINS_VERSION_DISPLAY "CrossTwins " CROSSPOINT_VERSION
#else
#define CROSSTWINS_VERSION_DISPLAY "CrossTwins 2.1.0-rc2.rev.1"
#endif
