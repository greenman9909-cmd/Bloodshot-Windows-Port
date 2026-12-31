// PNG writing for finished frames (src/win/image_png.c).
//
// The old Windows path opened a hidden window, sent the frame back to the GPU,
// drew it and took a screenshot, which cost more than drawing some frames.
// This writes the same pixels directly: rows are filtered and compressed in
// parallel stripes, each primed with the 32 KiB before it, so the file stays
// one ordinary zlib stream.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "media_shared.h"
#include "../linux/rows.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct {
  const uint8_t *px;
  size_t w, h, bpr, rows;
  unsigned stripes;
  bool bgra;
  uint8_t *line;   // filtered rows, (bpr + 1) * h
  uint8_t **out;
  size_t *size;
  uLong *adler;
  _Atomic bool failed;
} Png;

static inline void pixel_row(const Png *p, size_t y, uint8_t *dst) {
  const uint8_t *s = p->px + y * p->bpr;
  if (p->bgra) {
    for (size_t i = 0; i < p->bpr; i += 4) {
      const uint8_t a = s[i + 3];
      dst[i] = a ? s[i + 2] : 0; dst[i + 1] = a ? s[i + 1] : 0; dst[i + 2] = a ? s[i] : 0; dst[i + 3] = a;
    }
  } else {
    for (size_t i = 0; i < p->bpr; i += 4) {
      const uint8_t a = s[i + 3];
      dst[i] = a ? s[i] : 0; dst[i + 1] = a ? s[i + 1] : 0; dst[i + 2] = a ? s[i + 2] : 0; dst[i + 3] = a;
    }
  }
}
static inline unsigned cost(const uint8_t *a, size_t n) {
  unsigned sum = 0;
  for (size_t i = 0; i < n; i++) sum += a[i] < 128 ? a[i] : 256u - a[i];
  return sum;
}
static void filter_stripe(void *ctx, unsigned j) {
  Png *p = ctx;
  const size_t n = p->bpr, first = j * p->rows, last = first + p->rows < p->h ? first + p->rows : p->h;
  uint8_t *buf = calloc(4, n);
  if (!buf) { p->failed = true; return; }
  uint8_t *prev = buf, *cur = buf + n, *sub = buf + 2 * n, *up = buf + 3 * n;
  if (first) pixel_row(p, first - 1, prev);
  for (size_t y = first; y < last; y++) {
    pixel_row(p, y, cur);
    for (size_t i = 0; i < n; i++) up[i] = (uint8_t)(cur[i] - prev[i]);
    memcpy(sub, cur, 4);
    for (size_t i = 4; i < n; i++) sub[i] = (uint8_t)(cur[i] - cur[i - 4]);
    const bool use_up = cost(up, n) < cost(sub, n);
    uint8_t *dst = p->line + y * (n + 1);
    dst[0] = use_up ? 2 : 1;
    memcpy(dst + 1, use_up ? up : sub, n);
    uint8_t *t = prev; prev = cur; cur = t;
  }
  free(buf);
}
static void deflate_stripe(void *ctx, unsigned j) {
  Png *p = ctx;
  if (p->failed) return;
  const size_t row = p->bpr + 1, first = j * p->rows, last = first + p->rows < p->h ? first + p->rows : p->h;
  uint8_t *src = p->line + first * row;
  const size_t n = (last - first) * row;
  z_stream z = {0};
  if (deflateInit2(&z, 3, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY) != Z_OK) { p->failed = true; return; }
  if (first) {
    const size_t before = first * row, dict = before < 32768 ? before : 32768;
    deflateSetDictionary(&z, src - dict, (uInt)dict);
  }
  const size_t cap = deflateBound(&z, (uLong)n) + 64;
  uint8_t *out = malloc(cap);
  if (!out) { deflateEnd(&z); p->failed = true; return; }
  z.next_in = src; z.avail_in = (uInt)n; z.next_out = out; z.avail_out = (uInt)cap;
  const bool end = j + 1 == p->stripes;
  const int r = deflate(&z, end ? Z_FINISH : Z_SYNC_FLUSH);
  if ((end ? r != Z_STREAM_END : r != Z_OK) || z.avail_in) p->failed = true;
  p->out[j] = out;
  p->size[j] = cap - z.avail_out;
  p->adler[j] = adler32(adler32(0, NULL, 0), src, (uInt)n);
  deflateEnd(&z);
}
static void be32(uint8_t *d, uint32_t v) { d[0] = v >> 24; d[1] = v >> 16; d[2] = v >> 8; d[3] = v; }
static bool chunk(FILE *f, const char *type, const uint8_t *data, uint32_t n) {
  uint8_t head[8], tail[4];
  be32(head, n); memcpy(head + 4, type, 4);
  uLong crc = crc32(crc32(0, NULL, 0), head + 4, 4);
  if (n) crc = crc32(crc, data, n);
  be32(tail, (uint32_t)crc);
  return fwrite(head, 1, 8, f) == 8 && (!n || fwrite(data, 1, n, f) == n) && fwrite(tail, 1, 4, f) == 4;
}

// Returns 1 = written, 2 = some alpha is neither 0 nor 255 (caller falls back),
// 0 = invalid input or a failed write. Same contract as the macOS writer.
__attribute__((visibility("default")))
uint64_t bloodshot_image_write_png_slice(const uint8_t *path_ptr, uint64_t path_len, const uint8_t *px, uint64_t px_len,
                                         uint64_t width, uint64_t height, uint32_t is_bgra) {
  if (!path_ptr || !path_len || path_len >= BS_MEDIA_PATH_MAX || memchr(path_ptr, 0, path_len) || !px || !width ||
      !height || width > 65535 || height > 65535 || is_bgra > 1 || px_len < width * height * 4) return 0;
  const size_t total = width * height * 4;
  for (size_t i = 3; i < total; i += 4) if ((uint8_t)(px[i] + 1) > 1) return 2;
  char path[BS_MEDIA_PATH_MAX];
  memcpy(path, path_ptr, path_len);
  path[path_len] = 0;
  WCHAR wide[BS_MEDIA_WIDE_MAX];
  if (!bs_media_path_wide(path, wide)) return 0;
  Png p = {.px = px, .w = width, .h = height, .bpr = width * 4, .bgra = is_bgra};
  p.rows = height / 32 > 16 ? height / 32 : 16;
  p.stripes = (unsigned)((height + p.rows - 1) / p.rows);
  p.line = malloc((p.bpr + 1) * p.h);
  p.out = calloc(p.stripes, sizeof *p.out);
  p.size = calloc(p.stripes, sizeof *p.size);
  p.adler = calloc(p.stripes, sizeof *p.adler);
  bool ok = p.line && p.out && p.size && p.adler;
  if (ok) {
    bs_rows(p.stripes, filter_stripe, &p);
    bs_rows(p.stripes, deflate_stripe, &p);
    ok = !p.failed;
  }
  FILE *f = ok ? _wfopen(wide, L"wb") : NULL;
  if (f) {
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    uint8_t ihdr[13] = {0};
    be32(ihdr, (uint32_t)width); be32(ihdr + 4, (uint32_t)height); ihdr[8] = 8; ihdr[9] = 6;
    const uint8_t srgb = 0;
    ok = fwrite(sig, 1, 8, f) == 8 && chunk(f, "IHDR", ihdr, 13) && chunk(f, "sRGB", &srgb, 1);
    const uint8_t zhead[2] = {0x78, 0x01};
    ok = ok && chunk(f, "IDAT", zhead, 2);
    uLong sum = adler32(0, NULL, 0);
    for (unsigned j = 0; ok && j < p.stripes; j++) {
      const size_t first = j * p.rows, last = first + p.rows < p.h ? first + p.rows : p.h;
      ok = chunk(f, "IDAT", p.out[j], (uint32_t)p.size[j]);
      sum = adler32_combine(sum, p.adler[j], (z_off_t)((last - first) * (p.bpr + 1)));
    }
    uint8_t tail[4];
    be32(tail, (uint32_t)sum);
    ok = ok && chunk(f, "IDAT", tail, 4) && chunk(f, "IEND", NULL, 0);
    ok = !fclose(f) && ok;
  } else ok = false;
  if (p.out) for (unsigned j = 0; j < p.stripes; j++) free(p.out[j]);
  free(p.line); free(p.out); free(p.size); free(p.adler);
  return ok ? 1 : 0;
}
