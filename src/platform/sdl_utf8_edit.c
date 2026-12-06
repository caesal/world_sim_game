#include "platform/sdl_utf8_edit.h"

#include <string.h>

void sdl_utf8_edit_remove_last(char *buffer) {
    size_t length;
    if (!buffer) return;
    length = strlen(buffer);
    if (length == 0) return;
    length--;
    while (length > 0 &&
           ((unsigned char)buffer[length] & 0xc0) == 0x80) {
        length--;
    }
    buffer[length] = '\0';
}

int sdl_utf8_edit_character_bytes(unsigned char first) {
    if (first < 0x80) return 1;
    if ((first & 0xe0) == 0xc0) return 2;
    if ((first & 0xf0) == 0xe0) return 3;
    if ((first & 0xf8) == 0xf0) return 4;
    return 1;
}
