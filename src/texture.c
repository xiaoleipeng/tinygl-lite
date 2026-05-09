/*
 * Texture Manager
 *
 * Textures must be square power-of-2 (e.g. 32x32, 64x64, 256x256).
 * The actual resolution is determined at upload time and stored in GLImage.
 * Sampling parameters are computed per-texture in ZB_setTexture().
 */

#include "zgl.h"

static GLTexture* find_texture(GLContext* c, int h)
{
    GLTexture* t;

    t = c->shared_state.texture_hash_table[h % TEXTURE_HASH_TABLE_SIZE];
    while (t != NULL) {
        if (t->handle == h)
            return t;
        t = t->next;
    }
    return NULL;
}

static void free_texture(GLContext* c, int h)
{
    GLTexture *t, **ht;
    GLImage* im;
    int i;

    t = find_texture(c, h);
    if (t->prev == NULL) {
        ht = &c->shared_state.texture_hash_table
                  [t->handle % TEXTURE_HASH_TABLE_SIZE];
        *ht = t->next;
    } else {
        t->prev->next = t->next;
    }
    if (t->next != NULL)
        t->next->prev = t->prev;

    for (i = 0; i < MAX_TEXTURE_LEVELS; i++) {
        im = &t->images[i];
        if (im->pixmap != NULL)
            gl_free(im->pixmap);
    }

    gl_free(t);
}

GLTexture* alloc_texture(GLContext* c, int h)
{
    GLTexture *t, **ht;

    t = gl_zalloc(sizeof(GLTexture));

    ht = &c->shared_state.texture_hash_table[h % TEXTURE_HASH_TABLE_SIZE];

    t->next = *ht;
    t->prev = NULL;
    if (t->next != NULL)
        t->next->prev = t;
    *ht = t;

    t->handle = h;

    return t;
}

void glInitTextures(GLContext* c)
{
    /* textures */

    c->texture_2d_enabled = 0;
    c->current_texture = find_texture(c, 0);
}

void glGenTextures(int n, unsigned int* textures)
{
    GLContext* c = gl_get_context();
    int max, i;
    GLTexture* t;

    max = 0;
    for (i = 0; i < TEXTURE_HASH_TABLE_SIZE; i++) {
        t = c->shared_state.texture_hash_table[i];
        while (t != NULL) {
            if (t->handle > max)
                max = t->handle;
            t = t->next;
        }
    }
    for (i = 0; i < n; i++) {
        textures[i] = max + i + 1;
    }
}

void glDeleteTextures(int n, const unsigned int* textures)
{
    GLContext* c = gl_get_context();
    int i;
    GLTexture* t;

    for (i = 0; i < n; i++) {
        t = find_texture(c, textures[i]);
        if (t != NULL && t != 0) {
            if (t == c->current_texture) {
                glBindTexture(GL_TEXTURE_2D, 0);
            }
            free_texture(c, textures[i]);
        }
    }
}

void glopBindTexture(GLContext* c, GLParam* p)
{
    int target = p[1].i;
    int texture = p[2].i;
    GLTexture* t;

    assert(target == GL_TEXTURE_2D && texture >= 0);

    t = find_texture(c, texture);
    if (t == NULL) {
        t = alloc_texture(c, texture);
    }
    c->current_texture = t;
}

void glopTexImage2D(GLContext* c, GLParam* p)
{
    int target = p[1].i;
    int level = p[2].i;
    int components = p[3].i;
    int width = p[4].i;
    int height = p[5].i;
    int border = p[6].i;
    int format = p[7].i;
    int type = p[8].i;
    void* pixels = p[9].p;
    GLImage* im;
    unsigned char* pixels1 = NULL; /* resized or tight temporary */
    unsigned char* tightSrc = NULL; /* temporary buffer if source rows are stride-aligned */
    int do_free = 0;

    if (!(target == GL_TEXTURE_2D && level == 0 && border == 0 && (type == GL_UNSIGNED_BYTE) && ((components == 3 && format == GL_RGB) || (components == 4 && (format == GL_RGBA || format == GL_BGRA))))) {
        gl_fatal_error("glTexImage2D: combinaison of parameters not handled");
    }

    /* Round up to nearest power-of-2 square dimension */
    int max_dim = width > height ? width : height;
    int tex_dim = 1;
    while (tex_dim < max_dim)
        tex_dim <<= 1;

    /* If caller specified a row length (in pixels), rebuild a tight source buffer. */
    int src_row_pixels = (c->unpack_row_length > 0) ? c->unpack_row_length : width;
    int bytes_per_pixel = (components == 4) ? 4 : 3;
    int src_stride_bytes = src_row_pixels * bytes_per_pixel;
    const unsigned char* src_ptr = (const unsigned char*)pixels;
    if (src_stride_bytes != width * bytes_per_pixel) {
        tightSrc = (unsigned char*)gl_malloc(width * height * bytes_per_pixel);
        if (!tightSrc) {
            gl_fatal_error("glTexImage2D: OOM while creating tight buffer");
            return;
        }
        for (int y = 0; y < height; ++y) {
            memcpy(tightSrc + (size_t)y * width * bytes_per_pixel,
                src_ptr + (size_t)y * src_stride_bytes,
                (size_t)width * bytes_per_pixel);
        }
        src_ptr = tightSrc;
    }

    /* Resize to power-of-2 square if needed */
    if (width != tex_dim || height != tex_dim) {
        if (components == 4 && (format == GL_RGBA || format == GL_BGRA)) {
            pixels1 = gl_malloc(tex_dim * tex_dim * 4);
            gl_resizeImageNoInterpolateRGBA(pixels1, tex_dim, tex_dim, (unsigned char*)src_ptr, width, height);
        } else if (components == 3 && format == GL_RGB) {
            pixels1 = gl_malloc(tex_dim * tex_dim * 3);
            gl_resizeImageNoInterpolate(pixels1, tex_dim, tex_dim, (unsigned char*)src_ptr, width, height);
        }
        do_free = 1;
    } else {
        pixels1 = (unsigned char*)src_ptr;
    }

    im = &c->current_texture->images[level];
    im->xsize = tex_dim;
    im->ysize = tex_dim;
    if (im->pixmap != NULL)
        gl_free(im->pixmap);
#if TGL_FEATURE_RENDER_BITS == 24
    im->pixmap = gl_malloc(tex_dim * tex_dim * 3);
    if (im->pixmap) {
        if (components == 4 && format == GL_RGBA) {
            /* drop alpha in 24-bit internal mode */
            unsigned char* dst = (unsigned char*)im->pixmap;
            unsigned char* src = pixels1;
            int n = tex_dim * tex_dim;
            for (int i = 0; i < n; i++) {
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst += 3;
                src += 4;
            }
        } else {
            memcpy(im->pixmap, pixels1, tex_dim * tex_dim * 3);
        }
    }
#elif TGL_FEATURE_RENDER_BITS == 32
    im->pixmap = gl_malloc(tex_dim * tex_dim * 4);
    if (im->pixmap) {
        if (components == 4) {
            if (format == GL_RGBA) {
                gl_convertRGBA_to_8A8R8G8B((unsigned int*)im->pixmap, pixels1, tex_dim, tex_dim);
            } else if (format == GL_BGRA) {
                gl_convertBGRA_to_8A8R8G8B((unsigned int*)im->pixmap, pixels1, tex_dim, tex_dim);
            }
        } else {
            gl_convertRGB_to_8A8R8G8B((unsigned int*)im->pixmap, pixels1, tex_dim, tex_dim);
        }
    }
#elif TGL_FEATURE_RENDER_BITS == 16
    im->pixmap = gl_malloc(tex_dim * tex_dim * 2);
    if (im->pixmap) {
        if (components == 4 && format == GL_RGBA) {
            /* drop alpha for 16-bit internal */
            unsigned char* tmp = gl_malloc(tex_dim * tex_dim * 3);
            if (tmp) {
                unsigned char* dst = tmp;
                unsigned char* src = pixels1;
                int n = tex_dim * tex_dim;
                for (int i = 0; i < n; i++) {
                    dst[0] = src[0];
                    dst[1] = src[1];
                    dst[2] = src[2];
                    dst += 3;
                    src += 4;
                }
                gl_convertRGB_to_5R6G5B(im->pixmap, tmp, tex_dim, tex_dim);
                gl_free(tmp);
            }
        } else {
            gl_convertRGB_to_5R6G5B(im->pixmap, pixels1, tex_dim, tex_dim);
        }
    }
#else
#error TODO
#endif
    if (do_free)
        gl_free(pixels1);
    if (tightSrc)
        gl_free(tightSrc);
}

/* TODO: not all tests are done */
void glopTexEnv(GLContext* c, GLParam* p)
{
    int target = p[1].i;
    int pname = p[2].i;
    int param = p[3].i;

    if (target != GL_TEXTURE_ENV) {
    error:
        gl_fatal_error("glTexParameter: unsupported option");
    }

    if (pname != GL_TEXTURE_ENV_MODE)
        goto error;

    if (param != GL_DECAL)
        goto error;
}

/* TODO: not all tests are done */
void glopTexParameter(GLContext* c, GLParam* p)
{
    int target = p[1].i;
    int pname = p[2].i;
    int param = p[3].i;

    if (target != GL_TEXTURE_2D) {
    error:
        gl_fatal_error("glTexParameter: unsupported option");
    }

    switch (pname) {
    case GL_TEXTURE_WRAP_S:
    case GL_TEXTURE_WRAP_T:
        if (param != GL_REPEAT)
            goto error;
        break;
    }
}

void glopPixelStore(GLContext* c, GLParam* p)
{
    int pname = p[1].i;
    int param = p[2].i;

    switch (pname) {
    case GL_UNPACK_ALIGNMENT:
        /* Accept 1,2,4,8 like OpenGL; we currently only rely on 1 when set by caller. */
        c->unpack_alignment = param;
        break;
    case GL_UNPACK_ROW_LENGTH:
        /* In OpenGL this is specified in pixels, not bytes. 0 = use width. */
        c->unpack_row_length = param;
        break;
    default:
        gl_fatal_error("glPixelStore: unsupported option");
        break;
    }
}

/*
 * Extensions: upload indexed texture with ARGB palette. Internally expanded
 * to TinyGL's native texture format, resized to nearest power-of-2 square.
 */
void glTexImage2DIndexed(int target,
    int level,
    int width,
    int height,
    int border,
    const unsigned char* indices,
    int index_stride,
    const unsigned int* palette_rgba,
    int palette_count)
{
    GLContext* c = gl_get_context();

    if (!(target == GL_TEXTURE_2D && level == 0 && border == 0)) {
        gl_fatal_error("glTexImage2DIndexed: unsupported params");
        return;
    }
    if (!indices || !palette_rgba || palette_count <= 0) {
        gl_fatal_error("glTexImage2DIndexed: invalid pointers");
        return;
    }

    /* Round up to nearest power-of-2 square dimension */
    int max_dim = width > height ? width : height;
    int tex_dim = 1;
    while (tex_dim < max_dim)
        tex_dim <<= 1;

    GLImage* im = &c->current_texture->images[level];
    if (im->pixmap)
        gl_free(im->pixmap);

        /* Expand indexed + palette to native pixmap, then resize if needed */
#if TGL_FEATURE_RENDER_BITS == 32
    {
        unsigned int* tmp = (unsigned int*)gl_malloc((size_t)width * height * 4);
        if (!tmp)
            return;
        int src_stride = index_stride > 0 ? index_stride : width;
        for (int y = 0; y < height; ++y) {
            const unsigned char* row = indices + y * src_stride;
            for (int x = 0; x < width; ++x) {
                unsigned int idx = row[x];
                if ((int)idx >= palette_count)
                    idx = 0;
                tmp[(size_t)y * width + x] = palette_rgba[idx];
            }
        }
        if (width != tex_dim || height != tex_dim) {
            unsigned int* resized = (unsigned int*)gl_malloc(tex_dim * tex_dim * 4);
            if (!resized) {
                gl_free(tmp);
                return;
            }
            gl_resizeImageNoInterpolateRGBA((unsigned char*)resized, tex_dim, tex_dim, (unsigned char*)tmp, width, height);
            gl_free(tmp);
            im->pixmap = resized;
        } else {
            im->pixmap = tmp;
        }
        im->xsize = tex_dim;
        im->ysize = tex_dim;
    }
#elif TGL_FEATURE_RENDER_BITS == 24
    {
        unsigned char* tmp = (unsigned char*)gl_malloc((size_t)width * height * 3);
        if (!tmp)
            return;
        int src_stride = index_stride > 0 ? index_stride : width;
        unsigned char* dst = tmp;
        for (int y = 0; y < height; ++y) {
            const unsigned char* row = indices + y * src_stride;
            for (int x = 0; x < width; ++x) {
                unsigned int idx = row[x];
                if ((int)idx >= palette_count)
                    idx = 0;
                unsigned int argb = palette_rgba[idx];
                dst[0] = (unsigned char)((argb >> 16) & 0xFF);
                dst[1] = (unsigned char)((argb >> 8) & 0xFF);
                dst[2] = (unsigned char)(argb & 0xFF);
                dst += 3;
            }
        }
        if (width != tex_dim || height != tex_dim) {
            unsigned char* resized = (unsigned char*)gl_malloc(tex_dim * tex_dim * 3);
            if (!resized) {
                gl_free(tmp);
                return;
            }
            gl_resizeImageNoInterpolate(resized, tex_dim, tex_dim, tmp, width, height);
            gl_free(tmp);
            im->pixmap = resized;
        } else {
            im->pixmap = tmp;
        }
        im->xsize = tex_dim;
        im->ysize = tex_dim;
    }
#elif TGL_FEATURE_RENDER_BITS == 16
    {
        /* Build intermediate RGB888, resize, then convert to RGB565 */
        unsigned char* tmp_rgb = (unsigned char*)gl_malloc((size_t)width * height * 3);
        if (!tmp_rgb)
            return;
        int src_stride = index_stride > 0 ? index_stride : width;
        unsigned char* dst = tmp_rgb;
        for (int y = 0; y < height; ++y) {
            const unsigned char* row = indices + y * src_stride;
            for (int x = 0; x < width; ++x) {
                unsigned int idx = row[x];
                if ((int)idx >= palette_count)
                    idx = 0;
                unsigned int argb = palette_rgba[idx];
                dst[0] = (unsigned char)((argb >> 16) & 0xFF);
                dst[1] = (unsigned char)((argb >> 8) & 0xFF);
                dst[2] = (unsigned char)(argb & 0xFF);
                dst += 3;
            }
        }
        unsigned char* resized_rgb;
        if (width != tex_dim || height != tex_dim) {
            resized_rgb = (unsigned char*)gl_malloc(tex_dim * tex_dim * 3);
            if (!resized_rgb) {
                gl_free(tmp_rgb);
                return;
            }
            gl_resizeImageNoInterpolate(resized_rgb, tex_dim, tex_dim, tmp_rgb, width, height);
            gl_free(tmp_rgb);
        } else {
            resized_rgb = tmp_rgb;
        }
        im->pixmap = gl_malloc(tex_dim * tex_dim * 2);
        if (!im->pixmap) {
            gl_free(resized_rgb);
            return;
        }
        gl_convertRGB_to_5R6G5B((unsigned short*)im->pixmap, resized_rgb, tex_dim, tex_dim);
        gl_free(resized_rgb);
        im->xsize = tex_dim;
        im->ysize = tex_dim;
    }
#else
#error TODO: Unsupported TGL_FEATURE_RENDER_BITS for indexed upload
#endif
}
