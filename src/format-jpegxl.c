/*
MIT License

Copyright (c) 2023-2026 Andre Seidelt <superilu@yahoo.com>

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
#include "main.h"
#include "util.h"
#include "format-jpegxl.h"

#include "jxl.h"

static void on_error(void* user, jxl_severity sev, const char* msg) {
    (void)user;
    DEBUGF("jxl: ERROR: %s\n", msg);
}

static void* alloc_cb(void* user, void* ctx, size_t size) {
    (void)user;
    (void)ctx;

    DEBUGF("jxl: alloc(%lu)\n", size);

    return malloc(size);
}

static void free_cb(void* user, void* ctx, void* ptr) {
    (void)user;
    (void)ctx;
    free(ptr);
}

/**
 * @brief load from file system
 *
 * @param filename the name of the file
 * @param pal pallette (is ignored)
 * @return BITMAP* or NULL if loading fails
 */
BITMAP* load_jxl(AL_CONST char* filename, RGB* pal) {
    uint8_t* buffer;
    size_t size;

    DEBUGF("trying %s\n", filename);

    if (!ut_read_file(filename, (void**)&buffer, &size)) {
        return NULL;
    }

    DEBUGF("loaded %p, size %ld\n", buffer, size);

    jxl_ctx* ctx = jxl_ctx_new(alloc_cb, free_cb, on_error, NULL);
    if (!ctx) {
        free(buffer);
        return NULL;
    }
    jxl_ctx_set_srgb_output(ctx, 0);
    jxl_ctx_set_bgr(ctx, 0);

    jxl_doc* doc = jxl_doc_open(ctx, buffer, size); /* data must outlive doc */
    DEBUGF("open=%p\n", doc);
    if (!doc) {
        jxl_ctx_free(ctx);
        free(buffer);
        return NULL;
    }
    jxl_image* img = jxl_frame_render(doc, 0, JXLDEC_FORMAT_RGBA32);
    DEBUGF("img=%p\n", img);
    if (!img) {
        jxl_doc_close(doc);
        jxl_ctx_free(ctx);
        free(buffer);
        return NULL;
    }

    DEBUGF("image size %dx%d, stride=%d\n", img->width, img->height, img->stride);

    BITMAP* bm = create_bitmap_ex(32, img->width, img->height);
    DEBUGF("bm=%p\n", bm);
    if (!bm) {
        jxl_image_destroy(ctx, img);
        jxl_doc_close(doc);
        jxl_ctx_free(ctx);
        free(buffer);
        return NULL;
    }

    // copy RGBA data in BITMAP
    for (int y = 0; y < img->height; y++) {
        unsigned int yIdx = y * img->stride;
        for (int x = 0; x < img->width; x++) {
            unsigned int xIdx = x * 4;
            bm->line[y][xIdx + _rgb_r_shift_32 / 8] = img->data[0 + yIdx + xIdx];
            bm->line[y][xIdx + _rgb_g_shift_32 / 8] = img->data[1 + yIdx + xIdx];
            bm->line[y][xIdx + _rgb_b_shift_32 / 8] = img->data[2 + yIdx + xIdx];
            bm->line[y][xIdx + _rgb_a_shift_32 / 8] = img->data[3 + yIdx + xIdx];
        }
    }

    jxl_image_destroy(ctx, img);
    jxl_doc_close(doc);
    jxl_ctx_free(ctx);
    free(buffer);

    return bm;
}
