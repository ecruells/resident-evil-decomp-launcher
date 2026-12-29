#include "core/Vibration.h"

#include "core/RdtPatch.h"
#include "core/Util.h"

#include <algorithm>
#include <map>
#include <set>

namespace re1 {
namespace {

using Bytes = std::vector<uint8_t>;
// One script instruction. `command`: read in the VM's sequencing state, where
// 05 starts a script and 06 / 07 run room commands; the same bytes are a speed
// or a position in its movement state.
struct Token {
    Bytes bytes;
    bool command = false;
    bool operator==(const Token& o) const { return command == o.command && bytes == o.bytes; }
    bool operator!=(const Token& o) const { return !(*this == o); }
};
using Tokens = std::vector<Token>;

// One event script cut into instructions, following the cutscene VM
// (room_events_check, 0x0041d6a0): the same byte means different things in its
// three states. A subroutine (0xFC) is one instruction with its body. What
// follows the end of the script is kept as a last one.
bool tokenize(const Bytes& s, Tokens* out) {
    size_t i = 0;
    int state = 0;
    while (i < s.size()) {
        const uint8_t op = s[i];
        const size_t left = s.size() - i;
        const uint8_t next = left > 1 ? s[i + 1] : 0;
        const bool command = state == 0 && op < 0xF6;
        size_t w = 0;
        bool end = false;
        if (op >= 0xF6) {
            switch (op) {
            case 0xF8: case 0xFA: w = 4; break;
            case 0xF9: w = 3; break;
            case 0xFC: w = next; break;
            case 0xFF: w = 1; end = true; break;
            default: w = 1; break;
            }
        } else if (state == 0) {
            static const uint8_t kW[] = {1, 1, 1, 1, 3, 4, 0, 0, 2, 2};
            if (op >= sizeof(kW)) return false;
            w = kW[op] ? kW[op] : next;
            if (op == 1) state = 1;
            else if (op == 2 || op == 3) state = 2;
        } else if (state == 1) {
            static const uint8_t kW[] = {1, 0, 1, 7, 4, 4, 1, 4, 4, 2, 2, 1};
            if (op == 0) w = 1;
            else if (op < 0x80 || op > 0x8B) return false;
            else if (op == 0x81) w = (next & 0x0F) ? 10 : 2;
            else w = kW[op - 0x80];
            if (op == 0x80 || op == 0x8B) state = 0;
        } else {
            static const uint8_t kW[] = {1, 1, 1, 1, 1, 4, 4, 8, 3, 2, 4, 8};
            if (op >= sizeof(kW)) return false;
            w = kW[op];
            if (op == 1) state = 0;
        }
        if (w == 0 || w > left) return false;
        out->push_back({Bytes(s.begin() + i, s.begin() + i + w), command});
        i += w;
        if (end) break;
    }
    // Alignment padding after the end is not part of the script.
    while (i < s.size() && s[i] == 0) ++i;
    if (i < s.size()) out->push_back({Bytes(s.begin() + i, s.end()), false});
    return true;
}

// For each token of `a`, its partner in `b` (longest common subsequence), -1
// without one.
std::vector<int> align(const Tokens& a, const Tokens& b) {
    const size_t n = a.size(), m = b.size();
    std::vector<std::vector<int>> len(n + 1, std::vector<int>(m + 1, 0));
    for (size_t i = n; i-- > 0;)
        for (size_t j = m; j-- > 0;)
            len[i][j] = a[i] == b[j] ? len[i + 1][j + 1] + 1
                                     : std::max(len[i + 1][j], len[i][j + 1]);
    std::vector<int> to(n, -1);
    for (size_t i = 0, j = 0; i < n && j < m;) {
        if (a[i] == b[j]) to[i++] = (int)j++;
        else if (len[i + 1][j] >= len[i][j + 1]) ++i;
        else ++j;
    }
    return to;
}

struct Edit {
    size_t from, to;   // tokens of the ancestor replaced, [from, to)
    Tokens with;
};

std::vector<Edit> edits(const Tokens& base, const Tokens& changed) {
    const std::vector<int> map = align(base, changed);
    std::vector<Edit> out;
    size_t i = 0, j = 0;
    while (i < base.size() || j < changed.size()) {
        if (i < base.size() && map[i] == (int)j) {
            ++i;
            ++j;
            continue;
        }
        Edit e;
        e.from = i;
        while (i < base.size() && map[i] < 0) ++i;
        e.to = i;
        const size_t stop = i < base.size() ? (size_t)map[i] : changed.size();
        e.with.assign(changed.begin() + j, changed.begin() + stop);
        j = stop;
        out.push_back(std::move(e));
    }
    return out;
}

// Applies ancestor -> `theirs` to `ours`.
Tokens merge(const Tokens& base, const Tokens& theirs, const Tokens& ours, VibrationGraft* st) {
    const std::vector<int> map = align(base, ours);
    // Position in `ours` -> what goes in before it; and the tokens to drop.
    std::map<size_t, Tokens> insert;
    std::set<size_t> drop;
    for (Edit& e : edits(base, theirs)) {
        bool ok = true;
        size_t at = 0;
        if (e.from < e.to) {
            for (size_t k = e.from; k < e.to; ++k)
                ok = ok && map[k] >= 0 && map[k] == map[e.from] + (int)(k - e.from);
            if (ok) {
                at = (size_t)map[e.from];
                for (size_t k = e.from; k < e.to; ++k) drop.insert((size_t)map[k]);
            }
        } else if (e.from > 0 && map[e.from - 1] >= 0) {
            at = (size_t)map[e.from - 1] + 1;
        } else if (e.from < base.size() && map[e.from] >= 0) {
            at = (size_t)map[e.from];
        } else {
            ok = false;
        }
        if (!ok) {
            ++st->dropped;
            continue;
        }
        ++st->applied;
        Tokens& t = insert[at];
        t.insert(t.end(), e.with.begin(), e.with.end());
    }
    Tokens out;
    for (size_t k = 0; k <= ours.size(); ++k) {
        const auto it = insert.find(k);
        if (it != insert.end()) out.insert(out.end(), it->second.begin(), it->second.end());
        if (k < ours.size() && !drop.count(k)) out.push_back(ours[k]);
    }
    return out;
}

// The event block: a zero-terminated table of ascending u32 offsets, then the
// scripts.
bool readScripts(const Bytes& rdt, std::vector<Bytes>* out) {
    size_t b = 0, e = 0;
    if (!rdtBlock(rdt, kRdtEvents, &b, &e)) return false;
    const size_t size = e - b;
    std::vector<size_t> at;
    for (size_t k = 0;; ++k) {
        if (4 * k + 4 > size) return false;
        const uint32_t v = readU32(rdt.data(), rdt.size(), b + 4 * k);
        if (v == 0) break;
        if (v > size || (k && v < at.back())) return false;
        at.push_back(v);
    }
    at.push_back(size);
    for (size_t k = 0; k + 1 < at.size(); ++k)
        out->emplace_back(rdt.begin() + b + at[k], rdt.begin() + b + at[k + 1]);
    return !out->empty();
}

// Script command lengths, 0x00..0x4E (tools/mine_room_scd.py in the game's
// repository). 0 = a dead slot no room uses.
const uint8_t kScdLength[0x4F] = {
    1, 2, 2, 2, 4, 4, 4, 6, 4, 2, 2, 4, 26, 18, 2, 8, 2, 2, 10, 4,
    4, 2, 2, 10, 26, 4, 2, 22, 6, 2, 4, 28, 14, 14, 4, 2, 4, 4, 1, 2,
    6, 2, 12, 4, 2, 4, 1, 4, 12, 4, 4, 2, 8, 4, 4, 4, 4, 2, 4, 6,
    6, 12, 2, 6, 16, 4, 4, 4, 2, 2, 44, 14, 2, 2, 2, 2, 4, 2, 4};

// Two commands are as long as their subcommand (byte 1) says.
size_t scdLength(const Bytes& b, size_t i) {
    const uint8_t op = b[i];
    const uint8_t sub = i + 1 < b.size() ? b[i + 1] : 0;
    if (op == 0x33)                           // player_prop_set
        return sub == 1 || sub == 3 || sub == 5 || (sub >= 8 && sub <= 10) ? 4 : 2;
    if (op == 0x28)                           // enemy_prop_set
        return sub == 1 ? 8 : sub == 6 || sub == 8 ? 4 : 6;
    return op < sizeof(kScdLength) ? kScdLength[op] : 0;
}

bool isVibration(uint8_t op) { return op >= 0x4F && op <= 0x52; }
size_t vibrationLength(uint8_t op) { return op == 0x51 ? 8 : op == 0x52 ? 2 : 6; }

// One event instruction without its vibration commands; empty when it was
// nothing else. The disc also puts longer effects in scripts of their own,
// after the room's: starting one (index >= `ownScripts`) counts as vibration.
// False when its command block does not parse.
bool stripInstruction(const Bytes& t, size_t ownScripts, Bytes* out) {
    *out = t;
    if (t.size() < 3) return true;
    if (t[0] == 0x05 && t.size() == 4 && t[2] >= ownScripts) {   // event_create
        out->clear();
        return true;
    }
    if (t[0] == 0x07) {                      // [07][len][one command]
        if (isVibration(t[2])) out->clear();
        return true;
    }
    if (t[0] != 0x06) return true;           // [06][len]{[u16 size][commands]}[0]
    size_t block = 2;
    bool anyLeft = false, removed = false;
    while (block + 2 <= out->size()) {
        const size_t size = readU16(out->data(), out->size(), block);
        if (size == 0) break;
        if (size < 2 || block + size > out->size()) return false;
        size_t end = block + size;
        // The jumps still open around the current command: where their length
        // byte is, and where they lead.
        std::vector<std::pair<size_t, size_t>> jumps;
        size_t i = block + 2;
        while (i < end) {
            const uint8_t op = (*out)[i];
            const bool starts = op == 0x14 && i + 4 <= end && (*out)[i + 3] >= ownScripts;
            if (isVibration(op) || starts) {   // 0x14: scd_event_create
                const size_t n = starts ? 4 : vibrationLength(op);
                if (i + n > end) return false;
                for (auto& j : jumps)
                    if (i < j.second) {
                        (*out)[j.first] = (uint8_t)((*out)[j.first] - n);
                        j.second -= n;
                    }
                out->erase(out->begin() + i, out->begin() + i + n);
                end -= n;
                removed = true;
                continue;
            }
            if (op == 0x00) break;           // end of the block; padding follows
            const size_t n = scdLength(*out, i);
            if (n == 0 || i + n > end) return false;
            // if: past its header + length; else: from its own position.
            if (op == 0x01) jumps.push_back({i + 1, i + 2 + (*out)[i + 1]});
            if (op == 0x02) jumps.push_back({i + 1, i + (*out)[i + 1]});
            anyLeft = true;
            i += n;
        }
        const size_t now = end - block;
        (*out)[block] = (uint8_t)now;
        (*out)[block + 1] = (uint8_t)(now >> 8);
        block = end;
    }
    if (removed) {
        if (!anyLeft) out->clear();
        else (*out)[1] = (uint8_t)out->size();
    }
    return true;
}

bool strip(const Tokens& ds, size_t ownScripts, Tokens* out) {
    const Bytes nop = {0x00};
    bool removed = false;
    for (const Token& t : ds) {
        // An instruction the disc added came with the nop behind it.
        if (removed && t.command && t.bytes == nop) {
            removed = false;
            continue;
        }
        Bytes s = t.bytes;
        if (t.command && !stripInstruction(t.bytes, ownScripts, &s)) return false;
        removed = s.empty();
        if (!removed) out->push_back({std::move(s), t.command});
    }
    return true;
}

Bytes join(const Tokens& t) {
    Bytes out;
    for (const Token& k : t) out.insert(out.end(), k.bytes.begin(), k.bytes.end());
    return out;
}

}  // namespace

bool graftVibration(const Bytes& ds, Bytes* pc, VibrationGraft* stats, std::string* why) {
    why->clear();
    std::vector<Bytes> sDs, sPc;
    if (!readScripts(ds, &sDs)) return false;
    const bool havePc = readScripts(*pc, &sPc);
    std::vector<Tokens> with(sDs.size()), without(sDs.size());
    bool any = false;
    for (size_t k = 0; k < sDs.size(); ++k) {
        if (!tokenize(sDs[k], &with[k]) || !strip(with[k], sPc.size(), &without[k])) {
            // Not a script this grammar covers: leave it as the PC has it.
            with[k].clear();
            without[k].clear();
        }
        any = any || with[k] != without[k];
    }
    if (!any) return false;
    if (!havePc) {
        *why = "its event scripts are laid out differently";
        return false;
    }
    bool changed = false;
    for (size_t k = 0; k < sDs.size() && k < sPc.size(); ++k) {
        if (with[k] == without[k]) continue;
        Tokens ours;
        if (!tokenize(sPc[k], &ours)) {
            ++stats->dropped;
            continue;
        }
        const int before = stats->applied;
        const Bytes merged = join(merge(without[k], with[k], ours, stats));
        if (stats->applied == before) continue;
        sPc[k] = merged;
        changed = true;
    }
    if (!changed) {
        *why = "the PC release changed every script the Dual Shock edited";
        return false;
    }
    if (sDs.size() > sPc.size())
        sPc.insert(sPc.end(), sDs.begin() + sPc.size(), sDs.end());
    Bytes block(4 * (sPc.size() + 1));
    for (size_t k = 0; k < sPc.size(); ++k) {
        while (block.size() % 4) block.push_back(0);
        const uint32_t at = (uint32_t)block.size();
        for (int i = 0; i < 4; ++i) block[4 * k + i] = (uint8_t)(at >> (8 * i));
        block.insert(block.end(), sPc[k].begin(), sPc[k].end());
    }
    return replaceRdtBlock(pc, kRdtEvents, std::move(block), why);
}

}  // namespace re1
