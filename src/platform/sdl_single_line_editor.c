#ifdef _WIN32

int world_sim_sdl_single_line_editor_stub;

#else

#include "platform/sdl_single_line_editor.h"

#include "platform/sdl_utf8_edit.h"

#include <string.h>

static size_t clamp_boundary(const char *buffer, size_t offset) {
    size_t length = buffer ? strlen(buffer) : 0;
    if (offset > length) offset = length;
    while (offset > 0 && offset < length &&
           ((unsigned char)buffer[offset] & 0xc0) == 0x80) offset--;
    return offset;
}

size_t sdl_single_line_editor_previous(const char *buffer, size_t offset) {
    if (!buffer || offset == 0) return 0;
    offset = clamp_boundary(buffer, offset);
    if (offset == 0) return 0;
    offset--;
    while (offset > 0 &&
           ((unsigned char)buffer[offset] & 0xc0) == 0x80) offset--;
    return offset;
}

size_t sdl_single_line_editor_next(const char *buffer, size_t offset) {
    size_t length;
    int bytes;
    if (!buffer) return 0;
    length = strlen(buffer);
    offset = clamp_boundary(buffer, offset);
    if (offset >= length) return length;
    bytes = sdl_utf8_edit_character_bytes((unsigned char)buffer[offset]);
    if (offset + (size_t)bytes > length) return offset + 1;
    return offset + (size_t)bytes;
}

size_t sdl_single_line_editor_character_offset(
    const char *buffer, int character_index) {
    size_t offset = 0;
    int index = 0;
    if (!buffer || character_index <= 0) return 0;
    while (buffer[offset] && index < character_index) {
        offset = sdl_single_line_editor_next(buffer, offset);
        index++;
    }
    return offset;
}

void sdl_single_line_editor_selection(
    const SdlSingleLineEditor *editor, size_t *start, size_t *end) {
    size_t first = editor ? editor->caret : 0;
    size_t second = editor ? editor->anchor : 0;
    if (first > second) {
        size_t swap = first;
        first = second;
        second = swap;
    }
    if (start) *start = first;
    if (end) *end = second;
}

void sdl_single_line_editor_reset(
    SdlSingleLineEditor *editor, const char *buffer, int select_all) {
    size_t length;
    if (!editor) return;
    memset(editor, 0, sizeof(*editor));
    length = buffer ? strlen(buffer) : 0;
    editor->caret = length;
    editor->anchor = select_all ? 0 : length;
}

void sdl_single_line_editor_cancel_composition(SdlSingleLineEditor *editor) {
    if (!editor) return;
    editor->preedit[0] = '\0';
    editor->preedit_start = 0;
    editor->preedit_length = 0;
}

static int valid_sequence(const unsigned char *text, int bytes) {
    int index;
    if (!text || bytes < 1) return 0;
    if (bytes == 1) return text[0] < 0x80;
    if (bytes == 2 && (text[0] < 0xc2 || text[0] > 0xdf)) return 0;
    if (bytes == 3 && (text[0] < 0xe0 || text[0] > 0xef)) return 0;
    if (bytes == 4 && (text[0] < 0xf0 || text[0] > 0xf4)) return 0;
    for (index = 1; index < bytes; index++) {
        if (!text[index] || (text[index] & 0xc0) != 0x80) return 0;
    }
    if (bytes == 3 && text[0] == 0xe0 && text[1] < 0xa0) return 0;
    if (bytes == 3 && text[0] == 0xed && text[1] >= 0xa0) return 0;
    if (bytes == 4 && text[0] == 0xf0 && text[1] < 0x90) return 0;
    if (bytes == 4 && text[0] == 0xf4 && text[1] >= 0x90) return 0;
    return 1;
}

void sdl_single_line_editor_set_preedit(
    SdlSingleLineEditor *editor, const char *text, int start, int length) {
    const unsigned char *scan = (const unsigned char *)(text ? text : "");
    size_t written = 0;
    int characters = 0;
    if (!editor) return;
    while (*scan && written + 1 < sizeof(editor->preedit)) {
        int bytes = sdl_utf8_edit_character_bytes(*scan);
        if (!valid_sequence(scan, bytes)) {
            scan++;
            continue;
        }
        if (written + (size_t)bytes >= sizeof(editor->preedit)) break;
        memcpy(editor->preedit + written, scan, (size_t)bytes);
        written += (size_t)bytes;
        scan += bytes;
        characters++;
    }
    editor->preedit[written] = '\0';
    if (start < 0) start = 0;
    if (start > characters) start = characters;
    if (length < 0) length = 0;
    if (length > characters - start) length = characters - start;
    editor->preedit_start = start;
    editor->preedit_length = length;
}

static size_t filtered_text(char *out, size_t capacity, const char *text,
                            int numeric_only, int symbol_only) {
    const unsigned char *scan = (const unsigned char *)text;
    size_t written = 0;
    if (!out || capacity == 0 || !text) return 0;
    if (symbol_only) {
        while (*scan && *scan < 0x20) scan++;
        if (*scan >= 0x20 && *scan < 0x80 && capacity >= 2) {
            out[0] = (char)*scan;
            out[1] = '\0';
            return 1;
        }
        out[0] = '\0';
        return 0;
    }
    if (numeric_only) {
        const unsigned char *verify = scan;
        while (*verify) {
            if (*verify < '0' || *verify > '9') {
                out[0] = '\0';
                return 0;
            }
            verify++;
        }
    }
    while (*scan && written + 1 < capacity) {
        int bytes = numeric_only ? 1 :
            sdl_utf8_edit_character_bytes(*scan);
        int index;
        if (*scan < 0x20 || !valid_sequence(scan, bytes)) {
            scan++;
            continue;
        }
        if (written + (size_t)bytes >= capacity) break;
        for (index = 0; index < bytes; index++)
            out[written++] = (char)scan[index];
        scan += bytes;
    }
    out[written] = '\0';
    return written;
}

static int delete_selection(SdlSingleLineEditor *editor, char *buffer) {
    size_t start;
    size_t end;
    size_t length;
    if (!editor || !buffer) return 0;
    sdl_single_line_editor_selection(editor, &start, &end);
    if (start == end) return 0;
    length = strlen(buffer);
    memmove(buffer + start, buffer + end, length - end + 1);
    editor->caret = start;
    editor->anchor = start;
    return 1;
}

SdlSingleLineEditResult sdl_single_line_editor_text(
    SdlSingleLineEditor *editor, char *buffer, size_t capacity,
    const char *text, int numeric_only, int symbol_only) {
    SdlSingleLineEditResult result = {1, 0};
    char filtered[SDL_SINGLE_LINE_PREEDIT_BYTES];
    size_t start;
    size_t end;
    size_t inserted;
    size_t current;
    size_t available;
    if (!editor || !buffer || capacity < 2 || !text) return result;
    inserted = filtered_text(filtered, sizeof(filtered), text,
                             numeric_only, symbol_only);
    sdl_single_line_editor_cancel_composition(editor);
    if (!inserted) return result;
    sdl_single_line_editor_selection(editor, &start, &end);
    current = strlen(buffer);
    available = capacity - 1 - (current - (end - start));
    while (inserted > available)
        inserted = sdl_single_line_editor_previous(filtered, inserted);
    if (!inserted) return result;
    filtered[inserted] = '\0';
    if (symbol_only) {
        buffer[0] = filtered[0];
        buffer[1] = '\0';
        editor->caret = 1;
        editor->anchor = 1;
        result.changed = 1;
        return result;
    }
    memmove(buffer + start + inserted, buffer + end,
            current - end + 1);
    memcpy(buffer + start, filtered, inserted);
    editor->caret = start + inserted;
    editor->anchor = editor->caret;
    result.changed = 1;
    return result;
}

void sdl_single_line_editor_set_caret(
    SdlSingleLineEditor *editor, const char *buffer, size_t offset,
    int extend_selection) {
    if (!editor) return;
    sdl_single_line_editor_cancel_composition(editor);
    editor->caret = clamp_boundary(buffer, offset);
    if (!extend_selection) editor->anchor = editor->caret;
}

static int copy_selection(const SdlSingleLineEditor *editor,
                          const char *buffer) {
    size_t start;
    size_t end;
    char *copy;
    if (!editor || !buffer) return 0;
    sdl_single_line_editor_selection(editor, &start, &end);
    if (start == end) return 0;
    copy = (char *)SDL_malloc(end - start + 1);
    if (!copy) return 0;
    memcpy(copy, buffer + start, end - start);
    copy[end - start] = '\0';
    SDL_SetClipboardText(copy);
    SDL_free(copy);
    return 1;
}

static SdlSingleLineEditResult command_key(
    SdlSingleLineEditor *editor, char *buffer, size_t capacity,
    SDL_Keycode key, int numeric_only, int symbol_only) {
    SdlSingleLineEditResult result = {1, 0};
    if (key == SDLK_A) {
        editor->anchor = 0;
        editor->caret = strlen(buffer);
    } else if (key == SDLK_C) {
        copy_selection(editor, buffer);
    } else if (key == SDLK_X) {
        copy_selection(editor, buffer);
        result.changed = delete_selection(editor, buffer);
    } else if (key == SDLK_V) {
        char *clipboard = SDL_GetClipboardText();
        if (clipboard) {
            result = sdl_single_line_editor_text(
                editor, buffer, capacity, clipboard,
                numeric_only, symbol_only);
            SDL_free(clipboard);
        }
    } else result.handled = 0;
    return result;
}

SdlSingleLineEditResult sdl_single_line_editor_key(
    SdlSingleLineEditor *editor, char *buffer, size_t capacity,
    SDL_Keycode key, SDL_Keymod modifiers, int numeric_only,
    int symbol_only) {
    SdlSingleLineEditResult result = {1, 0};
    size_t start;
    size_t end;
    int extend = (modifiers & SDL_KMOD_SHIFT) != 0;
    if (!editor || !buffer) return result;
    if (modifiers & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) {
        result = command_key(editor, buffer, capacity, key,
                             numeric_only, symbol_only);
        if (result.handled) sdl_single_line_editor_cancel_composition(editor);
        return result;
    }
    sdl_single_line_editor_selection(editor, &start, &end);
    if (key == SDLK_LEFT || key == SDLK_RIGHT) {
        if (!extend && start != end)
            editor->caret = key == SDLK_LEFT ? start : end;
        else if (key == SDLK_LEFT)
            editor->caret = sdl_single_line_editor_previous(
                buffer, editor->caret);
        else editor->caret = sdl_single_line_editor_next(
            buffer, editor->caret);
        if (!extend) editor->anchor = editor->caret;
    } else if (key == SDLK_HOME || key == SDLK_END) {
        editor->caret = key == SDLK_HOME ? 0 : strlen(buffer);
        if (!extend) editor->anchor = editor->caret;
    } else if (key == SDLK_BACKSPACE) {
        if (start != end) result.changed = delete_selection(editor, buffer);
        else if (editor->caret > 0) {
            editor->anchor = sdl_single_line_editor_previous(
                buffer, editor->caret);
            result.changed = delete_selection(editor, buffer);
        }
    } else if (key == SDLK_DELETE) {
        if (start != end) result.changed = delete_selection(editor, buffer);
        else if (buffer[editor->caret]) {
            editor->anchor = sdl_single_line_editor_next(
                buffer, editor->caret);
            result.changed = delete_selection(editor, buffer);
        }
    } else result.handled = 0;
    /* IME keystrokes can precede the next SDL text editing or commit event. */
    if (result.handled) sdl_single_line_editor_cancel_composition(editor);
    return result;
}

#endif
