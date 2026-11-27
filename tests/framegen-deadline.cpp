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

int main() {}
