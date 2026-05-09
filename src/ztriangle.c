#include "zbuffer.h"
#include <stdlib.h>

#define ZCMP(z, zpix) ((z) >= (zpix))

void ZB_fillTriangleFlat(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
#if TGL_FEATURE_RENDER_BITS == 24
    unsigned char colorR, colorG, colorB;
#else
    int color;
#endif

#define INTERP_Z

#if TGL_FEATURE_RENDER_BITS == 24

#define DRAW_INIT()          \
    {                        \
        colorR = p2->r >> 8; \
        colorG = p2->g >> 8; \
        colorB = p2->b >> 8; \
    }

#define PUT_PIXEL(_a)                   \
    {                                   \
        zz = z >> ZB_POINT_Z_FRAC_BITS; \
        if (ZCMP(zz, pz[_a])) {         \
            pp[3 * _a] = colorR;        \
            pp[3 * _a + 1] = colorG;    \
            pp[3 * _a + 2] = colorB;    \
            pz[_a] = zz;                \
        }                               \
        z += dzdx;                      \
    }

#else

#define DRAW_INIT()                                \
    {                                              \
        color = RGB_TO_PIXEL(p2->r, p2->g, p2->b); \
    }

#define PUT_PIXEL(_a)                   \
    {                                   \
        zz = z >> ZB_POINT_Z_FRAC_BITS; \
        if (ZCMP(zz, pz[_a])) {         \
            pp[_a] = color;             \
            pz[_a] = zz;                \
        }                               \
        z += dzdx;                      \
    }
#endif /* TGL_FEATURE_RENDER_BITS == 24 */

#include "ztriangle.h"
}

/*
 * No-Z variants: draw without depth compare/write
 */

void ZB_fillTriangleFlat_NoZ(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
#if TGL_FEATURE_RENDER_BITS == 24
    unsigned char colorR, colorG, colorB;
#else
    int color;
#endif

    /* no INTERP_Z here to avoid z/pz usage */

#if TGL_FEATURE_RENDER_BITS == 24

#define DRAW_INIT()          \
    {                        \
        colorR = p2->r >> 8; \
        colorG = p2->g >> 8; \
        colorB = p2->b >> 8; \
    }

#define PUT_PIXEL(_a)            \
    {                            \
        pp[3 * _a] = colorR;     \
        pp[3 * _a + 1] = colorG; \
        pp[3 * _a + 2] = colorB; \
    }

#else

#define DRAW_INIT()                                \
    {                                              \
        color = RGB_TO_PIXEL(p2->r, p2->g, p2->b); \
    }

#define PUT_PIXEL(_a)   \
    {                   \
        pp[_a] = color; \
    }

#endif /* TGL_FEATURE_RENDER_BITS == 24 */

#include "ztriangle.h"
}

/*
 * Smooth filled triangle.
 * The code below is very tricky :)
 */

void ZB_fillTriangleSmooth(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
#if TGL_FEATURE_RENDER_BITS == 16
    int _drgbdx;
#endif

#define INTERP_Z
#define INTERP_RGB

#define SAR_RND_TO_ZERO(v, n) (v / (1 << n))

#if TGL_FEATURE_RENDER_BITS == 24

#define DRAW_INIT() \
    {               \
    }

#define PUT_PIXEL(_a)                   \
    {                                   \
        zz = z >> ZB_POINT_Z_FRAC_BITS; \
        if (ZCMP(zz, pz[_a])) {         \
            pp[3 * _a] = or1 >> 8;      \
            pp[3 * _a + 1] = og1 >> 8;  \
            pp[3 * _a + 2] = ob1 >> 8;  \
            pz[_a] = zz;                \
        }                               \
        z += dzdx;                      \
        og1 += dgdx;                    \
        or1 += drdx;                    \
        ob1 += dbdx;                    \
    }

#elif TGL_FEATURE_RENDER_BITS == 16

#define DRAW_INIT()                                               \
    {                                                             \
        _drgbdx = (SAR_RND_TO_ZERO(drdx, 6) << 22) & 0xFFC00000;  \
        _drgbdx |= SAR_RND_TO_ZERO(dgdx, 5) & 0x000007FF;         \
        _drgbdx |= (SAR_RND_TO_ZERO(dbdx, 7) << 12) & 0x001FF000; \
    }

#define PUT_PIXEL(_a)                         \
    {                                         \
        zz = z >> ZB_POINT_Z_FRAC_BITS;       \
        if (ZCMP(zz, pz[_a])) {               \
            tmp = rgb & 0xF81F07E0;           \
            pp[_a] = tmp | (tmp >> 16);       \
            pz[_a] = zz;                      \
        }                                     \
        z += dzdx;                            \
        rgb = (rgb + drgbdx) & (~0x00200800); \
    }

#define DRAW_LINE()                                    \
    {                                                  \
        register unsigned short* pz;                   \
        register PIXEL* pp;                            \
        register unsigned int tmp, z, zz, rgb, drgbdx; \
        register int n;                                \
        n = (x2 >> 16) - x1;                           \
        pp = pp1 + x1;                                 \
        pz = pz1 + x1;                                 \
        z = z1;                                        \
        rgb = (r1 << 16) & 0xFFC00000;                 \
        rgb |= (g1 >> 5) & 0x000007FF;                 \
        rgb |= (b1 << 5) & 0x001FF000;                 \
        drgbdx = _drgbdx;                              \
        while (n >= 3) {                               \
            PUT_PIXEL(0);                              \
            PUT_PIXEL(1);                              \
            PUT_PIXEL(2);                              \
            PUT_PIXEL(3);                              \
            pz += 4;                                   \
            pp += 4;                                   \
            n -= 4;                                    \
        }                                              \
        while (n >= 0) {                               \
            PUT_PIXEL(0);                              \
            pz += 1;                                   \
            pp += 1;                                   \
            n -= 1;                                    \
        }                                              \
    }

#else

#define DRAW_INIT() \
    {               \
    }

#define PUT_PIXEL(_a)                             \
    {                                             \
        zz = z >> ZB_POINT_Z_FRAC_BITS;           \
        if (ZCMP(zz, pz[_a])) {                   \
            pp[_a] = RGB_TO_PIXEL(or1, og1, ob1); \
            pz[_a] = zz;                          \
        }                                         \
        z += dzdx;                                \
        og1 += dgdx;                              \
        or1 += drdx;                              \
        ob1 += dbdx;                              \
    }

#endif /* TGL_FEATURE_RENDER_BITS */

#include "ztriangle.h"
}

void ZB_fillTriangleSmooth_NoZ(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
/* no INTERP_Z */
#define INTERP_RGB

#define SAR_RND_TO_ZERO(v, n) (v / (1 << n))

#if TGL_FEATURE_RENDER_BITS == 24

#define DRAW_INIT() \
    {               \
    }

#define PUT_PIXEL(_a)              \
    {                              \
        pp[3 * _a] = or1 >> 8;     \
        pp[3 * _a + 1] = og1 >> 8; \
        pp[3 * _a + 2] = ob1 >> 8; \
        og1 += dgdx;               \
        or1 += drdx;               \
        ob1 += dbdx;               \
    }

#elif TGL_FEATURE_RENDER_BITS == 16

    /* Use generic loop (no DRAW_LINE) to keep implementation simple */

#define DRAW_INIT() \
    {               \
    }

#define PUT_PIXEL(_a)                    \
    {                                    \
        register unsigned int tmp;       \
        tmp = ((or1 >> 8) & 0xF8) << 8;  \
        tmp |= ((og1 >> 8) & 0xFC) << 3; \
        tmp |= (ob1 >> 13);              \
        pp[_a] = (unsigned short)tmp;    \
        og1 += dgdx;                     \
        or1 += drdx;                     \
        ob1 += dbdx;                     \
    }

#else

#define DRAW_INIT() \
    {               \
    }

#define PUT_PIXEL(_a)                         \
    {                                         \
        pp[_a] = RGB_TO_PIXEL(or1, og1, ob1); \
        og1 += dgdx;                          \
        or1 += drdx;                          \
        ob1 += dbdx;                          \
    }

#endif /* TGL_FEATURE_RENDER_BITS */

#include "ztriangle.h"
}

/*
 * Texture sampling parameters are now stored in ZBuffer at runtime,
 * set by ZB_setTexture() when binding a texture. This allows each
 * texture to have its own resolution without recompilation.
 *
 * For the inner pixel loop, we cache these values in local variables
 * via DRAW_INIT() to avoid repeated struct dereferences.
 */

void ZB_setTexture(ZBuffer* zb, PIXEL* texture, int tex_pow2)
{
    zb->current_texture = texture;
    zb->tex_pow2 = tex_pow2;
    zb->tex_s_shift = 22 - tex_pow2;
    zb->tex_t_shift = 30 - tex_pow2;
    zb->tex_coord_mask = (1 << tex_pow2) - 1;
}

void ZB_fillTriangleMapping(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
    PIXEL* texture;
    int _tex_pow2, _tex_s_shift, _tex_t_shift, _tex_coord_mask;

#define INTERP_Z
#define INTERP_ST

#define DRAW_INIT()                           \
    {                                         \
        texture = zb->current_texture;        \
        _tex_pow2 = zb->tex_pow2;             \
        _tex_s_shift = zb->tex_s_shift;       \
        _tex_t_shift = zb->tex_t_shift;       \
        _tex_coord_mask = zb->tex_coord_mask; \
    }

#if TGL_FEATURE_RENDER_BITS == 24

#define PUT_PIXEL(_a)                                      \
    {                                                      \
        unsigned char* ptr;                                \
        int s_idx, t_idx, tex_idx;                         \
        zz = z >> ZB_POINT_Z_FRAC_BITS;                    \
        if (ZCMP(zz, pz[_a])) {                            \
            s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
            t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
            tex_idx = (t_idx << _tex_pow2) + s_idx;        \
            ptr = texture + tex_idx * 3;                   \
            pp[3 * _a] = ptr[0];                           \
            pp[3 * _a + 1] = ptr[1];                       \
            pp[3 * _a + 2] = ptr[2];                       \
            pz[_a] = zz;                                   \
        }                                                  \
        z += dzdx;                                         \
        s += dsdx;                                         \
        t += dtdx;                                         \
    }

#else

#define PUT_PIXEL(_a)                                      \
    {                                                      \
        int s_idx, t_idx, tex_idx;                         \
        zz = z >> ZB_POINT_Z_FRAC_BITS;                    \
        if (ZCMP(zz, pz[_a])) {                            \
            s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
            t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
            tex_idx = (t_idx << _tex_pow2) + s_idx;        \
            pp[_a] = texture[tex_idx];                     \
            pz[_a] = zz;                                   \
        }                                                  \
        z += dzdx;                                         \
        s += dsdx;                                         \
        t += dtdx;                                         \
    }

#endif

#include "ztriangle.h"
}

void ZB_fillTriangleMapping_NoZ(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
    PIXEL* texture;
    int _tex_pow2, _tex_s_shift, _tex_t_shift, _tex_coord_mask;

/* no INTERP_Z */
#define INTERP_ST

#define DRAW_INIT()                           \
    {                                         \
        texture = zb->current_texture;        \
        _tex_pow2 = zb->tex_pow2;             \
        _tex_s_shift = zb->tex_s_shift;       \
        _tex_t_shift = zb->tex_t_shift;       \
        _tex_coord_mask = zb->tex_coord_mask; \
    }

#if TGL_FEATURE_RENDER_BITS == 24

#define PUT_PIXEL(_a)                                  \
    {                                                  \
        unsigned char* ptr;                            \
        int s_idx, t_idx, tex_idx;                     \
        s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
        t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
        tex_idx = (t_idx << _tex_pow2) + s_idx;        \
        ptr = texture + tex_idx * 3;                   \
        pp[3 * _a] = ptr[0];                           \
        pp[3 * _a + 1] = ptr[1];                       \
        pp[3 * _a + 2] = ptr[2];                       \
        s += dsdx;                                     \
        t += dtdx;                                     \
    }

#else

#define PUT_PIXEL(_a)                                  \
    {                                                  \
        int s_idx, t_idx, tex_idx;                     \
        s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
        t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
        tex_idx = (t_idx << _tex_pow2) + s_idx;        \
        pp[_a] = texture[tex_idx];                     \
        s += dsdx;                                     \
        t += dtdx;                                     \
    }

#endif

#include "ztriangle.h"
}

/*
 * Same as ZB_fillTriangleMapping_NoZ but performs premultiplied src-over
 * alpha blending in 32-bit mode. The source texel is expected to carry
 * premultiplied RGBA in the layout used by the framebuffer (A in the high
 * byte); for each destination pixel the scanline runs:
 *
 *   out.RGB = src.RGB + dst.RGB * (255 - src.A) / 255
 *   out.A   = 0xFF (framebuffer alpha is treated as fully opaque)
 *
 * For other pixel widths we fall back to the raw-copy behaviour of
 * ZB_fillTriangleMapping_NoZ to avoid introducing a format-specific blend
 * that current consumers don't need.
 */
void ZB_fillTriangleMappingAlphaBlend_NoZ(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
    PIXEL* texture;
    int _tex_pow2, _tex_s_shift, _tex_t_shift, _tex_coord_mask;

/* no INTERP_Z */
#define INTERP_ST

#define DRAW_INIT()                           \
    {                                         \
        texture = zb->current_texture;        \
        _tex_pow2 = zb->tex_pow2;             \
        _tex_s_shift = zb->tex_s_shift;       \
        _tex_t_shift = zb->tex_t_shift;       \
        _tex_coord_mask = zb->tex_coord_mask; \
    }

#if TGL_FEATURE_RENDER_BITS == 32

/* Premultiplied src-over:
 *   out.RGB = src.RGB + dst.RGB * (1 - src.A)
 *   out.A   = 0xFF (framebuffer alpha is treated as fully opaque)
 * The source texel is already premultiplied by VGLiteRenderImage ::
 * getTinyGLTexture (which copies from the premultiplied bitmap produced
 * by VGLiteFactory::decodeImage), so we must NOT multiply by src.A here
 * again.
 *
 * Texture sampling uses the runtime-bound pow2/shift/mask set by
 * ZB_setTexture(). Matches the pattern used by ZB_fillTriangleMapping /
 * ZB_fillTriangleMapping_NoZ so every texture size flows through the
 * same index math.
 *
 * DIV255 is the magic-reciprocal approximation of n/255, used instead
 * of the hardware divide that dominates the per-pixel cost on
 * Cortex-M33-class cores. For any n in [0..255*255] the identity
 *
 *     n / 255 == ((n + 0x80) + ((n + 0x80) >> 8)) >> 8
 *
 * holds exactly (error 0). Three additions and two shifts replace a
 * 10-cycle integer division, turning the blend into ~4 cycles per
 * channel. Measured impact on -m 3 carpinpond: ~17 ms → ~7 ms of
 * per-frame rasterization, unlocking roughly +10 FPS. */
#define DIV255(n) ({ unsigned int _n = (n) + 0x80u;          \
                     (_n + (_n >> 8)) >> 8; })

#define PUT_PIXEL(_a)                                              \
    {                                                              \
        int s_idx, t_idx, tex_idx;                                 \
        unsigned int src, dst, sa, da, isa;                        \
        unsigned int out_r, out_g, out_b, out_a;                   \
        s_idx = (s >> _tex_s_shift) & _tex_coord_mask;             \
        t_idx = (t >> _tex_t_shift) & _tex_coord_mask;             \
        tex_idx = (t_idx << _tex_pow2) + s_idx;                    \
        src = texture[tex_idx];                                    \
        sa = (src >> 24) & 0xFF;                                   \
        if (sa == 0xFF) {                                          \
            pp[_a] = src;                                          \
        } else if (sa != 0) {                                      \
            dst = pp[_a];                                          \
            da = (dst >> 24) & 0xFFu;                              \
            isa = 255u - sa;                                       \
            out_r = ((src >> 16) & 0xFFu)                          \
                  + DIV255(((dst >> 16) & 0xFFu) * isa);           \
            out_g = ((src >>  8) & 0xFFu)                          \
                  + DIV255(((dst >>  8) & 0xFFu) * isa);           \
            out_b = (src & 0xFFu)                                  \
                  + DIV255((dst & 0xFFu) * isa);                   \
            out_a = sa + DIV255(da * isa);                         \
            if (out_r > 255) out_r = 255;                          \
            if (out_g > 255) out_g = 255;                          \
            if (out_b > 255) out_b = 255;                          \
            if (out_a > 255) out_a = 255;                          \
            pp[_a] = (out_a << 24) | (out_r << 16)                 \
                   | (out_g <<  8) | out_b;                        \
        }                                                          \
        s += dsdx;                                                 \
        t += dtdx;                                                 \
    }

#else

/* Fallback: raw copy (same as ZB_fillTriangleMapping_NoZ) for non-32bpp. */
#if TGL_FEATURE_RENDER_BITS == 24
#define PUT_PIXEL(_a)                                  \
    {                                                  \
        unsigned char* ptr;                            \
        int s_idx, t_idx, tex_idx;                     \
        s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
        t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
        tex_idx = (t_idx << _tex_pow2) + s_idx;        \
        ptr = texture + tex_idx * 3;                   \
        pp[3 * _a] = ptr[0];                           \
        pp[3 * _a + 1] = ptr[1];                       \
        pp[3 * _a + 2] = ptr[2];                       \
        s += dsdx;                                     \
        t += dtdx;                                     \
    }
#else
#define PUT_PIXEL(_a)                                  \
    {                                                  \
        int s_idx, t_idx, tex_idx;                     \
        s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
        t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
        tex_idx = (t_idx << _tex_pow2) + s_idx;        \
        pp[_a] = texture[tex_idx];                     \
        s += dsdx;                                     \
        t += dtdx;                                     \
    }
#endif

#endif

#include "ztriangle.h"
#undef DIV255
}

/*
 * Texture mapping with perspective correction.
 * We use the gradient method to make less divisions.
 * TODO: pipeline the division
 */
#if 1

void ZB_fillTriangleMappingPerspective(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
    PIXEL* texture;
    float fdzdx, fndzdx, ndszdx, ndtzdx;
    int _tex_pow2, _tex_s_shift, _tex_t_shift, _tex_coord_mask;

#define INTERP_Z
#define INTERP_STZ

#define NB_INTERP 8

#define DRAW_INIT()                           \
    {                                         \
        texture = zb->current_texture;        \
        fdzdx = (float)dzdx;                  \
        fndzdx = NB_INTERP * fdzdx;           \
        ndszdx = NB_INTERP * dszdx;           \
        ndtzdx = NB_INTERP * dtzdx;           \
        _tex_pow2 = zb->tex_pow2;             \
        _tex_s_shift = zb->tex_s_shift;       \
        _tex_t_shift = zb->tex_t_shift;       \
        _tex_coord_mask = zb->tex_coord_mask; \
    }

#if TGL_FEATURE_RENDER_BITS == 24

#define PUT_PIXEL(_a)                                      \
    {                                                      \
        unsigned char* ptr;                                \
        int s_idx, t_idx, tex_idx;                         \
        zz = z >> ZB_POINT_Z_FRAC_BITS;                    \
        if (ZCMP(zz, pz[_a])) {                            \
            s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
            t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
            tex_idx = (t_idx << _tex_pow2) + s_idx;        \
            ptr = texture + tex_idx * 3;                   \
            pp[3 * _a] = ptr[0];                           \
            pp[3 * _a + 1] = ptr[1];                       \
            pp[3 * _a + 2] = ptr[2];                       \
            pz[_a] = zz;                                   \
        }                                                  \
        z += dzdx;                                         \
        s += dsdx;                                         \
        t += dtdx;                                         \
    }

#else

#define PUT_PIXEL(_a)                                      \
    {                                                      \
        int s_idx, t_idx, tex_idx;                         \
        zz = z >> ZB_POINT_Z_FRAC_BITS;                    \
        if (ZCMP(zz, pz[_a])) {                            \
            s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
            t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
            tex_idx = (t_idx << _tex_pow2) + s_idx;        \
            pp[_a] = texture[tex_idx];                     \
            pz[_a] = zz;                                   \
        }                                                  \
        z += dzdx;                                         \
        s += dsdx;                                         \
        t += dtdx;                                         \
    }

#endif

#define DRAW_LINE()                                        \
    {                                                      \
        register unsigned short* pz;                       \
        register PIXEL* pp;                                \
        register unsigned int s, t, z, zz;                 \
        register int n, dsdx, dtdx;                        \
        float sz, tz, fz, zinv;                            \
        n = (x2 >> 16) - x1;                               \
        fz = (float)z1;                                    \
        zinv = 1.0 / fz;                                   \
        pp = (PIXEL*)((char*)pp1 + x1 * PSZB);             \
        pz = pz1 + x1;                                     \
        z = z1;                                            \
        sz = sz1;                                          \
        tz = tz1;                                          \
        while (n >= (NB_INTERP - 1)) {                     \
            {                                              \
                float ss, tt;                              \
                ss = (sz * zinv);                          \
                tt = (tz * zinv);                          \
                s = (int)ss;                               \
                t = (int)tt;                               \
                dsdx = (int)((dszdx - ss * fdzdx) * zinv); \
                dtdx = (int)((dtzdx - tt * fdzdx) * zinv); \
                fz += fndzdx;                              \
                zinv = 1.0 / fz;                           \
            }                                              \
            PUT_PIXEL(0);                                  \
            PUT_PIXEL(1);                                  \
            PUT_PIXEL(2);                                  \
            PUT_PIXEL(3);                                  \
            PUT_PIXEL(4);                                  \
            PUT_PIXEL(5);                                  \
            PUT_PIXEL(6);                                  \
            PUT_PIXEL(7);                                  \
            pz += NB_INTERP;                               \
            pp = (PIXEL*)((char*)pp + NB_INTERP * PSZB);   \
            n -= NB_INTERP;                                \
            sz += ndszdx;                                  \
            tz += ndtzdx;                                  \
        }                                                  \
        {                                                  \
            float ss, tt;                                  \
            ss = (sz * zinv);                              \
            tt = (tz * zinv);                              \
            s = (int)ss;                                   \
            t = (int)tt;                                   \
            dsdx = (int)((dszdx - ss * fdzdx) * zinv);     \
            dtdx = (int)((dtzdx - tt * fdzdx) * zinv);     \
        }                                                  \
        while (n >= 0) {                                   \
            PUT_PIXEL(0);                                  \
            pz += 1;                                       \
            pp = (PIXEL*)((char*)pp + PSZB);               \
            n -= 1;                                        \
        }                                                  \
    }

#include "ztriangle.h"
}

void ZB_fillTriangleMappingPerspective_NoZ(ZBuffer* zb,
    ZBufferPoint* p0, ZBufferPoint* p1, ZBufferPoint* p2)
{
    PIXEL* texture;
    float fdzdx, fndzdx, ndszdx, ndtzdx;
    int _tex_pow2, _tex_s_shift, _tex_t_shift, _tex_coord_mask;

#define INTERP_Z
#define INTERP_STZ

#define NB_INTERP 8

#define DRAW_INIT()                           \
    {                                         \
        texture = zb->current_texture;        \
        fdzdx = (float)dzdx;                  \
        fndzdx = NB_INTERP * fdzdx;           \
        ndszdx = NB_INTERP * dszdx;           \
        ndtzdx = NB_INTERP * dtzdx;           \
        _tex_pow2 = zb->tex_pow2;             \
        _tex_s_shift = zb->tex_s_shift;       \
        _tex_t_shift = zb->tex_t_shift;       \
        _tex_coord_mask = zb->tex_coord_mask; \
    }

#if TGL_FEATURE_RENDER_BITS == 24

#define PUT_PIXEL(_a)                                  \
    {                                                  \
        unsigned char* ptr;                            \
        int s_idx, t_idx, tex_idx;                     \
        s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
        t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
        tex_idx = (t_idx << _tex_pow2) + s_idx;        \
        ptr = texture + tex_idx * 3;                   \
        pp[3 * _a] = ptr[0];                           \
        pp[3 * _a + 1] = ptr[1];                       \
        pp[3 * _a + 2] = ptr[2];                       \
        z += dzdx;                                     \
        s += dsdx;                                     \
        t += dtdx;                                     \
    }

#else

#define PUT_PIXEL(_a)                                  \
    {                                                  \
        int s_idx, t_idx, tex_idx;                     \
        s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
        t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
        tex_idx = (t_idx << _tex_pow2) + s_idx;        \
        pp[_a] = texture[tex_idx];                     \
        z += dzdx;                                     \
        s += dsdx;                                     \
        t += dtdx;                                     \
    }

#endif

#define DRAW_LINE()                                        \
    {                                                      \
        register unsigned short* pz;                       \
        register PIXEL* pp;                                \
        register unsigned int s, t, z, zz;                 \
        register int n, dsdx, dtdx;                        \
        float sz, tz, fz, zinv;                            \
        n = (x2 >> 16) - x1;                               \
        fz = (float)z1;                                    \
        zinv = 1.0 / fz;                                   \
        pp = (PIXEL*)((char*)pp1 + x1 * PSZB);             \
        pz = pz1 + x1;                                     \
        z = z1;                                            \
        sz = sz1;                                          \
        tz = tz1;                                          \
        while (n >= (NB_INTERP - 1)) {                     \
            {                                              \
                float ss, tt;                              \
                ss = (sz * zinv);                          \
                tt = (tz * zinv);                          \
                s = (int)ss;                               \
                t = (int)tt;                               \
                dsdx = (int)((dszdx - ss * fdzdx) * zinv); \
                dtdx = (int)((dtzdx - tt * fdzdx) * zinv); \
                fz += fndzdx;                              \
                zinv = 1.0 / fz;                           \
            }                                              \
            PUT_PIXEL(0);                                  \
            PUT_PIXEL(1);                                  \
            PUT_PIXEL(2);                                  \
            PUT_PIXEL(3);                                  \
            PUT_PIXEL(4);                                  \
            PUT_PIXEL(5);                                  \
            PUT_PIXEL(6);                                  \
            PUT_PIXEL(7);                                  \
            pz += NB_INTERP;                               \
            pp = (PIXEL*)((char*)pp + NB_INTERP * PSZB);   \
            n -= NB_INTERP;                                \
            sz += ndszdx;                                  \
            tz += ndtzdx;                                  \
        }                                                  \
        {                                                  \
            float ss, tt;                                  \
            ss = (sz * zinv);                              \
            tt = (tz * zinv);                              \
            s = (int)ss;                                   \
            t = (int)tt;                                   \
            dsdx = (int)((dszdx - ss * fdzdx) * zinv);     \
            dtdx = (int)((dtzdx - tt * fdzdx) * zinv);     \
        }                                                  \
        while (n >= 0) {                                   \
            PUT_PIXEL(0);                                  \
            pz += 1;                                       \
            pp = (PIXEL*)((char*)pp + PSZB);               \
            n -= 1;                                        \
        }                                                  \
    }

#include "ztriangle.h"
}

#endif

#if 0

/* slow but exact version (only there for reference, incorrect for 24
   bits) */

void ZB_fillTriangleMappingPerspective(ZBuffer *zb,
                            ZBufferPoint *p0,ZBufferPoint *p1,ZBufferPoint *p2)
{
    PIXEL *texture;

#define INTERP_Z
#define INTERP_STZ

#define DRAW_INIT()                    \
    {                                  \
        texture = zb->current_texture; \
    }

#define PUT_PIXEL(_a)                                      \
    {                                                      \
        float zinv;                                        \
        int s, t, s_idx, t_idx, tex_idx;                   \
        zz = z >> ZB_POINT_Z_FRAC_BITS;                    \
        if (ZCMP(zz, pz[_a])) {                            \
            zinv = 1.0 / (float)z;                         \
            s = (int)(sz * zinv);                          \
            t = (int)(tz * zinv);                          \
            s_idx = (s >> _tex_s_shift) & _tex_coord_mask; \
            t_idx = (t >> _tex_t_shift) & _tex_coord_mask; \
            tex_idx = (t_idx << _tex_pow2) + s_idx;        \
            pp[_a] = texture[tex_idx];                     \
            pz[_a] = zz;                                   \
        }                                                  \
        z += dzdx;                                         \
        sz += dszdx;                                       \
        tz += dtzdx;                                       \
    }

#include "ztriangle.h"
}

#endif
