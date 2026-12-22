// image.h - PNG/JPG yukleme & PNG kayit (stb_image / stb_image_write)
#pragma once
#include "util.h"
#include "render.h"

bool image_load(const string& path, Image& out);            // RGB(A) -> RGBA Image
bool image_save_png(const string& path, const Image& img);
bool image_save_bmp(const string& path, const Image& img);
// kaynak gorseli cover seklinde hedefe (merkezli kirparak) — pencere gorunumleri icin
void image_cover(const Image& src, Image& dst);
