#ifndef WORLD_SIM_PLATFORM_SDL_SINGLE_LINE_EDITOR_H
#define WORLD_SIM_PLATFORM_SDL_SINGLE_LINE_EDITOR_H

#ifdef _WIN32

typedef struct { int unused; } SdlSingleLineEditor;

#else

#include <SDL3/SDL.h>
#include <stddef.h>

#define SDL_SINGLE_LINE_PREEDIT_BYTES 128

typedef struct {
    size_t caret;
    size_t anchor;
    char preedit[SDL_SINGLE_LINE_PREEDIT_BYTES];
    int preedit_start;
    int preedit_length;
    int scroll_x;
} SdlSingleLineEditor;

typedef struct {
    int handled;
    int changed;
} SdlSingleLineEditResult;

void sdl_single_line_editor_reset(
    SdlSingleLineEditor *editor, const char *buffer, int select_all);
void sdl_single_line_editor_cancel_composition(SdlSingleLineEditor *editor);
void sdl_single_line_editor_set_preedit(
    SdlSingleLineEditor *editor, const char *text, int start, int length);
SdlSingleLineEditResult sdl_single_line_editor_text(
    SdlSingleLineEditor *editor, char *buffer, size_t capacity,
    const char *text, int numeric_only, int symbol_only);
SdlSingleLineEditResult sdl_single_line_editor_key(
    SdlSingleLineEditor *editor, char *buffer, size_t capacity,
    SDL_Keycode key, SDL_Keymod modifiers, int numeric_only,
    int symbol_only);
void sdl_single_line_editor_set_caret(
    SdlSingleLineEditor *editor, const char *buffer, size_t offset,
    int extend_selection);
size_t sdl_single_line_editor_previous(const char *buffer, size_t offset);
size_t sdl_single_line_editor_next(const char *buffer, size_t offset);
size_t sdl_single_line_editor_character_offset(
    const char *buffer, int character_index);
void sdl_single_line_editor_selection(
    const SdlSingleLineEditor *editor, size_t *start, size_t *end);

#endif

#endif
