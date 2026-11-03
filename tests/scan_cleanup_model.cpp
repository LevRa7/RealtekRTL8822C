// SPDX-License-Identifier: BSD-3-Clause

#include <cassert>
#include <cstdint>
#include <vector>

/* Linux rtw_core_scan_complete() restores DIG/RCR state, makes the writes
 * visible, and only then sends the firmware scan-finish notification. */
enum class Step : uint8_t { RestoreDigi, RestoreRcr, Synchronize, NotifyFinish };

struct Cleanup {
    std::vector<Step> steps;
    bool restored = false;
    bool synchronized = false;

    bool leave(bool notifySucceeds) {
        steps.push_back(Step::RestoreDigi);
        steps.push_back(Step::RestoreRcr);
        restored = true;
        steps.push_back(Step::Synchronize);
        synchronized = true;
        if (!restored || !synchronized) return false;
        steps.push_back(Step::NotifyFinish);
        return notifySucceeds;
    }
};

int main() {
    Cleanup complete;
    assert(complete.leave(true));
    assert((complete.steps == std::vector<Step>{
        Step::RestoreDigi, Step::RestoreRcr, Step::Synchronize,
        Step::NotifyFinish}));

    Cleanup failed;
    assert(!failed.leave(false));
    assert(failed.restored && failed.synchronized);
    assert(failed.steps[0] == Step::RestoreDigi);
    assert(failed.steps[1] == Step::RestoreRcr);
    assert(failed.steps[2] == Step::Synchronize);
    assert(failed.steps[3] == Step::NotifyFinish);
    return 0;
}
