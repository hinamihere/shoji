/* The .sj parser. Until it exists, layouts come from sj_load_static. */

int sj_load(sj_ctx *c, const char *path)
{
    if (!c) return 0;
    sj__error(c, "%s: the .sj parser is not written yet; use sj_load_static", path, 0);
    return 0;
}
