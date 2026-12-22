// image.cpp
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"
#include "image.h"

bool image_load(const string& path, Image& out) {
    int w = 0, h = 0, comp = 0;
    stbi_set_flip_vertically_on_load(0);
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &comp, 4);
    if (!data) {
        fprintf(stderr, "gorsel okunamadi: %s (%s)\n", path.c_str(), stbi_failure_reason());
        return false;
    }
    out.init(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned char* s = data + ((size_t)y * w + x) * 4;
            // stb RGBA yukler; biz0xAARRGGBB sakliyoruz (bellekte B,G,R,A sirasi)
            out.at(x, y) = ((u32)s[3] << 24) | ((u32)s[0] << 16) | ((u32)s[1] << 8) | s[2];
        }
    stbi_image_free(data);
    return true;
}

static void to_rgba(const Image& img, vector<u8>& buf) {
    buf.resize((size_t)img.w * img.h * 4);
    for (int y = 0; y < img.h; y++)
        for (int x = 0; x < img.w; x++) {
            u32 p = img.at(x, y);
            u8* d = &buf[((size_t)y * img.w + x) * 4];
            d[0] = (u8)((p >> 16) & 0xFF);
            d[1] = (u8)((p >> 8) & 0xFF);
            d[2] = (u8)(p & 0xFF);
            d[3] = (u8)((p >> 24) & 0xFF);
        }
}

bool image_save_png(const string& path, const Image& img) {
    vector<u8> buf;
    to_rgba(img, buf);
    return stbi_write_png(path.c_str(), img.w, img.h, 4, buf.data(), img.w * 4) != 0;
}

bool image_save_bmp(const string& path, const Image& img) {
    //24bit BMP (ters satir sirasi gerekmez - stb BMP dikey cevirir)
    FILE* fp = fopen(path.c_str(), "wb");
    if (!fp) return false;
    int rowb = (img.w * 3 + 3) & ~3;
    int data_sz = rowb * img.h;
    int file_sz = 54 + data_sz;
    u8 hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (u8)(file_sz); hdr[3] = (u8)(file_sz >> 8); hdr[4] = (u8)(file_sz >> 16); hdr[5] = (u8)(file_sz >> 24);
    hdr[10] = 54;
    hdr[14] = 40;
    auto put32 = [&](int off, int v) { hdr[off] = (u8)v; hdr[off + 1] = (u8)(v >> 8); hdr[off + 2] = (u8)(v >> 16); hdr[off + 3] = (u8)(v >> 24); };
    put32(18, img.w);
    put32(22, img.h);
    hdr[26] = 1;
    hdr[28] = 24;
    put32(34, data_sz);
    fwrite(hdr, 1, 54, fp);
    vector<u8> row((size_t)rowb, 0);
    for (int y = img.h - 1; y >= 0; y--) {
        memset(row.data(), 0, row.size());
        for (int x = 0; x < img.w; x++) {
            u32 p = img.at(x, y);
            row[x * 3 + 0] = (u8)(p & 0xFF);
            row[x * 3 + 1] = (u8)((p >> 8) & 0xFF);
            row[x * 3 + 2] = (u8)((p >> 16) & 0xFF);
        }
        fwrite(row.data(), 1, row.size(), fp);
    }
    fclose(fp);
    return true;
}

static float maxf_f(float a, float b) { return a > b ? a : b; }

void image_cover(const Image& src, Image& dst) {
    if (src.w <= 0 || src.h <= 0) return;
    float scale = maxf_f((float)dst.w / src.w, (float)dst.h / src.h);
    float nw = src.w * scale, nh = src.h * scale;
    float ox = (dst.w - nw) * 0.5f, oy = (dst.h - nh) * 0.5f;
    Painter p;
    p.begin(dst);
    p.blit(src, ox, oy, nw, nh);
}
