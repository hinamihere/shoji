/* Layouts are compiled to C by tools/sj2c and loaded with sj_load_static;
   a runtime parser is not part of shoji.h. */

int sj_load(sj_ctx *c, const char *path)
{
    if (!c) return 0;
    sj__error(c, "%s: compile it with sj2c and use sj_load_static", path, 0);
    return 0;
}
