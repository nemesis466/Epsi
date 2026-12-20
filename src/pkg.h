#ifndef PKG_H
#define PKG_H
#include <stdint.h>

typedef enum { PKG_UNKNOWN = 0, PKG_GAME, PKG_PATCH, PKG_DLC, PKG_APP } PkgKind;

typedef struct {
    char     path[256];
    char     content_id[40];
    char     title[128];
    char     title_id[16];
    char     version[16];
    char     category[8];
    PkgKind  kind;
    uint64_t size;
    int      source;   /* 0 = USB, 1 = HDD */
} PkgInfo;

/* Читает заголовок и param.sfo. 0 = успех, <0 = файл битый/не PKG. */
int         pkg_read_info(const char *path, PkgInfo *out);
const char *pkg_kind_name(PkgKind k);
#endif
