// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "framegendeadline.h"

using namespace FrameGenDeadline;

// A late render does not move a 30 FPS stream's real-frame deadline.
constexpr auto due = realDue(100000, 33333);
static_assert(due == 116666);
static_assert(canStart(108666, due, defaultComputeBudget));
static_assert(!canStart(108667, due, defaultComputeBudget));
static_assert(!canStart(108666, due, 9000));
static_assert(canSubmit(114666, due));
static_assert(!canSubmit(114667, due));
static_assert(!realIsDue(113000, due, 1000, false));
static_assert(realIsDue(113000, due, 1000, true));
static_assert(realIsDue(115666, due, 1000, false));
static_assert(!canStart(120000, due, defaultComputeBudget));
static_assert(enforceCutoff(60, true));
static_assert(!enforceCutoff(60, false));
static_assert(!enforceCutoff(120, true));
static_assert(!enforceCutoff(120, false));
static_assert(finishPhases(120, 1, 3));
static_assert(finishPhases(120, 2, 3));
static_assert(!finishPhases(120, 3, 3));
static_assert(!finishPhases(60, 0, 1));

#include "framegensourcerate.h"
static_assert(FrameGenSourceRate::generated(30, 60, true) == 1);
static_assert(FrameGenSourceRate::generated(30, 120, true) == 3);
static_assert(FrameGenSourceRate::generated(30, 120, false) == 1);
static_assert(FrameGenSourceRate::generated(60, 60, true) == 0);
static_assert(FrameGenSourceRate::generated(60, 120, true) == 1);


#include <cassert>
int main()
{
    FrameGenSourceRate source;
    source.reset(60);
    // Only every second transport frame counts when its neighbor is identical.
    for (int serial = 0; serial < 64; serial += 2)
        source.uniqueFrame(serial / 60.0);
    assert(source.rate() == 30);
    // Transition to a native 60 FPS game and allow the window to turn over.
    for (int serial = 64; serial < 96; ++serial)
        source.uniqueFrame(serial / 60.0);
    assert(source.rate() == 60);
    // One delayed/dropped frame does not flip the stable cadence.
    source.uniqueFrame(98.0 / 60);
    assert(source.rate() == 60);
}
