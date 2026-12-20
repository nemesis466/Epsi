#include "scanner.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static const struct { const char *path; int source; } ROOTS[] = {
    { "/mnt/usb0", 0 }, { "/mnt/usb1", 0 }, { "/data/pkg", 1 },
};

static int has_pkg_ext(const char *name)
{
    size_t n = strlen(name);
    return n > 4 && strcasecmp(name + n - 4, ".pkg") == 0;
}

static void walk(const char *dir, int source, int depth, PkgInfo *out, int cap, int *count)
{
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL && *count < cap) {
        if (e->d_name[0] == '.') continue;
        char full[256];
        if (snprintf(full, sizeof full, "%s/%s", dir, e->d_name) >= (int)sizeof full) continue;
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 2) walk(full, source, depth + 1, out, cap, count);
        } else if (has_pkg_ext(e->d_name)) {
            if (pkg_read_info(full, &out[*count]) == 0) {
                out[*count].source = source;
                (*count)++;
            }
        }
    }
    closedir(d);
}

int scan_all(PkgInfo *out, int cap)
{
    int count = 0;
    for (unsigned i = 0; i < sizeof ROOTS / sizeof ROOTS[0]; i++)
        walk(ROOTS[i].path, ROOTS[i].source, 0, out, cap, &count);
    return count;
}
