#include "core/JsonMerge.h"

#include <cctype>
#include <cstring>
#include <utility>
#include <vector>

namespace re1 {
namespace {

// A value as written: scalars keep their source text, members their order.
struct Node {
    char kind = 'v';                                  // '{', '[' or 'v'
    std::string text;                                 // 'v'
    std::vector<std::pair<std::string, Node>> items;  // keys as written, quotes included
    bool isNull() const { return kind == 'v' && text == "null"; }
};

struct Parser {
    const std::string& s;
    size_t i = 0;
    int depth = 0;

    void space() {
        while (i < s.size() && std::isspace((unsigned char)s[i])) ++i;
    }
    bool take(char c) {
        space();
        if (i >= s.size() || s[i] != c) return false;
        ++i;
        return true;
    }
    bool quoted(std::string* out) {
        space();
        const size_t start = i;
        if (i >= s.size() || s[i] != '"') return false;
        for (++i; i < s.size() && s[i] != '"'; ++i)
            if (s[i] == '\\') ++i;
        if (i >= s.size()) return false;
        ++i;
        *out = s.substr(start, i - start);
        return true;
    }
    bool value(Node* n) {
        space();
        if (i >= s.size() || depth > 16) return false;
        const char c = s[i];
        if (c == '"') return quoted(&n->text);
        if (c != '{' && c != '[') {
            const size_t start = i;
            while (i < s.size() && (std::isalnum((unsigned char)s[i]) || std::strchr("+-.", s[i])))
                ++i;
            n->text = s.substr(start, i - start);
            return !n->text.empty();
        }
        ++i;
        ++depth;
        n->kind = c;
        const char close = c == '{' ? '}' : ']';
        if (!take(close)) {
            do {
                std::pair<std::string, Node> item;
                if (c == '{' && (!quoted(&item.first) || !take(':'))) return false;
                if (!value(&item.second)) return false;
                n->items.push_back(std::move(item));
            } while (take(','));
            if (!take(close)) return false;
        }
        --depth;
        return true;
    }
};

bool parse(const std::string& s, Node* n) {
    Parser p{s};
    if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) p.i = 3;
    if (!p.value(n)) return false;
    p.space();
    return p.i == s.size();
}

int merge(Node* a, const Node& b) {
    if (a->kind != b.kind || a->kind == 'v') return 0;
    int added = 0;
    if (a->kind == '[') {
        for (size_t k = 0; k < b.items.size(); ++k) {
            if (k >= a->items.size()) {
                a->items.push_back(b.items[k]);
                added += !b.items[k].second.isNull();
            } else if (a->items[k].second.isNull() && !b.items[k].second.isNull()) {
                a->items[k] = b.items[k];
                ++added;
            }
        }
        return added;
    }
    for (const auto& item : b.items) {
        Node* there = nullptr;
        for (auto& mine : a->items)
            if (mine.first == item.first) there = &mine.second;
        if (there != nullptr) {
            added += merge(there, item.second);
        } else {
            a->items.push_back(item);
            ++added;
        }
    }
    return added;
}

void write(const Node& n, int indent, std::string* out) {
    if (n.kind == 'v') {
        *out += n.text;
        return;
    }
    *out += n.kind;
    for (size_t k = 0; k < n.items.size(); ++k) {
        *out += (k ? ",\n" : "\n") + std::string((size_t)indent + 2, ' ');
        if (n.kind == '{') *out += n.items[k].first + ": ";
        write(n.items[k].second, indent + 2, out);
    }
    if (!n.items.empty()) *out += "\n" + std::string((size_t)indent, ' ');
    *out += n.kind == '{' ? '}' : ']';
}

}  // namespace

int mergeJson(std::string* json, const std::string& extra) {
    Node a, b;
    if (!parse(*json, &a) || !parse(extra, &b)) return -1;
    const int added = merge(&a, b);
    if (added > 0) {
        json->clear();
        write(a, 0, json);
        *json += "\n";
    }
    return added;
}

}  // namespace re1
