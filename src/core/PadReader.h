#pragma once
// The controllers connected now: which kind each is and the buttons held. For
// the settings page; the game has its own backends. A button is a bit of the
// game's pad mask (shared/system/ControllerDefs.h).

#include "shared/system/ControllerDefs.h"

#include <memory>
#include <vector>

namespace re1 {

struct Pad {
    unsigned vid, pid;   // 0 when the system does not say
    int type;            // padcfg::Type, from the ids alone
    unsigned buttons;
};

class PadReader {
public:
    PadReader();
    ~PadReader();
    // Look for pads again. `changed`: the system reported a device change
    // (Windows; elsewhere every call looks).
    void scan(bool changed);
    // The pads found, with their buttons as they are now.
    std::vector<Pad> read();
private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

}  // namespace re1
