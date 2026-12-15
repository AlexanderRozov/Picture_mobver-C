#include "picturemobver/pmv_thumbnail.h"
#include "stb_image.h"
#include "stb_image_write.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static void resize_rgba_bilinear(const unsigned char *source, int sw, int sh,
    unsigned char *target, int tw, int th)
{
    int y, x, c;
    for (y = 0; y < th; ++y) {
        double fy = ((double)y + 0.5) * sh / th - 0.5;
        int y0 = (int)fy;
        double wy = fy - y0;
        if (y0 < 0) { y0 = 0; wy = 0.0; }
        if (y0 >= sh - 1) { y0 = sh - 1; wy = 0.0; }
        for (x = 0; x < tw; ++x) {
            double fx = ((double)x + 0.5) * sw / tw - 0.5;
            int x0 = (int)fx;
            double wx = fx - x0;
            int x1, y1;
            if (x0 < 0) { x0 = 0; wx = 0.0; }
            if (x0 >= sw - 1) { x0 = sw - 1; wx = 0.0; }
            x1 = x0 + (x0 < sw - 1);
            y1 = y0 + (y0 < sh - 1);
            for (c = 0; c < 4; ++c) {
                double a = source[((size_t)y0 * sw + x0) * 4u + c];
                double b = source[((size_t)y0 * sw + x1) * 4u + c];
                double d = source[((size_t)y1 * sw + x0) * 4u + c];
                double e = source[((size_t)y1 * sw + x1) * 4u + c];
                double top = a + (b - a) * wx;
                double bottom = d + (e - d) * wx;
                target[((size_t)y * tw + x) * 4u + c] =
                    (unsigned char)(top + (bottom - top) * wy + 0.5);
            }
        }
    }
}


pmv_status pmv_thumbnail_load_rgba(const char *source_path, pmv_thumbnail_pixels *out_pixels)
{
    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char *pixels;
    size_t byte_length;

    if (!source_path || !source_path[0] || !out_pixels)
        return PMV_ERROR_INVALID_ARGUMENT;

    memset(out_pixels, 0, sizeof(*out_pixels));
    if (!stbi_info(source_path, &width, &height, &channels))
        return PMV_ERROR_IO;
    if (width <= 0 || height <= 0 || width > 10000 || height > 10000)
        return PMV_ERROR_LIMIT_EXCEEDED;
    if ((size_t)width > SIZE_MAX / 4u / (size_t)height)
        return PMV_ERROR_LIMIT_EXCEEDED;

    byte_length = (size_t)width * (size_t)height * 4u;
    pixels = stbi_load(source_path, &width, &height, &channels, STBI_rgb_alpha);
    if (!pixels)
        return PMV_ERROR_IO;

    out_pixels->struct_size = (uint32_t)sizeof(*out_pixels);
    out_pixels->width = (uint32_t)width;
    out_pixels->height = (uint32_t)height;
    out_pixels->rgba = pixels;
    out_pixels->byte_length = byte_length;
    return PMV_OK;
}

void pmv_thumbnail_pixels_release(pmv_thumbnail_pixels *pixels)
{
    if (!pixels)
        return;
    if (pixels->rgba)
        stbi_image_free(pixels->rgba);
    memset(pixels, 0, sizeof(*pixels));
}

pmv_status pmv_thumbnail_render_file(void *user_data, const char *source_path,
    uint32_t max_width, uint32_t max_height, const char *output_png_path)
{
    int width = 0, height = 0, channels = 0, out_width, out_height;
    unsigned char *source, *output;
    size_t bytes;
    double scale = 1.0;
    (void)user_data;
    if (!source_path || !source_path[0] || !output_png_path ||
        !output_png_path[0] || !max_width || !max_height)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (!stbi_info(source_path, &width, &height, &channels))
        return PMV_ERROR_IO;
    if (width <= 0 || height <= 0 || width > 10000 || height > 10000)
        return PMV_ERROR_LIMIT_EXCEEDED;
    if ((double)max_width / width < scale) scale = (double)max_width / width;
    if ((double)max_height / height < scale) scale = (double)max_height / height;
    out_width = (int)(width * scale);
    out_height = (int)(height * scale);
    if (out_width < 1) out_width = 1;
    if (out_height < 1) out_height = 1;
    if ((size_t)out_width > SIZE_MAX / 4u / (size_t)out_height)
        return PMV_ERROR_LIMIT_EXCEEDED;
    bytes = (size_t)out_width * (size_t)out_height * 4u;
    source = stbi_load(source_path, &width, &height, &channels, STBI_rgb_alpha);
    if (!source) return PMV_ERROR_IO;
    output = (unsigned char *)malloc(bytes);
    if (!output) { stbi_image_free(source); return PMV_ERROR_OUT_OF_MEMORY; }
    resize_rgba_bilinear(source, width, height, output, out_width, out_height);
    if (!stbi_write_png(output_png_path, out_width, out_height, 4, output, out_width * 4)) {
        free(output);
        stbi_image_free(source);
        remove(output_png_path);
        return PMV_ERROR_IO;
    }
    free(output);
    stbi_image_free(source);
    return PMV_OK;
}
