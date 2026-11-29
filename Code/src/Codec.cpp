#include "genetics/Codec.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sstream>

namespace gen {

// ======================= flat strings =======================

static std::vector<std::string> SplitBar(const std::string& s) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : s) {
        if (c == '|') { parts.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    if (!cur.empty()) parts.push_back(cur);   // tolerate a missing trailing '|'
    return parts;
}

std::string EncodeIds(const IdLoci& loci) {
    std::string s;
    for (const auto& l : loci)
        for (int i = 0; i < 2; ++i) { s += l[i].id; s += '|'; s += l[i].dom ? '1' : '0'; s += '|'; }
    return s;
}

bool DecodeIds(const std::string& s, IdLoci& out) {
    out.clear();
    auto p = SplitBar(s);
    if (p.size() % 4 != 0) return false;
    for (size_t i = 0; i < p.size(); i += 4) {
        if ((p[i + 1] != "0" && p[i + 1] != "1") || (p[i + 3] != "0" && p[i + 3] != "1")) return false;
        IdLocus l;
        l.a = {p[i], p[i + 1] == "1"};
        l.b = {p[i + 2], p[i + 3] == "1"};
        out.push_back(l);
    }
    return true;
}

std::string EncodeNums(const NumLoci& loci) {
    std::string s;
    char buf[32];
    for (const auto& l : loci)
        for (int i = 0; i < 2; ++i) {
            std::snprintf(buf, sizeof(buf), "%.3f|%c|", l[i].v, l[i].dom ? '1' : '0');
            s += buf;
        }
    return s;
}

bool DecodeNums(const std::string& s, NumLoci& out) {
    out.clear();
    auto p = SplitBar(s);
    if (p.size() % 4 != 0) return false;
    for (size_t i = 0; i < p.size(); i += 4) {
        char* end = nullptr;
        double a = std::strtod(p[i].c_str(), &end);     if (!end || *end) return false;
        double b = std::strtod(p[i + 2].c_str(), &end); if (!end || *end) return false;
        if ((p[i + 1] != "0" && p[i + 1] != "1") || (p[i + 3] != "0" && p[i + 3] != "1")) return false;
        NumLocus l;
        l.a = {a, p[i + 1] == "1"};
        l.b = {b, p[i + 3] == "1"};
        out.push_back(l);
    }
    return true;
}

// ======================= minimal JSON =======================
// Enough for the genome: objects, arrays, strings, numbers. No external dependency.

namespace {

struct JVal {
    enum T { Null, Num, Str, Arr, Obj } t = Null;
    double n = 0;
    std::string s;
    std::vector<JVal> a;
    std::vector<std::pair<std::string, JVal>> o;
    const JVal* get(const std::string& k) const {
        for (auto& kv : o) if (kv.first == k) return &kv.second;
        return nullptr;
    }
};

struct Parser {
    const std::string& in; size_t i = 0; bool ok = true;
    explicit Parser(const std::string& s) : in(s) {}
    void ws() { while (i < in.size() && std::isspace(static_cast<unsigned char>(in[i]))) ++i; }
    bool eat(char c) { ws(); if (i < in.size() && in[i] == c) { ++i; return true; } return false; }
    std::string str() {
        std::string r;
        if (!eat('"')) { ok = false; return r; }
        while (i < in.size() && in[i] != '"') {
            char c = in[i++];
            if (c == '\\' && i < in.size()) {
                char e = in[i++];
                switch (e) { case 'n': r += '\n'; break; case 't': r += '\t'; break; default: r += e; }
            } else r += c;
        }
        if (i >= in.size()) { ok = false; return r; }
        ++i;
        return r;
    }
    JVal val() {
        JVal v; ws();
        if (i >= in.size()) { ok = false; return v; }
        char c = in[i];
        if (c == '{') {
            ++i; v.t = JVal::Obj;
            if (eat('}')) return v;
            do { std::string k = str(); if (!eat(':')) { ok = false; return v; } v.o.push_back({k, val()}); } while (ok && eat(','));
            if (!eat('}')) ok = false;
        } else if (c == '[') {
            ++i; v.t = JVal::Arr;
            if (eat(']')) return v;
            do { v.a.push_back(val()); } while (ok && eat(','));
            if (!eat(']')) ok = false;
        } else if (c == '"') {
            v.t = JVal::Str; v.s = str();
        } else if (c == 'n' && in.compare(i, 4, "null") == 0) {
            i += 4;
        } else {
            char* end = nullptr;
            v.n = std::strtod(in.c_str() + i, &end);
            if (end == in.c_str() + i) { ok = false; return v; }
            i = static_cast<size_t>(end - in.c_str());
            v.t = JVal::Num;
        }
        return v;
    }
};

std::string Q(const std::string& s) {
    std::string r = "\"";
    for (char c : s) { if (c == '"' || c == '\\') r += '\\'; r += c; }
    return r + "\"";
}

std::string IntArr(const std::vector<int>& v) {
    std::string r = "[";
    for (size_t i = 0; i < v.size(); ++i) { if (i) r += ","; r += std::to_string(v[i]); }
    return r + "]";
}

} // namespace

std::string GenomeToJson(const Genome& g) {
    std::ostringstream o;
    o << "{\"v\":" << g.version << ",\"genetic_multiplier\":" << g.multiplier;
    for (int b = 0; b < kBrainCount; ++b) {
        Brain cat = static_cast<Brain>(b);
        o << "," << Q(BrainKey(cat)) << ":" << Q(EncodeIds(g.brain[b].loci));
        o << "," << Q(BrainActiveKey(cat)) << ":" << IntArr(g.brain[b].active);
    }
    o << ",\"numeric\":{";
    bool first = true;
    for (auto& kv : g.numeric) { if (!first) o << ","; first = false; o << Q(kv.first) << ":" << Q(EncodeNums(kv.second)); }
    o << "},\"general_symmetry\":" << Q(EncodeNums(g.generalSymmetry));
    o << ",\"body\":{";
    first = true;
    for (auto& kv : g.body) {
        if (!first) o << ","; first = false;
        o << Q(kv.first) << ":{\"paired\":" << (kv.second.paired ? 1 : 0)
          << ",\"side1\":" << Q(EncodeIds(kv.second.side[0]));
        if (kv.second.paired)
            o << ",\"side2\":" << Q(EncodeIds(kv.second.side[1])) << ",\"symmetry\":" << Q(EncodeNums(kv.second.symmetry));
        o << "}";
    }
    o << "},\"sex\":" << Q(std::string(g.sex.data(), 2));
    o << ",\"suppressed\":[";
    first = true;
    for (auto& k : g.suppressed) { if (!first) o << ","; first = false; o << Q(k); }
    o << "]}";
    return o.str();
}

bool GenomeFromJson(const std::string& json, Genome& out) {
    Parser p(json);
    JVal root = p.val();
    if (!p.ok || root.t != JVal::Obj) return false;
    Genome g;
    if (auto v = root.get("v")) g.version = static_cast<int>(v->n);
    if (auto v = root.get("genetic_multiplier")) g.multiplier = static_cast<int>(v->n);
    for (int b = 0; b < kBrainCount; ++b) {
        Brain cat = static_cast<Brain>(b);
        if (auto v = root.get(BrainKey(cat))) { if (!DecodeIds(v->s, g.brain[b].loci)) return false; }
        if (auto v = root.get(BrainActiveKey(cat)))
            for (auto& x : v->a) g.brain[b].active.push_back(static_cast<int>(x.n));
    }
    if (auto v = root.get("numeric"))
        for (auto& kv : v->o) { NumLoci l; if (!DecodeNums(kv.second.s, l)) return false; g.numeric[kv.first] = l; }
    if (auto v = root.get("general_symmetry")) { if (!DecodeNums(v->s, g.generalSymmetry)) return false; }
    if (auto v = root.get("body"))
        for (auto& kv : v->o) {
            BodyPartGenes bp;
            if (auto x = kv.second.get("paired")) bp.paired = x->n != 0;
            if (auto x = kv.second.get("side1")) { if (!DecodeIds(x->s, bp.side[0])) return false; }
            if (auto x = kv.second.get("side2")) { if (!DecodeIds(x->s, bp.side[1])) return false; }
            if (auto x = kv.second.get("symmetry")) { if (!DecodeNums(x->s, bp.symmetry)) return false; }
            g.body[kv.first] = bp;
        }
    if (auto v = root.get("sex")) {
        if (v->s.size() != 2) return false;
        g.sex = {{v->s[0], v->s[1]}};
    }
    if (auto v = root.get("suppressed"))
        for (auto& x : v->a) g.suppressed.insert(x.s);
    out = g;
    return true;
}

} // namespace gen
