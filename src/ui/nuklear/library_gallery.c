#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "nuklear.h"
#include "stb_image.h"
#include "library_gallery.h"

#define PMV_GALLERY_TEXTURE_LIMIT 256
#define PMV_GALLERY_PAGE_SIZE 100

typedef struct pmv_gallery_texture {
    char *path;
    GLuint texture;
    int width;
    int height;
} pmv_gallery_texture;

static pmv_gallery_texture g_textures[PMV_GALLERY_TEXTURE_LIMIT];
static size_t g_texture_count;
static size_t g_page_index;

static char *duplicate_string(const char *value)
{
    size_t length;
    char *copy;
    if (!value)
        return NULL;
    length = strlen(value) + 1;
    copy = (char *)malloc(length);
    if (copy)
        memcpy(copy, value, length);
    return copy;
}

static pmv_gallery_texture *find_texture(const char *path)
{
    size_t i;
    for (i = 0; i < g_texture_count; ++i) {
        if (strcmp(g_textures[i].path, path) == 0)
            return &g_textures[i];
    }
    return NULL;
}

static pmv_gallery_texture *load_texture(const char *path)
{
    pmv_gallery_texture *entry;
    unsigned char *pixels;
    int width = 0;
    int height = 0;
    int channels = 0;

    if (!path || !path[0])
        return NULL;

    entry = find_texture(path);
    if (entry)
        return entry;
    if (g_texture_count >= PMV_GALLERY_TEXTURE_LIMIT)
        return NULL;

    pixels = stbi_load(path, &width, &height, &channels, STBI_rgb_alpha);
    if (!pixels || width <= 0 || height <= 0) {
        if (pixels)
            stbi_image_free(pixels);
        return NULL;
    }

    entry = &g_textures[g_texture_count];
    memset(entry, 0, sizeof(*entry));
    entry->path = duplicate_string(path);
    if (!entry->path) {
        stbi_image_free(pixels);
        return NULL;
    }

    glGenTextures(1, &entry->texture);
    glBindTexture(GL_TEXTURE_2D, entry->texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
        GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
    stbi_image_free(pixels);

    entry->width = width;
    entry->height = height;
    ++g_texture_count;
    return entry;
}

void pmv_library_gallery_reset(void)
{
    size_t i;
    for (i = 0; i < g_texture_count; ++i) {
        if (g_textures[i].texture)
            glDeleteTextures(1, &g_textures[i].texture);
        free(g_textures[i].path);
        memset(&g_textures[i], 0, sizeof(g_textures[i]));
    }
    g_texture_count = 0;
    g_page_index = 0;
}

static struct nk_image make_image(GLuint texture, unsigned short width, unsigned short height)
{
    struct nk_image image = nk_image_id((int)texture);
    image.w = width;
    image.h = height;
    return image;
}

void pmv_library_gallery_draw(struct nk_context *context,
    const pmv_desktop_library_item *items, size_t count, int *selected_index)
{
    size_t i;
    size_t columns = 5;
    size_t page_start;
    size_t page_end;
    size_t page_count;
    char count_text[96];

    if (!context || !selected_index)
        return;

    if (!count || !items) {
        *selected_index = -1;
        g_page_index = 0;
        nk_layout_row_dynamic(context, 24, 1);
        nk_label(context, "0 images", NK_TEXT_LEFT);
        nk_layout_row_dynamic(context, 100, 1);
        nk_label_colored(context, "Choose a folder and scan it to load images.",
            NK_TEXT_LEFT, nk_rgb(139, 151, 171));
        return;
    }

    if (g_page_index >= count)
        g_page_index = ((count - 1) / PMV_GALLERY_PAGE_SIZE) * PMV_GALLERY_PAGE_SIZE;
    if (*selected_index < 0 || (size_t)*selected_index >= count)
        *selected_index = (int)g_page_index;

    page_start = g_page_index;
    page_end = page_start + PMV_GALLERY_PAGE_SIZE;
    if (page_end > count)
        page_end = count;
    page_count = page_end - page_start;

    (void)snprintf(count_text, sizeof(count_text), "%llu images",
        (unsigned long long)count);
    nk_layout_row_dynamic(context, 24, 1);
    nk_label(context, count_text, NK_TEXT_LEFT);

    nk_layout_row_dynamic(context, 32, 3);
    if (nk_button_label(context, "Previous") && g_page_index > 0) {
        size_t next_page = g_page_index >= PMV_GALLERY_PAGE_SIZE ?
            g_page_index - PMV_GALLERY_PAGE_SIZE : 0;
        pmv_library_gallery_reset();
        g_page_index = next_page;
        *selected_index = (int)g_page_index;
    }
    {
        char page_text[64];
        (void)snprintf(page_text, sizeof(page_text), "Page %llu / %llu",
            (unsigned long long)(g_page_index / PMV_GALLERY_PAGE_SIZE + 1),
            (unsigned long long)((count + PMV_GALLERY_PAGE_SIZE - 1) / PMV_GALLERY_PAGE_SIZE));
        nk_label(context, page_text, NK_TEXT_CENTERED);
    }
    if (nk_button_label(context, "Next") && page_end < count) {
        size_t next_page = g_page_index + PMV_GALLERY_PAGE_SIZE;
        pmv_library_gallery_reset();
        g_page_index = next_page;
        *selected_index = (int)g_page_index;
    }

    if (nk_group_begin(context, "LibraryThumbnails", (nk_flags)NK_WINDOW_BORDER)) {
        for (i = 0; i < page_count; ++i) {
            size_t item_index = page_start + i;
            if (i % columns == 0)
                nk_layout_row_dynamic(context, 132, (int)columns);

            {
                pmv_gallery_texture *texture = load_texture(items[item_index].thumbnail_path);
                if (texture) {
                    float scale_x = 112.0f / (float)texture->width;
                    float scale_y = 104.0f / (float)texture->height;
                    float scale = scale_x < scale_y ? scale_x : scale_y;
                    unsigned short image_width = (unsigned short)((float)texture->width * scale);
                    unsigned short image_height = (unsigned short)((float)texture->height * scale);
                    struct nk_image image = make_image(texture->texture, image_width, image_height);
                    if (nk_button_image(context, image))
                        *selected_index = (int)item_index;
                } else {
                    if (nk_button_label(context, "Preview unavailable"))
                        *selected_index = (int)item_index;
                }
            }
        }
        nk_group_end(context);
    }

    if (*selected_index >= 0 && (size_t)*selected_index < count) {
        const pmv_desktop_library_item *selected = &items[*selected_index];
        pmv_gallery_texture *texture = load_texture(selected->thumbnail_path);
        nk_layout_row_dynamic(context, 24, 1);
        nk_label(context, selected->file_path, NK_TEXT_LEFT);
        if (texture) {
            float scale_x = 720.0f / (float)texture->width;
            float scale_y = 520.0f / (float)texture->height;
            float scale = scale_x < scale_y ? scale_x : scale_y;
            unsigned short preview_width = (unsigned short)((float)texture->width * scale);
            unsigned short preview_height = (unsigned short)((float)texture->height * scale);
            nk_layout_row_dynamic(context, (float)preview_height + 8.0f, 1);
            nk_image(context, make_image(texture->texture, preview_width, preview_height));
        }
    }
}
