#include "pkg.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* PKG хранит числа в big-endian, SFO - в little-endian. */
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static uint32_t le32(const uint8_t *p) { return ((uint32_t)p[3] << 24) | (p[2] << 16) | (p[1] << 8) | p[0]; }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

#define PKG_MAGIC      0x7F434E54u   /* "\x7FCNT" */
#define ENTRY_PARAMSFO 0x1000u
#define MAX_ENTRIES    512
#define MAX_SFO        (256 * 1024)

static void copy_str(char *dst, size_t cap, const char *src, size_t srclen)
{
    size_t n = 0;
    while (n < srclen && n + 1 < cap && src[n]) { dst[n] = src[n]; n++; }
    dst[n] = 0;
}

/* Разбор param.sfo: таблица ключей + таблица данных. */
static void parse_sfo(const uint8_t *d, size_t len, PkgInfo *o)
{
    if (len < 0x14 || memcmp(d, "\0PSF", 4) != 0) return;
    uint32_t key_off = le32(d + 8), data_off = le32(d + 12), count = le32(d + 16);
    if (count > 256) return;
    for (uint32_t i = 0; i < count; i++) {
        size_t e = 0x14 + (size_t)i * 16;
        if (e + 16 > len) return;
        uint32_t koff = key_off + le16(d + e);
        uint32_t dlen = le32(d + e + 4);
        uint32_t doff = data_off + le32(d + e + 12);
        if (koff >= len || doff >= len || dlen > len - doff) continue;
        const char *key = (const char *)d + koff;
        const char *val = (const char *)d + doff;
        if      (!strcmp(key, "TITLE"))      copy_str(o->title,    sizeof o->title,    val, dlen);
        else if (!strcmp(key, "TITLE_ID"))   copy_str(o->title_id, sizeof o->title_id, val, dlen);
        else if (!strcmp(key, "CONTENT_ID")) copy_str(o->content_id, sizeof o->content_id, val, dlen);
        else if (!strcmp(key, "APP_VER"))    copy_str(o->version,  sizeof o->version,  val, dlen);
        else if (!strcmp(key, "VERSION") && !o->version[0]) copy_str(o->version, sizeof o->version, val, dlen);
        else if (!strcmp(key, "CATEGORY"))   copy_str(o->category, sizeof o->category, val, dlen);
    }
}

static PkgKind kind_from_category(const char *c)
{
    if (!strncmp(c, "gd", 2)) return PKG_GAME;
    if (!strncmp(c, "gp", 2)) return PKG_PATCH;
    if (!strncmp(c, "ac", 2)) return PKG_DLC;
    if (!strncmp(c, "ap", 2)) return PKG_APP;
    return PKG_UNKNOWN;
}

const char *pkg_kind_name(PkgKind k)
{
    switch (k) {
        case PKG_GAME:  return "GAME";
        case PKG_PATCH: return "PATCH";
        case PKG_DLC:   return "DLC";
        case PKG_APP:   return "APP";
        default:        return "UNKNOWN";
    }
}

int pkg_read_info(const char *path, PkgInfo *o)
{
    memset(o, 0, sizeof *o);
    copy_str(o->path, sizeof o->path, path, strlen(path));

    struct stat st;
    if (stat(path, &st) != 0) return -1;
    o->size = (uint64_t)st.st_size;

    FILE *f = fopen(path, "rb");
    if (!f) return -2;

    int rc = -3;
    uint8_t hdr[0x80];
    uint8_t *sfo = NULL;

    if (fread(hdr, 1, sizeof hdr, f) != sizeof hdr || be32(hdr) != PKG_MAGIC) goto done;

    copy_str(o->content_id, sizeof o->content_id, (const char *)hdr + 0x40, 36);

    uint32_t count     = be32(hdr + 0x10);
    uint32_t table_off = be32(hdr + 0x18);
    if (count > MAX_ENTRIES) count = MAX_ENTRIES;

    for (uint32_t i = 0; i < count; i++) {
        uint8_t ent[32];
        if (fseek(f, (long)table_off + (long)i * 32, SEEK_SET) != 0) break;
        if (fread(ent, 1, 32, f) != 32) break;
        if (be32(ent) != ENTRY_PARAMSFO) continue;

        uint32_t off = be32(ent + 16), sz = be32(ent + 20);
        if (sz == 0 || sz > MAX_SFO || (uint64_t)off + sz > o->size) break;
        sfo = (uint8_t *)malloc(sz);
        if (!sfo) { rc = -4; goto done; }
        if (fseek(f, (long)off, SEEK_SET) != 0 || fread(sfo, 1, sz, f) != sz) break;
        parse_sfo(sfo, sz, o);
        break;
    }

    /* Запасной вариант: Title ID из Content ID (UP0000-CUSA00000_00-...) */
    if (!o->title_id[0] && strlen(o->content_id) >= 16) copy_str(o->title_id, sizeof o->title_id, o->content_id + 7, 9);
    if (!o->title[0]) {
        const char *slash = strrchr(path, '/');
        copy_str(o->title, sizeof o->title, slash ? slash + 1 : path, strlen(slash ? slash + 1 : path));
    }
    o->kind = kind_from_category(o->category);
    rc = 0;
done:
    free(sfo);
    fclose(f);
    return rc;
}
