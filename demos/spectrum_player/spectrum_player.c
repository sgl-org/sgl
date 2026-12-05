/* demos/spectrum_player/spectrum_player.c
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
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <sgl.h>
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

/**
 * Spectrum player demo.
 *
 *   - sgl_textedit + sgl_keyboard: type the MP3 file path
 *   - Play / Resume / Pause / Stop buttons
 *   - sgl_spectrum: 40 log-spaced bands driven by the decoded PCM data
 *
 * MP3 decoding uses dr_mp3 (single header, public domain / MIT-0) from
 * dr_libs.  The decoded S16 frames are queued into an SDL audio device and a
 * Goertzel filter bank turns the newest 512 samples into one bar value per
 * band.  Everything runs on the SGL timer, so no extra thread is needed.
 */

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#define PLAYER_PI           3.14159265358979323846f
#define DEFAULT_MP3_PATH    "C:/Users/lsw/Desktop/sgl-port-windows-vscode/yilushenghua.mp3"
#define SPECTRUM_BARS       128
#define PLAYER_ANALYSIS_N   512
#define PLAYER_WINDOW_N     1024
#define PLAYER_QUEUE_BYTES  96000

#define C_BG        sgl_rgb(12, 13, 16)
#define C_CARD      sgl_rgb(25, 27, 32)
#define C_BORDER    sgl_rgb(40, 43, 50)
#define C_INPUT     sgl_rgb(17, 19, 22)
#define C_TEXT      sgl_rgb(233, 234, 237)
#define C_SUB       sgl_rgb(154, 157, 166)
#define C_MUTED     sgl_rgb(104, 107, 116)
#define C_FILL      sgl_rgb(35, 38, 45)
#define C_ACCENT    sgl_rgb(79, 142, 247)
#define C_CYAN      sgl_rgb(0, 220, 255)
#define C_BLUE      sgl_rgb(40, 80, 220)

extern const sgl_font_t sgl_ascii_consolas10;

#define F_SM    (&sgl_ascii_consolas10)
#define F_MD    (&consolas14)

/* playback state */
static drmp3              g_mp3;
static bool               g_mp3_open;
static SDL_AudioDeviceID  g_dev;
static uint8_t           *g_pcm;
static uint32_t           g_pcm_size;
static uint32_t           g_channels;
static uint32_t           g_rate;
static bool               g_playing;
static bool               g_paused;
static bool               g_eof;

/* analysis state */
static float              g_window[PLAYER_WINDOW_N];
static int                g_window_n;
static float              g_freq[SPECTRUM_BARS];
static float              g_level[SPECTRUM_BARS];

/* ui state */
static char               g_path_buf[260];
static char               g_status[160];
static sgl_obj_t         *g_spec;
static sgl_obj_t         *g_path_edit;
static sgl_obj_t         *g_keyboard;
static sgl_obj_t         *g_status_label;
static sgl_obj_t         *g_play_btn;
static sgl_timer_t       *g_tick;

static void player_reset_spectrum(void);

/* ------------------------------------------------------------------ */
/* small helpers                                                      */
/* ------------------------------------------------------------------ */

static void player_set_status(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(g_status, sizeof(g_status), fmt, ap);
    va_end(ap);

    if (g_status_label != NULL) {
        sgl_label_set_text(g_status_label, g_status);
    }
}

static sgl_obj_t *player_rect(sgl_obj_t *parent, int16_t x, int16_t y, int16_t w, int16_t h,
                              sgl_color_t color, uint8_t radius, uint8_t border)
{
    sgl_obj_t *o = sgl_rect_create(parent);

    sgl_obj_set_pos(o, x, y);
    sgl_obj_set_size(o, w, h);
    sgl_rect_set_color(o, color);
    sgl_rect_set_radius(o, radius);
    sgl_rect_set_border_width(o, border);
    if (border) {
        sgl_rect_set_border_color(o, C_BORDER);
    }
    return o;
}

static sgl_obj_t *player_label(sgl_obj_t *parent, int16_t x, int16_t y, int16_t w, int16_t h,
                               const char *text, sgl_color_t color,
                               const sgl_font_t *font, sgl_align_type_t align)
{
    sgl_obj_t *o = sgl_label_create(parent);

    sgl_obj_set_pos(o, x, y);
    sgl_obj_set_size(o, w, h);
    sgl_label_set_text(o, text);
    sgl_label_set_text_color(o, color);
    sgl_label_set_font(o, font);
    sgl_label_set_text_align(o, align);
    return o;
}

static sgl_obj_t *player_button(sgl_obj_t *parent, int16_t x, int16_t y, int16_t w, int16_t h,
                                const char *text, sgl_color_t bg, sgl_color_t fg,
                                void (*cb)(sgl_event_t *))
{
    sgl_obj_t *o = sgl_button_create(parent);

    sgl_obj_set_pos(o, x, y);
    sgl_obj_set_size(o, w, h);
    sgl_button_set_radius(o, 6);
    sgl_button_set_color(o, bg);
    sgl_button_set_text_color(o, fg);
    sgl_button_set_text(o, text);
    sgl_button_set_font(o, F_SM);
    sgl_button_set_border_width(o, 0);
    if (cb != NULL) {
        sgl_obj_set_event_cb(o, cb, NULL);
    }
    return o;
}

/* ------------------------------------------------------------------ */
/* audio playback                                                     */
/* ------------------------------------------------------------------ */

static void player_release(void)
{
    if (g_dev != 0) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
    }
    if (g_mp3_open) {
        drmp3_uninit(&g_mp3);
        g_mp3_open = false;
    }
    free(g_pcm);
    g_pcm = NULL;
    g_pcm_size = 0;

    g_playing = false;
    g_paused = false;
    g_eof = false;
    g_window_n = 0;
}

/**
 * @brief copy the newest decoded frames into the analysis window as mono
 */
static void player_update_window(const int16_t *pcm, uint32_t frames)
{
    uint32_t i;
    uint32_t take = frames < PLAYER_WINDOW_N ? frames : PLAYER_WINDOW_N;

    if (frames >= PLAYER_WINDOW_N) {
        pcm += (uint32_t)(frames - PLAYER_WINDOW_N) * g_channels;
        for (i = 0; i < PLAYER_WINDOW_N; i++) {
            int32_t sum = 0;
            for (uint32_t c = 0; c < g_channels; c++) {
                sum += pcm[i * g_channels + c];
            }
            g_window[i] = (float)sum / (float)(g_channels * 32768);
        }
    }
    else {
        memmove(g_window, g_window + take, (PLAYER_WINDOW_N - take) * sizeof(float));
        for (i = 0; i < take; i++) {
            int32_t sum = 0;
            for (uint32_t c = 0; c < g_channels; c++) {
                sum += pcm[i * g_channels + c];
            }
            g_window[PLAYER_WINDOW_N - take + i] = (float)sum / (float)(g_channels * 32768);
        }
    }
    g_window_n += (int)frames;
    if (g_window_n > PLAYER_WINDOW_N) {
        g_window_n = PLAYER_WINDOW_N;
    }
}

static void player_refill(void)
{
    /* bounded per tick: if the audio backend never drains the queue (no real
     * output device) an unbounded loop would decode the whole file and freeze
     * the UI */
    int chunks = 0;

    while (g_playing && !g_paused && !g_eof && chunks < 8) {
        drmp3_uint64 frames_to_read;
        drmp3_uint64 got;

        if (SDL_GetQueuedAudioSize(g_dev) >= PLAYER_QUEUE_BYTES) {
            break;
        }

        frames_to_read = g_pcm_size / (g_channels * 2);
        got = drmp3_read_pcm_frames_s16(&g_mp3, frames_to_read, (drmp3_int16 *)g_pcm);
        if (got == 0) {
            g_eof = true;
            break;
        }
        chunks++;

        SDL_QueueAudio(g_dev, g_pcm, (Uint32)(got * g_channels * 2));
        player_update_window((const int16_t *)g_pcm, (uint32_t)got);

        if (got < frames_to_read) {
            g_eof = true;
            break;
        }
    }
}

static bool player_open(const char *path)
{
    SDL_AudioSpec want;

    player_release();

    if (!drmp3_init_file(&g_mp3, path, NULL)) {
        player_set_status("Cannot open MP3: %s", path);
        return false;
    }
    g_mp3_open = true;
    g_channels = g_mp3.channels;
    g_rate = g_mp3.sampleRate;

    if (g_channels < 1 || g_channels > 2 || g_rate == 0) {
        player_set_status("Unsupported MP3 format.");
        player_release();
        return false;
    }

    if ((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) == 0 &&
        SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        player_set_status("SDL audio init failed: %s", SDL_GetError());
        player_release();
        return false;
    }

    SDL_zero(want);
    want.freq = (int)g_rate;
    want.format = AUDIO_S16SYS;
    want.channels = (Uint8)g_channels;
    want.samples = 1024;

    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (g_dev == 0) {
        player_set_status("Cannot open audio device: %s", SDL_GetError());
        player_release();
        return false;
    }

    g_pcm_size = 4096 * g_channels * 2;
    g_pcm = (uint8_t *)malloc(g_pcm_size);
    if (g_pcm == NULL) {
        player_set_status("Out of memory.");
        player_release();
        return false;
    }

    /* log-spaced band centres from 60 Hz to just below Nyquist */
    for (int i = 0; i < SPECTRUM_BARS; i++) {
        float t = (float)i / (float)(SPECTRUM_BARS - 1);
        float fmax = (float)g_rate * 0.45f;
        if (fmax > 16000.0f) {
            fmax = 16000.0f;
        }
        g_freq[i] = 60.0f * powf(fmax / 60.0f, t);
        g_level[i] = 0.0f;
    }

    memset(g_window, 0, sizeof(g_window));
    g_window_n = 0;
    g_eof = false;
    g_paused = false;
    g_playing = true;

    SDL_PauseAudioDevice(g_dev, 0);
    player_reset_spectrum();
    player_refill();
    player_set_status("Playing: %s", path);
    return true;
}

/**
 * @brief Goertzel magnitude of one frequency over the analysis window
 */
static float player_goertzel(const float *x, int n, float freq, float rate)
{
    float w = 2.0f * PLAYER_PI * freq / rate;
    float cw = cosf(w);
    float sw = sinf(w);
    float coeff = 2.0f * cw;
    float s0 = 0.0f;
    float s1 = 0.0f;
    float s2 = 0.0f;

    for (int i = 0; i < n; i++) {
        s0 = x[i] + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }

    {
        float re = s1 - s2 * cw;
        float im = s2 * sw;
        return sqrtf(re * re + im * im) / (float)n;
    }
}

static void player_decay_spectrum(void)
{
    int h = sgl_obj_get_height(g_spec);

    if (h <= 8) {
        return;
    }

    for (int i = 0; i < SPECTRUM_BARS; i++) {
        g_level[i] *= 0.82f;
        if (g_level[i] < 0.01f) {
            g_level[i] = 0.0f;
        }
        sgl_spectrum_set_bar_value(g_spec, (uint16_t)i,
                                   (uint16_t)(4 + (int)(g_level[i] * (float)(h - 8))));
    }
}

static void player_reset_spectrum(void)
{
    if (g_spec == NULL) {
        return;
    }

    for (int i = 0; i < SPECTRUM_BARS; i++) {
        g_level[i] = 0.0f;
    }

    /* set_bar_number() also clears bar_peek, i.e. the floating peak hats */
    sgl_spectrum_set_bar_number(g_spec, SPECTRUM_BARS);
    for (int i = 0; i < SPECTRUM_BARS; i++) {
        sgl_spectrum_set_bar_value(g_spec, (uint16_t)i, 4);
    }
}

static void player_update_spectrum(void)
{
    int h = sgl_obj_get_height(g_spec);
    float raw[SPECTRUM_BARS];
    float peak = 0.0f;
    float scale = 1.0f;

    if (g_window_n < PLAYER_ANALYSIS_N || h <= 8) {
        player_decay_spectrum();
        return;
    }

    for (int i = 0; i < SPECTRUM_BARS; i++) {
        float mag = player_goertzel(g_window, PLAYER_ANALYSIS_N, g_freq[i], (float)g_rate);
        float level = sqrtf(mag * 2.0f);

        if (level > 0.05f) {
            level = (level - 0.05f) / 0.95f;
        }
        else {
            level = 0.0f;
        }
        if (level > 1.0f) {
            level = 1.0f;
        }

        raw[i] = level;
        if (level > peak) {
            peak = level;
        }
    }

    /* keep the loudest band just below full height: if every band clips at
     * 100% all peak-hold hats end up on one straight line across the widget */
    if (peak > 0.90f) {
        scale = 0.90f / peak;
    }

    for (int i = 0; i < SPECTRUM_BARS; i++) {
        float level = raw[i] * scale;

        g_level[i] = g_level[i] * 0.55f + level * 0.45f;
        sgl_spectrum_set_bar_value(g_spec, (uint16_t)i,
                                   (uint16_t)(4 + (int)(g_level[i] * (float)(h - 8))));
    }
}

/* ------------------------------------------------------------------ */
/* ui callbacks                                                       */
/* ------------------------------------------------------------------ */

static void player_tick_cb(const sgl_timer_t *timer, void *user_data)
{
    SGL_UNUSED(timer);
    SGL_UNUSED(user_data);

    if (g_spec == NULL) {
        return;
    }

    if (g_playing) {
        /* paused: freeze the bars and their peak hats exactly where they are */
        if (g_paused) {
            return;
        }

        player_refill();
        player_update_spectrum();

        if (g_eof && SDL_GetQueuedAudioSize(g_dev) == 0) {
            SDL_PauseAudioDevice(g_dev, 1);
            g_playing = false;
            g_paused = false;
            player_reset_spectrum();
            sgl_button_set_text(g_play_btn, "Play");
            player_set_status("Finished. Press Play to restart.");
        }
    }
    else {
        player_decay_spectrum();
    }
}

static void player_play_cb(sgl_event_t *evt)
{
    const char *path;

    if (evt->type != SGL_EVENT_CLICKED) {
        return;
    }

    path = sgl_textedit_get_text(g_path_edit);

    if (g_playing) {
        if (g_paused) {
            SDL_PauseAudioDevice(g_dev, 0);
            g_paused = false;
            sgl_button_set_text(g_play_btn, "Pause");
            player_set_status("Playing: %s", path);
        }
        else {
            SDL_PauseAudioDevice(g_dev, 1);
            g_paused = true;
            sgl_button_set_text(g_play_btn, "Resume");
            player_set_status("Paused.");
        }
        return;
    }

    if (path == NULL || path[0] == '\0') {
        player_set_status("Enter an MP3 file path first.");
        return;
    }

    if (player_open(path)) {
        sgl_button_set_text(g_play_btn, "Pause");
    }
}

static void player_stop_cb(sgl_event_t *evt)
{
    if (evt->type != SGL_EVENT_CLICKED) {
        return;
    }

    player_release();
    sgl_button_set_text(g_play_btn, "Play");
    player_reset_spectrum();
    player_set_status("Stopped.");
}

static void player_keyboard_key_cb(sgl_obj_t *keyboard_obj, uint8_t key, void *user_data)
{
    SGL_UNUSED(keyboard_obj);
    SGL_UNUSED(user_data);

    if (g_path_edit == NULL) {
        return;
    }

    switch (key) {
    case '\b':
        sgl_textedit_backspace(g_path_edit);
        break;
    case '\r':
        if (g_keyboard != NULL) {
            sgl_obj_set_hidden(g_keyboard);
        }
        break;
    case KEYBOARD_KEY_TO_LEFT:
        sgl_textedit_cursor_left(g_path_edit);
        break;
    case KEYBOARD_KEY_TO_RIGHT:
        sgl_textedit_cursor_right(g_path_edit);
        break;
    default:
        sgl_textedit_insert_char(g_path_edit, (char)key);
        break;
    }
}

static void player_textedit_cb(sgl_event_t *evt)
{
    if (evt->type == SGL_EVENT_CLICKED && g_keyboard != NULL) {
        sgl_obj_set_visible(g_keyboard);
    }
}

/* ------------------------------------------------------------------ */
/* public entry                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief create the spectrum player demo
 * @param parent parent object, NULL uses the active screen
 */
void sgl_demo_spectrum_player_create(sgl_obj_t *parent)
{
    const int16_t scr_w = SGL_SCREEN_WIDTH;

    /* background and header */
    player_rect(parent, 0, 0, scr_w, SGL_SCREEN_HEIGHT, C_BG, 0, 0);
    player_label(parent, 24, 14, 400, 18, "Spectrum Player", C_TEXT, F_MD, SGL_ALIGN_LEFT_MID);
    player_label(parent, 24, 33, 520, 12, "Load an MP3 file, then press Play",
                 C_SUB, F_SM, SGL_ALIGN_LEFT_MID);

    /* spectrum panel */
    player_rect(parent, 24, 54, 752, 214, C_CARD, 12, 1);
    g_spec = sgl_spectrum_create(parent);
    sgl_obj_set_pos(g_spec, 36, 66);
    sgl_obj_set_size(g_spec, 728, 190);
    sgl_spectrum_set_bar_number(g_spec, SPECTRUM_BARS);
    /* segmented LED blocks with a floating hat, same style as the third
     * implementation in examples/spectrum/spectrum.c */
    sgl_spectrum_set_bar_mode(g_spec, SGL_SPECTRUM_MODE_GRADIENT |
                              SGL_SPECTRUM_MODE_BAR_HAT);
    sgl_spectrum_set_bar_color(g_spec, sgl_rgb(150, 255, 80));
    sgl_spectrum_set_bar_color_low(g_spec, sgl_rgb(0, 90, 255));
    sgl_spectrum_set_bar_hat_height(g_spec, 2);
    sgl_spectrum_set_bar_hat_color(g_spec, sgl_rgb(255, 255, 0));
    sgl_spectrum_set_alpha(g_spec, 255);
    sgl_spectrum_set_bar_gap(g_spec, 1);

    /* playback controls */
    player_rect(parent, 24, 282, 752, 182, C_CARD, 12, 1);
    player_label(parent, 40, 294, 200, 12, "MP3 file path", C_SUB, F_SM, SGL_ALIGN_LEFT_MID);

    g_path_edit = sgl_textedit_create(parent);
    sgl_obj_set_pos(g_path_edit, 40, 312);
    sgl_obj_set_size(g_path_edit, 536, 34);
    sgl_textedit_set_mode(g_path_edit, SGL_TEXTEDIT_SINGLE_LINE);
    sgl_textedit_set_text_buffer(g_path_edit, g_path_buf, sizeof(g_path_buf));
    sgl_textedit_set_text(g_path_edit, DEFAULT_MP3_PATH);
    sgl_textedit_set_text_font(g_path_edit, F_SM);
    sgl_textedit_set_text_color(g_path_edit, C_TEXT);
    sgl_textedit_set_bg_color(g_path_edit, C_INPUT);
    sgl_textedit_set_border_color(g_path_edit, C_BORDER);
    sgl_textedit_set_border_width(g_path_edit, 1);
    sgl_textedit_set_cursor_color(g_path_edit, C_ACCENT);
    sgl_textedit_set_radius(g_path_edit, 5);
    sgl_obj_set_event_cb(g_path_edit, player_textedit_cb, NULL);

    g_play_btn = player_button(parent, 592, 312, 80, 34, "Play", C_ACCENT, C_TEXT, player_play_cb);
    player_button(parent, 680, 312, 80, 34, "Stop", C_FILL, C_SUB, player_stop_cb);

    g_status_label = player_label(parent, 40, 356, 720, 14, "Ready.", C_SUB, F_SM,
                                  SGL_ALIGN_LEFT_MID);
    player_set_status("Ready - type a path and press Play.");

    player_label(parent, 40, 378, 720, 12,
                 "Click the path field to open the on-screen keyboard.", C_MUTED, F_SM,
                 SGL_ALIGN_LEFT_MID);

    /* on-screen keyboard, hidden until the path field is clicked */
    g_keyboard = sgl_keyboard_create(parent);
    sgl_obj_set_pos(g_keyboard, 250, 296);
    sgl_obj_set_size(g_keyboard, 300, 150);
    sgl_keyboard_set_text_font(g_keyboard, F_SM);
    sgl_keyboard_set_color(g_keyboard, C_CARD);
    sgl_keyboard_set_text_color(g_keyboard, C_TEXT);
    sgl_keyboard_set_border_color(g_keyboard, C_BORDER);
    sgl_keyboard_set_border_width(g_keyboard, 1);
    sgl_keyboard_set_btn_color(g_keyboard, C_FILL);
    sgl_keyboard_set_btn_border_color(g_keyboard, C_BORDER);
    sgl_keyboard_set_key_callback(g_keyboard, player_keyboard_key_cb, NULL);
    sgl_obj_set_hidden(g_keyboard);

    /* seed the bars so the panel is visible before playback starts */
    for (int i = 0; i < SPECTRUM_BARS; i++) {
        sgl_spectrum_set_bar_value(g_spec, (uint16_t)i, 4);
    }

    g_tick = sgl_timer_create();
    if (g_tick != NULL) {
        sgl_timer_setup(g_tick, player_tick_cb, 50, -1, NULL);
    }
}
