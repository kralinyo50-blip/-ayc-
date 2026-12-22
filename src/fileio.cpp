// fileio.cpp
#include "fileio.h"
#include <sys/stat.h>
#include <sys/types.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <string>
using std::wstring;
static wstring u8_to_wide(const string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
FILE* fopen_u8(const string& path, const string& mode) {
    return _wfopen(u8_to_wide(path).c_str(), u8_to_wide(mode).c_str());
}
bool file_exists(const string& path) {
    DWORD a = GetFileAttributesW(u8_to_wide(path).c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
bool make_dirs(const string& path) {
    // basit: her seviyeyi olustur
    string cur;
    for (size_t i = 0; i < path.size(); i++) {
        char c = path[i];
        cur += c;
        if ((c == '/' || c == '\\') && i > 0 && i + 1 < path.size()) {
            CreateDirectoryW(u8_to_wide(cur).c_str(), nullptr);
        }
    }
    CreateDirectoryW(u8_to_wide(path).c_str(), nullptr);
    return true;
}
#else
FILE* fopen_u8(const string& path, const string& mode) { return fopen(path.c_str(), mode.c_str()); }
bool file_exists(const string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
bool make_dirs(const string& path) {
    string cur;
    for (size_t i = 0; i < path.size(); i++) {
        char c = path[i];
        cur += c;
        if (c == '/' && i > 0) mkdir(cur.c_str(), 0755);
    }
    mkdir(path.c_str(), 0755);
    return true;
}
#endif

bool read_text_file(const string& path, string& out) {
    FILE* fp = fopen_u8(path, "rb");
    if (!fp) return false;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz < 0) { fclose(fp); return false; }
    out.resize((size_t)sz);
    size_t rd = fread(out.data(), 1, (size_t)sz, fp);
    fclose(fp);
    return rd == (size_t)sz;
}
bool write_text_file(const string& path, const string& data) {
    FILE* fp = fopen_u8(path, "wb");
    if (!fp) return false;
    size_t wr = fwrite(data.data(), 1, data.size(), fp);
    fclose(fp);
    return wr == data.size();
}
