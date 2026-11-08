// The game's controller button pictures (see gameicons.h).
//
// ControllerIcons.zip: a plain zip, each entry deflated. Each small picture (Controller_A.swatchbin
// and so on) is a "burG" 1.0.1 swatchbin: 0x53 bytes of header (its HCXT block at 0x28: the width
// and height, u16s, at 0x40 and 0x42; the format at 0x4F, 0xAD here: 32 bits a pixel, R G B A)
// then the pixels, as the Xbox One's GPU keeps them: 8 x 8 tiles, row by row, each tile's 64
// pixels in Z order (x's and y's bits interleaved, x's lowest).
#include "gameicons.h"

#include <windows.h>

#include <cstring>

namespace dronemode {
namespace {

// ---- inflate (RFC 1951) -------------------------------------------------------------------------
struct Bits {
    const uint8_t* p;
    size_t n, pos = 0;
    uint32_t buf = 0;
    int count = 0;
    bool bad = false;
    int need(int k) {
        while (count < k) {
            if (pos >= n) {
                bad = true;
                return 0;
            }
            buf |= static_cast<uint32_t>(p[pos++]) << count;
            count += 8;
        }
        const int v = static_cast<int>(buf & ((1u << k) - 1));
        buf >>= k;
        count -= k;
        return v;
    }
};

struct Huffman {
    short count[16];
    short symbol[288];
};

// Canonical codes from their lengths; false if there are more than the lengths allow.
bool build(Huffman* h, const uint8_t* length, int n) {
    std::memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; ++i) h->count[length[i]]++;
    if (h->count[0] == n) return true;
    int left = 1;
    for (int len = 1; len < 16; ++len) {
        left = (left << 1) - h->count[len];
        if (left < 0) return false;
    }
    short offs[16];
    offs[1] = 0;
    for (int len = 1; len < 15; ++len) offs[len + 1] = static_cast<short>(offs[len] + h->count[len]);
    for (int i = 0; i < n; ++i)
        if (length[i]) h->symbol[offs[length[i]]++] = static_cast<short>(i);
    return true;
}

int decode(Bits& b, const Huffman& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
        code |= b.need(1);
        const int count = h.count[len];
        if (code - count < first) return h.symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
        if (b.bad) return -1;
    }
    return -1;
}

const short kLenBase[29]  = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const short kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const short kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const short kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool codes(Bits& b, std::vector<uint8_t>& out, const Huffman& lengths, const Huffman& distances) {
    for (;;) {
        int sym = decode(b, lengths);
        if (sym < 0 || b.bad) return false;
        if (sym < 256) {
            out.push_back(static_cast<uint8_t>(sym));
            continue;
        }
        if (sym == 256) return true;
        sym -= 257;
        if (sym >= 29) return false;
        const int len = kLenBase[sym] + b.need(kLenExtra[sym]);
        const int ds  = decode(b, distances);
        if (ds < 0 || ds >= 30) return false;
        const size_t dist = static_cast<size_t>(kDistBase[ds] + b.need(kDistExtra[ds]));
        if (b.bad || dist > out.size()) return false;
        for (int i = 0; i < len; ++i) out.push_back(out[out.size() - dist]);
    }
}

bool inflate(const uint8_t* p, size_t n, std::vector<uint8_t>& out, size_t expected) {
    Bits b{p, n};
    out.clear();
    out.reserve(expected);
    int last;
    do {
        last       = b.need(1);
        const int type = b.need(2);
        if (b.bad) return false;
        if (type == 0) {   // stored
            b.buf = 0, b.count = 0;
            if (b.pos + 4 > n) return false;
            const unsigned len = p[b.pos] | p[b.pos + 1] << 8, nlen = p[b.pos + 2] | p[b.pos + 3] << 8;
            b.pos += 4;
            if (len != (~nlen & 0xFFFF) || b.pos + len > n) return false;
            out.insert(out.end(), p + b.pos, p + b.pos + len);
            b.pos += len;
        } else if (type == 1) {   // the fixed codes
            static Huffman fl, fd;
            static bool made = false;
            if (!made) {
                uint8_t len[288];
                int i = 0;
                for (; i < 144; ++i) len[i] = 8;
                for (; i < 256; ++i) len[i] = 9;
                for (; i < 280; ++i) len[i] = 7;
                for (; i < 288; ++i) len[i] = 8;
                build(&fl, len, 288);
                for (i = 0; i < 30; ++i) len[i] = 5;
                build(&fd, len, 30);
                made = true;
            }
            if (!codes(b, out, fl, fd)) return false;
        } else if (type == 2) {   // codes of its own
            const int nlen = b.need(5) + 257, ndist = b.need(5) + 1, ncode = b.need(4) + 4;
            if (b.bad || nlen > 286 || ndist > 30) return false;
            static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            uint8_t len[320] = {};
            for (int i = 0; i < ncode; ++i) len[order[i]] = static_cast<uint8_t>(b.need(3));
            Huffman lencode, distcode;
            if (b.bad || !build(&lencode, len, 19)) return false;
            int i = 0;
            while (i < nlen + ndist) {
                const int sym = decode(b, lencode);
                if (sym < 0) return false;
                if (sym < 16) {
                    len[i++] = static_cast<uint8_t>(sym);
                    continue;
                }
                uint8_t value = 0;
                int repeat;
                if (sym == 16) {
                    if (!i) return false;
                    value  = len[i - 1];
                    repeat = 3 + b.need(2);
                } else if (sym == 17)
                    repeat = 3 + b.need(3);
                else
                    repeat = 11 + b.need(7);
                if (b.bad || i + repeat > nlen + ndist) return false;
                while (repeat--) len[i++] = value;
            }
            if (!len[256] || !build(&lencode, len, nlen) || !build(&distcode, len + nlen, ndist)) return false;
            if (!codes(b, out, lencode, distcode)) return false;
        } else
            return false;
    } while (!last);
    return out.size() == expected;
}

// ---- the zip --------------------------------------------------------------------------------------
uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

bool read_file(const std::wstring& path, std::vector<uint8_t>& out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart > 22 && size.QuadPart < (64 << 20);
    if (ok) {
        out.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        ok = ReadFile(f, out.data(), static_cast<DWORD>(out.size()), &got, nullptr) && got == out.size();
    }
    CloseHandle(f);
    return ok;
}

// An entry's bytes, inflated.
bool zip_entry(const std::vector<uint8_t>& zip, const char* name, std::vector<uint8_t>& out) {
    const size_t n = zip.size(), name_len = std::strlen(name);
    size_t end = n - 22;
    while (end > 0 && u32(&zip[end]) != 0x06054B50 && n - end < 0x10000 + 22) --end;
    if (u32(&zip[end]) != 0x06054B50) return false;
    size_t at            = u32(&zip[end + 16]);
    const unsigned total = u16(&zip[end + 10]);
    for (unsigned k = 0; k < total; ++k) {
        if (at + 46 > n || u32(&zip[at]) != 0x02014B50) return false;
        const unsigned method = u16(&zip[at + 10]), nlen = u16(&zip[at + 28]);
        const size_t packed = u32(&zip[at + 20]), size = u32(&zip[at + 24]), local = u32(&zip[at + 42]);
        const size_t next = at + 46 + nlen + u16(&zip[at + 30]) + u16(&zip[at + 32]);
        if (nlen == name_len && at + 46 + nlen <= n && !std::memcmp(&zip[at + 46], name, nlen)) {
            if (local + 30 > n || u32(&zip[local]) != 0x04034B50) return false;
            const size_t data = local + 30 + u16(&zip[local + 26]) + u16(&zip[local + 28]);
            if (data + packed > n || size > (16 << 20)) return false;
            if (method == 0) {
                out.assign(zip.begin() + data, zip.begin() + data + size);
                return packed == size;
            }
            return method == 8 && inflate(&zip[data], packed, out, size);
        }
        at = next;
    }
    return false;
}

int morton8(int x, int y) {
    int r = 0;
    for (int i = 0; i < 3; ++i) r |= ((x >> i) & 1) << (2 * i) | ((y >> i) & 1) << (2 * i + 1);
    return r;
}

} // namespace

std::wstring icons_zip(const wchar_t* game_dir) {
    if (!game_dir || !*game_dir) return L"";
    std::wstring dir(game_dir);
    if (dir.back() != L'\\' && dir.back() != L'/') dir += L'\\';
    return dir + L"media\\ui\\textures\\data_bound\\ControllerIcons.zip";
}

bool zip_file(const std::wstring& zip_path, const char* name, std::vector<uint8_t>& out) {
    std::vector<uint8_t> zip;
    return read_file(zip_path, zip) && zip_entry(zip, name, out);
}

bool load_icon(const std::wstring& zip_path, const char* name, Icon* out) {
    static std::wstring cached_path;
    static std::vector<uint8_t> zip;
    if (zip_path != cached_path) {
        zip.clear();
        cached_path = zip_path;
        if (!read_file(zip_path, zip)) zip.clear();
    }
    std::vector<uint8_t> d;
    if (zip.empty() || !zip_entry(zip, name, d) || d.size() < 0x53 || std::memcmp(d.data(), "burG", 4) || std::memcmp(&d[0x28], "HCXT", 4))
        return false;
    const int w = u16(&d[0x40]), h = u16(&d[0x42]);
    if (d[0x4F] != 0xAD || w <= 0 || h <= 0 || w > 512 || h > 512) return false;
    const int tiles_across = (w + 7) / 8, tiles_down = (h + 7) / 8;
    if (d.size() < 0x53 + static_cast<size_t>(tiles_across) * tiles_down * 64 * 4) return false;
    const uint8_t* px = &d[0x53];
    out->width = w, out->height = h;
    out->pixels.assign(static_cast<size_t>(w) * h, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t* s = px + (static_cast<size_t>((y / 8) * tiles_across + x / 8) * 64 + morton8(x % 8, y % 8)) * 4;
            const uint32_t a = s[3];
            const uint32_t r = s[0] * a / 255, g = s[1] * a / 255, b = s[2] * a / 255;
            out->pixels[static_cast<size_t>(y) * w + x] = a << 24 | r << 16 | g << 8 | b;
        }
    return true;
}

} // namespace dronemode
