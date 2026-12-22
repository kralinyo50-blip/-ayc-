// json.h/.cpp - minimal JSON (kayit/ic ice aktarim)
#pragma once
#include "util.h"

struct Json {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ };
    Type type = NUL;
    bool b = false;
    double num = 0;
    string str;
    vector<Json> arr;
    vector<std::pair<string, Json>> obj; // sirali (kararli kayit)

    Json() {}
    static Json nul() { return Json(); }
    static Json make_bool(bool v) { Json j; j.type = BOOL; j.b = v; return j; }
    static Json make_num(double v) { Json j; j.type = NUM; j.num = v; return j; }
    static Json make_str(string v) { Json j; j.type = STR; j.str = std::move(v); return j; }
    static Json make_arr() { Json j; j.type = ARR; return j; }
    static Json make_obj() { Json j; j.type = OBJ; return j; }

    bool is_obj() const { return type == OBJ; }
    bool is_arr() const { return type == ARR; }
    bool is_num() const { return type == NUM; }
    bool is_str() const { return type == STR; }

    Json& operator[](const string& key) {
        type = OBJ;
        for (auto& kv : obj) if (kv.first == key) return kv.second;
        obj.push_back({key, Json()});
        return obj.back().second;
    }
    const Json* find(const string& key) const {
        if (type != OBJ) return nullptr;
        for (auto& kv : obj) if (kv.first == key) return &kv.second;
        return nullptr;
    }
    double numv(const string& key, double def = 0) const {
        const Json* j = find(key);
        return (j && j->type == NUM) ? j->num : def;
    }
    string strv(const string& key, const string& def = "") const {
        const Json* j = find(key);
        return (j && j->type == STR) ? j->str : def;
    }
    bool boolv(const string& key, bool def = false) const {
        const Json* j = find(key);
        return (j && j->type == BOOL) ? j->b : def;
    }
    int intv(const string& key, int def = 0) const { return (int)numv(key, def); }
    void set(const string& key, Json v) { (*this)[key] = std::move(v); }
    void set_num(const string& key, double v) { (*this)[key] = make_num(v); }
    void set_str(const string& key, const string& v) { (*this)[key] = make_str(v); }
    void set_bool(const string& key, bool v) { (*this)[key] = make_bool(v); }
    void push(Json v) { type = ARR; arr.push_back(std::move(v)); }

    string dump(int indent = 0) const;
    static bool parse(const string& text, Json& out, string* err = nullptr);
};

inline string json_escape(const string& s) {
    string o = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
                else o += (char)c;
        }
    }
    o += "\"";
    return o;
}
