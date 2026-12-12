#ifndef CODZ_DISPLAY_H
#define CODZ_DISPLAY_H
#include <stdint.h>
void codz_note_free(uintptr_t p);
#include <GLES/gl.h>
void codz_display_configure(int width,int height,int logical);
void codz_resize_raster(int width,int height,int force);
int codz_game_width(void);
int codz_game_height(void);
int codz_render_width(void);
int codz_render_height(void);
void codz_viewport(GLint x,GLint y,GLsizei width,GLsizei height);
void codz_scissor(GLint x,GLint y,GLsizei width,GLsizei height);
void codz_get_integer(GLenum name,GLint *values);
void codz_widescreen_update(void);
void codz_note_alloc(const void *p,unsigned length);
#endif
