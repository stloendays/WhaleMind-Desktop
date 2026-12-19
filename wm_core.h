#ifndef WM_CORE_H
#define WM_CORE_H
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef void (*wm_emit)(void *, const char *, size_t);
int wm_compare_file(FILE *, const char *, wm_emit, void *);
#ifdef __cplusplus
}
#endif
#endif
