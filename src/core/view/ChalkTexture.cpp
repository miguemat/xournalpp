#include "ChalkTexture.h"

#include <algorithm>  // for clamp
#include <cmath>      // for floor
#include <cstdint>    // for uint32_t
#include <mutex>      // for call_once

namespace xoj::view {

namespace {
constexpr int SIZE = 256;  ///< the texture repeats every SIZE pixels

/// A pseudo-random value in [0, 1] for a cell of a grid of `period` cells (repeating)
auto hash(int x, int y, int period, uint32_t seed) -> double {
    x = ((x % period) + period) % period;
    y = ((y % period) + period) % period;
    uint32_t h = static_cast<uint32_t>(x) * 374761393U + static_cast<uint32_t>(y) * 668265263U + seed * 2246822519U;
    h = (h ^ (h >> 13)) * 1274126177U;
    h ^= h >> 16;
    return static_cast<double>(h & 0xffffff) / static_cast<double>(0xffffff);
}

/// Smooth noise with cells of `cell` pixels, repeating every SIZE pixels
auto valueNoise(double x, double y, int cell, uint32_t seed) -> double {
    const int period = SIZE / cell;
    const double gx = x / cell, gy = y / cell;
    const int x0 = static_cast<int>(std::floor(gx)), y0 = static_cast<int>(std::floor(gy));
    double tx = gx - x0, ty = gy - y0;
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    const double a = hash(x0, y0, period, seed), b = hash(x0 + 1, y0, period, seed);
    const double c = hash(x0, y0 + 1, period, seed), d = hash(x0 + 1, y0 + 1, period, seed);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}

cairo_surface_t* texture = nullptr;
std::once_flag textureOnce;

void makeTexture() {
    texture = cairo_image_surface_create(CAIRO_FORMAT_A8, SIZE, SIZE);
    cairo_surface_flush(texture);
    unsigned char* data = cairo_image_surface_get_data(texture);
    const int stride = cairo_image_surface_get_stride(texture);
    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            // The bumps of the board (large), the chalk dust (medium) and the fine grain (small)
            const double v = 0.30 * valueNoise(x, y, 16, 1) + 0.40 * valueNoise(x, y, 4, 2) +
                             0.30 * valueNoise(x, y, 2, 3);
            // Most of it is covered (thin lines stay continuous); the low places of the board stay empty
            double alpha = std::clamp((v - 0.26) / 0.16, 0.0, 1.0);
            // Specks of dust where the chalk barely touches
            if (hash(x, y, SIZE, 7) < 0.06) {
                alpha *= 0.35;
            }
            data[y * stride + x] = static_cast<unsigned char>(std::lround(alpha * 0.96 * 255));
        }
    }
    cairo_surface_mark_dirty(texture);
}
}  // namespace

auto createChalkMask() -> cairo_pattern_t* {
    std::call_once(textureOnce, makeTexture);
    cairo_pattern_t* p = cairo_pattern_create_for_surface(texture);
    cairo_pattern_set_extend(p, CAIRO_EXTEND_REPEAT);
    cairo_pattern_set_filter(p, CAIRO_FILTER_GOOD);
    cairo_matrix_t m;
    cairo_matrix_init_scale(&m, 1.0 / CHALK_GRAIN, 1.0 / CHALK_GRAIN);
    cairo_pattern_set_matrix(p, &m);
    return p;
}

}  // namespace xoj::view
