#pragma once
// Completing a locale's JSON file without touching what it says: how a later
// import adds to a file that is already there and may have been edited.

#include <string>

namespace re1 {

// Adds to `json` what only `extra` has: missing object members, `null` array
// entries, and entries past an array's end. Every other value, and the order,
// stays. Returns how many values were added; 0 leaves `json` as it was. -1
// when either is not valid JSON.
int mergeJson(std::string* json, const std::string& extra);

}  // namespace re1
