// fileio.h - UTF-8 dosya yardimcilari
#pragma once
#include "util.h"

FILE* fopen_u8(const string& path, const string& mode);
bool file_exists(const string& path);
bool read_text_file(const string& path, string& out);
bool write_text_file(const string& path, const string& data);
bool make_dirs(const string& path);
