// json.cpp
#include "json.h"

static void dump_impl(const Json& j, string& o, int indent, int level) {
    auto pad = [&](int lv) { if (indent) for (int i = 0; i < lv * indent; i++) o += ' '; };
    auto nl = [&]() { if (indent) o += '\n'; };
    switch (j.type) {
        case Json::NUL: o += "null"; break;
        case Json::BOOL: o += j.b ? "true" : "false"; break;
        case Json::NUM: {
            double v = j.num;
            if (v == (double)(long long)v && std::fabs(v) < 1e15) o += std::to_string((long long)v);
            else {
                char buf[64]; snprintf(buf, sizeof buf, "%.10g", v); o += buf;
            }
            break;
        }
        case Json::STR: o += json_escape(j.str); break;
        case Json::ARR: {
            if (j.arr.empty()) { o += "[]"; break; }
            o += "["; nl();
            for (size_t i = 0; i < j.arr.size(); i++) {
                pad(level + 1); dump_impl(j.arr[i], o, indent, level + 1);
                if (i + 1 < j.arr.size()) o += ",";
                nl();
            }
            pad(level); o += "]";
            break;
        }
        case Json::OBJ: {
            if (j.obj.empty()) { o += "{}"; break; }
            o += "{"; nl();
            for (size_t i = 0; i < j.obj.size(); i++) {
                pad(level + 1); o += json_escape(j.obj[i].first); o += indent ? ": " : ":";
                dump_impl(j.obj[i].second, o, indent, level + 1);
                if (i + 1 < j.obj.size()) o += ",";
                nl();
            }
            pad(level); o += "}";
            break;
        }
    }
}
string Json::dump(int indent) const {
    string o; dump_impl(*this, o, indent, 0); return o;
}

namespace {
struct Parser {
    const char* s; size_t n, i = 0; string err;
    explicit Parser(const string& t) : s(t.data()), n(t.size()) {}
    void ws() { while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) i++; }
    bool lit(const char* w) {
        size_t l = strlen(w);
        if (i + l <= n && memcmp(s + i, w, l) == 0) { i += l; return true; }
        return false;
    }
    bool parse_value(Json& out) {
        ws();
        if (i >= n) { err = "beklenmeyen son"; return false; }
        char c = s[i];
        if (c == '{') return parse_obj(out);
        if (c == '[') return parse_arr(out);
        if (c == '"') { out.type = Json::STR; return parse_str(out.str); }
        if (c == 't') { if (lit("true")) { out = Json::make_bool(true); return true; } err = "true?"; return false; }
        if (c == 'f') { if (lit("false")) { out = Json::make_bool(false); return true; } err = "false?"; return false; }
        if (c == 'n') { if (lit("null")) { out = Json(); return true; } err = "null?"; return false; }
        return parse_num(out);
    }
    bool parse_str(string& out) {
        if (i >= n || s[i] != '"') { err = "tirnak"; return false; }
        i++; out.clear();
        while (i < n && s[i] != '"') {
            char c = s[i];
            if (c == '\\') {
                i++;
                if (i >= n) break;
                char e = s[i++];
                switch (e) {
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'u': {
                        if (i + 4 > n) { err = "unicode"; return false; }
                        unsigned cp = 0;
                        for (int k = 0; k < 4; k++) {
                            char h = s[i + k];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                            else { err = "unicode hex"; return false; }
                        }
                        i += 4;
                        // basit UTF-8 uretimi (BMP)
                        if (cp < 0x80) out += (char)cp;
                        else if (cp < 0x800) {
                            out += (char)(0xC0 | (cp >> 6));
                            out += (char)(0x80 | (cp & 0x3F));
                        } else {
                            out += (char)(0xE0 | (cp >> 12));
                            out += (char)(0x80 | ((cp >> 6) & 0x3F));
                            out += (char)(0x80 | (cp & 0x3F));
                        }
                        break;
                    }
                    default: err = "kacis"; return false;
                }
            } else {
                out += c;
                i++;
            }
        }
        if (i >= n) { err = "tirnak kapanmadi"; return false; }
        i++;
        return true;
    }
    bool parse_num(Json& out) {
        size_t start = i;
        if (i < n && (s[i] == '-' || s[i] == '+')) i++;
        while (i < n && (isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == 'e' || s[i] == 'E' || s[i] == '-' || s[i] == '+')) i++;
        if (i == start) { err = "sayi"; return false; }
        out.type = Json::NUM;
        out.num = strtod(string(s + start, i - start).c_str(), nullptr);
        return true;
    }
    bool parse_arr(Json& out) {
        i++; // [
        out = Json::make_arr();
        ws();
        if (i < n && s[i] == ']') { i++; return true; }
        while (true) {
            Json v;
            if (!parse_value(v)) return false;
            out.arr.push_back(std::move(v));
            ws();
            if (i < n && s[i] == ',') { i++; continue; }
            if (i < n && s[i] == ']') { i++; return true; }
            err = "dizi"; return false;
        }
    }
    bool parse_obj(Json& out) {
        i++; // {
        out = Json::make_obj();
        ws();
        if (i < n && s[i] == '}') { i++; return true; }
        while (true) {
            ws();
            string key;
            if (!parse_str(key)) return false;
            ws();
            if (i >= n || s[i] != ':') { err = "iki nokta"; return false; }
            i++;
            Json v;
            if (!parse_value(v)) return false;
            out.obj.push_back({std::move(key), std::move(v)});
            ws();
            if (i < n && s[i] == ',') { i++; continue; }
            if (i < n && s[i] == '}') { i++; return true; }
            err = "nesne"; return false;
        }
    }
};
} // namespace

bool Json::parse(const string& text, Json& out, string* errp) {
    Parser p(text);
    if (!p.parse_value(out)) {
        if (errp) *errp = p.err + " @" + std::to_string(p.i);
        return false;
    }
    p.ws();
    if (p.i != p.n) {
        if (errp) *errp = "fazla veri @" + std::to_string(p.i);
        return false;
    }
    return true;
}
