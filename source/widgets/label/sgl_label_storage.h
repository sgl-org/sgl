/* source/widgets/label/sgl_label_storage.h
 *
 * MIT License
 *
 * Copyright(c) 2023-present All contributors of SGL
 * Document reference link: https://sgl-docs.readthedocs.io
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
*/

#ifndef SGL_LABEL_STORAGE_H
#define SGL_LABEL_STORAGE_H

#include <stdbool.h>
#include <stdint.h>
#include <sgl_mm.h>

/**
 * @brief Replace formatted storage with borrowed text or a caller's writable buffer.
 * @param text Current text pointer, updated when changing storage.
 * @param capacity Writable bytes, zero for borrowed read-only text.
 * @param owned Whether the label allocated the current storage.
 * @param next New text or buffer. A substring of owned text stays widget-owned.
 * @param size Writable bytes available in the new buffer, zero for set_text.
 * @return Whether the resulting storage is owned by the label.
 */
static inline bool sgl_label_replace_storage(char **text, uint16_t *capacity, bool owned,
                                              const char *next, uint16_t size)
{
    if (owned) {
        if ((uintptr_t)next - (uintptr_t)*text < *capacity) {
            /* Keep the allocation base for later realloc/free, even for a suffix. */
            if (!size && next != *text) {
                char *dst = *text;
                do {
                    *dst++ = *next;
                } while (*next++);
            }
            return true;
        }
        sgl_free(*text);
    }
    *text = (char *)next;
    *capacity = size;
    return false;
}

#endif
