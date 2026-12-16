// WP-02C: the embedded F1 framing previews decode with the overlay's own PNG decoder, have the
// size the panel lays out (16:9, 384x216), and actually show the two framings: Original keeps
// black bars above and below an exact 2.40:1 band; Vert+ fills the whole 16:9 frame.
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "../gpu/shim/ps4_framing_preview.h"
#include "../gpu/shim/ps4_png.h"

namespace {
// Rows whose mean luminance is above a dark threshold (the game's bars are pure black).
int LitRows(const Ps4Png::Image& image, int& first, int& last) {
    first = -1;
    last = -1;
    int lit = 0;
    for (int y = 0; y < image.height; ++y) {
        long sum = 0;
        for (int x = 0; x < image.width; ++x) {
            const unsigned char* p = &image.rgba[size_t(y * image.width + x) * 4];
            sum += p[0] + p[1] + p[2];
        }
        if (sum / (image.width * 3) > 4) {
            if (first < 0) first = y;
            last = y;
            ++lit;
        }
    }
    return lit;
}
} // namespace

int main() {
    using namespace Ps4FramingPreview;
    Ps4Png::Image original, vertplus;
    assert(Ps4Png::DecodeRgba(kOriginal, kOriginalSize, original));
    assert(Ps4Png::DecodeRgba(kVertPlus, kVertPlusSize, vertplus));
    for (const Ps4Png::Image* image : {&original, &vertplus}) {
        assert(image->width == kWidth && image->height == kHeight);
        assert(image->rgba.size() == size_t(kWidth) * kHeight * 4);
    }
    int first = 0, last = 0;
    const int band = LitRows(original, first, last);
    // 384 / 2.40 = 160 rows of picture, centred: 28 black rows above and below (+-2 for scaling).
    assert(band >= 156 && band <= 164);
    assert(first >= 24 && first <= 32 && last >= 183 && last <= 191);
    const int full = LitRows(vertplus, first, last);
    assert(full >= kHeight - 2 && first <= 1 && last >= kHeight - 2);
    std::printf("framing-preview test: ok (band %d rows, full %d rows)\n", band, full);
    return 0;
}
