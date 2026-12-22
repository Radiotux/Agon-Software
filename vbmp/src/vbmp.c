/*
 * SPDX-License-Identifier: MIT
 *
 * Title: vbmp - BMP Viewer, VDP Buffer Loader & RGBA2222 Exporter for Agon Light
 * Original Author: HeathenUK (https://github.com/HeathenUK) / Agon Community (bmpb)
 * Copyright (c) 2024 HeathenUK
 * Copyright (c) 2026 Radiotux (vbmp enhancements)
 * Updated: v1.1 - Bayer 4x4 dithering (-d), RGBA2222 export (-o), V4/V5 BMPs & memory fixes
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <ctype.h>
#include <stdint.h>
#include <string.h>
#include <agon/vdp.h>
#include <agon/keyboard.h>

typedef struct {
    uint16_t bmp_width;
    uint16_t bmp_height;
    uint8_t  bmp_bitdepth;

    uint32_t pixels_offset;
    uint32_t bmp_size;
    uint32_t main_header_size;

    uint32_t compression;

    uint32_t redBitField;
    uint32_t greenBitField;
    uint32_t blueBitField;
    uint32_t alphaBitField;

    uint32_t color_table_size;
    char color_table[1024];

    int8_t red_pos;
    int8_t green_pos;
    int8_t blue_pos;
    int8_t alpha_pos;

    uint16_t row_padding;
    uint16_t non_pad_row;
    bool valid;
} bmp_info;

// Matriz ordenada de Bayer 4x4 (valores 0..15 escalados x4 -> 0..60 para paso de cuantizacion 64)
static const uint8_t bayer4x4[4][4] = {
    {  0, 32,  8, 40 },
    { 48, 16, 56, 24 },
    { 12, 44,  4, 36 },
    { 60, 28, 52, 20 }
};

static inline uint8_t quantize_channel(uint8_t val, uint8_t dither_offset) {
    uint16_t v = (uint16_t)val + dither_offset;
    if (v > 255) v = 255;
    return (uint8_t)((v >> 6) & 0x03);
}

void write16bit(uint16_t w) {
    putch(w & 0xFF); // LSB
    putch(w >> 8);   // MSB
}

void vdp_set_mode(uint8_t mode) {
    putch(22);
    putch(mode);
}

void clear_buffer(uint16_t buffer_id) {
    putch(23);
    putch(0);
    putch(0xA0);
    write16bit(buffer_id);
    putch(2);
}

void add_stream_to_buffer(uint16_t buffer_id, char* buffer_content, uint16_t buffer_size) {
    putch(23);
    putch(0);
    putch(0xA0);
    write16bit(buffer_id);
    putch(0);
    write16bit(buffer_size);

    mos_puts(buffer_content, buffer_size, 0);
}

void vdp_extended_select(uint16_t buffer_id) {
    putch(23);
    putch(27);
    putch(0x20);
    write16bit(buffer_id);
}

void vdp_draw(uint16_t x, uint16_t y) {
    putch(23);
    putch(27);
    putch(3);
    write16bit(x);
    write16bit(y);
}

void consolidate_buffer(uint16_t buffer_id) {
    putch(23);
    putch(0);
    putch(0xA0);
    write16bit(buffer_id);
    putch(0x0E);
}

void split_into_from(uint16_t buffer_id, uint16_t into, uint16_t from) {
    putch(23);
    putch(0);
    putch(0xA0);
    write16bit(buffer_id);
    putch(17);
    write16bit(into);
    write16bit(from);
}

void split_into_cols_from(uint16_t buffer_id, uint16_t width, uint16_t cols, uint16_t from) {
    putch(23);
    putch(0);
    putch(0xA0);
    write16bit(buffer_id);
    putch(20);
    write16bit(width);
    write16bit(cols);
    write16bit(from);
}

void assign_buffer_to_bitmap(uint16_t buffer_id, uint8_t bitmap_format, uint16_t width, uint16_t height) {
    vdp_extended_select(buffer_id);
    consolidate_buffer(buffer_id);

    // Create bitmap from buffer: VDU 23, 27, &21, width; height; format
    putch(23);
    putch(27);
    putch(0x21);
    write16bit(width);
    write16bit(height);
    putch(bitmap_format);
}

void generic8888_to_rgba2222(char *input, char *output, size_t num_pixels, uint8_t stride,
                             int8_t red_byte, int8_t green_byte, int8_t blue_byte, int8_t alpha_byte,
                             bool dither, uint16_t row_y) {
    char *input_ptr = input;
    char *output_ptr = output;
    const uint8_t *bayer_row = bayer4x4[row_y & 3];

    for (size_t x = 0; x < num_pixels; x++) {
        uint8_t r = (red_byte < 0)   ? 0 : (uint8_t)input_ptr[red_byte];
        uint8_t g = (green_byte < 0) ? 0 : (uint8_t)input_ptr[green_byte];
        uint8_t b = (blue_byte < 0)  ? 0 : (uint8_t)input_ptr[blue_byte];
        uint8_t a = (alpha_byte < 0) ? 255 : (uint8_t)input_ptr[alpha_byte];

        if (dither) {
            uint8_t d = bayer_row[x & 3];
            *output_ptr++ = quantize_channel(r, d) |
            (quantize_channel(g, d) << 2) |
            (quantize_channel(b, d) << 4) |
            (((a >> 6) & 0x03) << 6);
        } else {
            *output_ptr++ = ((r >> 6) & 0x03) |
            (((g >> 6) & 0x03) << 2) |
            (((b >> 6) & 0x03) << 4) |
            (((a >> 6) & 0x03) << 6);
        }

        input_ptr += stride;
    }
                             }

                             int8_t getByte(uint32_t bitmask) {
                                 if (bitmask & 0xFF) return 0;
                                 else if ((bitmask >> 8) & 0xFF) return 1;
                                 else if ((bitmask >> 16) & 0xFF) return 2;
                                 else if ((bitmask >> 24) & 0xFF) return 3;
                                 return -1;
                             }

                             void print_bin(void* value, size_t size) {
                                 unsigned char* bytes = (unsigned char*)value;
                                 if (size == 0) return;

                                 for (int i = size - 1; i >= 0; i--) {
                                     for (int j = 7; j >= 0; j--) {
                                         printf("%d", (bytes[i] >> j) & 1);
                                     }
                                 }
                             }

                             void wait_any_key(void) {
                                 getchar();
                             }
                             bmp_info print_info(const char *filename) {
                                 uint8_t file;
                                 bmp_info bmp;
                                 char initial_header[18];
                                 char *main_header;

                                 memset(&bmp, 0, sizeof(bmp));
                                 file = mos_fopen(filename, 0x01);
                                 if (!file) { printf("Error: cannot open %s.\r\n", filename); return bmp; }

                                 mos_fread(file, initial_header, 18);
                                 if (initial_header[0] != 'B' || initial_header[1] != 'M') {
                                     printf("Error: %s is not a valid BMP.\r\n", filename);
                                     mos_fclose(file);
                                     return bmp;
                                 }

                                 bmp.pixels_offset = *(uint32_t *)&initial_header[10];
                                 bmp.main_header_size = *(uint32_t *)&initial_header[14];
                                 main_header = malloc(bmp.main_header_size);
                                 if (!main_header) { mos_fclose(file); return bmp; }

                                 mos_flseek(file, 14);
                                 mos_fread(file, main_header, bmp.main_header_size);

                                 bmp.bmp_width = *(int32_t *)&main_header[4];
                                 bmp.bmp_height = *(int32_t *)&main_header[8];
                                 bmp.bmp_bitdepth = *(uint16_t *)&main_header[14];
                                 bmp.compression = *(uint32_t *)&main_header[16];
                                 bmp.color_table_size = *(uint32_t *)&main_header[32];
                                 if (bmp.color_table_size == 0 && bmp.bmp_bitdepth == 8) bmp.color_table_size = 256;

                                 printf("BMP: %u x %u x %u bits, comp %lu, DIB %lu bytes\r\n",
                                        bmp.bmp_width, bmp.bmp_height, bmp.bmp_bitdepth, bmp.compression, bmp.main_header_size);

                                 if (((bmp.compression == 3) || (bmp.compression == 6)) && bmp.main_header_size >= 52 && (bmp.bmp_bitdepth == 32 || bmp.bmp_bitdepth == 24)) {
                                     bmp.redBitField   = *(uint32_t *)&main_header[40]; bmp.red_pos   = getByte(bmp.redBitField);
                                     bmp.greenBitField = *(uint32_t *)&main_header[44]; bmp.green_pos = getByte(bmp.greenBitField);
                                     bmp.blueBitField  = *(uint32_t *)&main_header[48]; bmp.blue_pos  = getByte(bmp.blueBitField);
                                     bmp.alphaBitField = (bmp.main_header_size >= 56) ? *(uint32_t *)&main_header[52] : 0;
                                     bmp.alpha_pos     = getByte(bmp.alphaBitField);
                                     printf("R:%d G:%d B:%d A:%d\r\n", bmp.red_pos, bmp.green_pos, bmp.blue_pos, bmp.alpha_pos);
                                 }

                                 free(main_header);
                                 mos_fclose(file);
                                 bmp.valid = true;
                                 return bmp;
                             }
                             bmp_info load_bmp_clean(const char *filename, uint16_t slot, bool to_vdp, const char *out_filename, bool dither) {
                                 uint8_t file, out_file = 0;
                                 FIL *fo;
                                 bmp_info bmp;
                                 char initial_header[18], *main_header, *row_rgba2222;
                                 int16_t y = 0;
                                 uint16_t out_row_idx = 0;

                                 memset(&bmp, 0, sizeof(bmp));
                                 file = mos_fopen(filename, 0x01);
                                 if (!file) { printf("Error: cannot open %s.\r\n", filename); return bmp; }

                                 fo = (FIL *)mos_getfil(file);
                                 mos_fread(file, initial_header, 18);
                                 if (initial_header[0] != 'B' || initial_header[1] != 'M') {
                                     printf("Error: %s is not a valid BMP.\r\n", filename);
                                     mos_fclose(file); return bmp;
                                 }

                                 bmp.pixels_offset = *(uint32_t *)&initial_header[10];
                                 bmp.main_header_size = *(uint32_t *)&initial_header[14];
                                 main_header = malloc(bmp.main_header_size);
                                 if (!main_header) { mos_fclose(file); return bmp; }

                                 mos_flseek(file, 14);
                                 mos_fread(file, main_header, bmp.main_header_size);

                                 bmp.bmp_width = *(int32_t *)&main_header[4];
                                 bmp.bmp_height = *(int32_t *)&main_header[8];
                                 bmp.bmp_bitdepth = *(uint16_t *)&main_header[14];
                                 bmp.compression = *(uint32_t *)&main_header[16];
                                 bmp.color_table_size = *(uint32_t *)&main_header[32];

                                 if (bmp.color_table_size == 0 && bmp.bmp_bitdepth == 8) bmp.color_table_size = 256;
                                 if (bmp.color_table_size > 0 && bmp.color_table_size <= 256)
                                     mos_fread(file, bmp.color_table, bmp.color_table_size * 4);

                                 bmp.row_padding = (4 - (bmp.bmp_width * (bmp.bmp_bitdepth / 8)) % 4) % 4;
                                 bmp.non_pad_row = bmp.bmp_width * bmp.bmp_bitdepth / 8;

                                 if ((bmp.compression != 0 && bmp.compression != 3 && bmp.compression != 6) || bmp.bmp_bitdepth == 16) {
                                     printf("Unsupported BMP format.\r\n");
                                     free(main_header); mos_fclose(file); return bmp;
                                 }

                                 if (out_filename != NULL) {
                                     out_file = mos_fopen(out_filename, 0x0A);
                                     if (!out_file) { printf("Error creating %s.\r\n", out_filename); free(main_header); mos_fclose(file); return bmp; }
                                 }

                                 row_rgba2222 = (char *)malloc(bmp.bmp_width);
                                 if (!row_rgba2222) { if (out_file) mos_fclose(out_file); free(main_header); mos_fclose(file); return bmp; }

                                 uint32_t last_row_offset = bmp.pixels_offset + ((uint32_t)(bmp.bmp_height - 1) * (bmp.non_pad_row + bmp.row_padding));
                                 uint32_t step_back = (bmp.non_pad_row * 2) + bmp.row_padding;

                                 if (((bmp.compression == 3) || (bmp.compression == 6)) && bmp.main_header_size >= 52 && (bmp.bmp_bitdepth == 32 || bmp.bmp_bitdepth == 24)) {
                                     bmp.redBitField   = *(uint32_t *)&main_header[40]; bmp.red_pos   = getByte(bmp.redBitField);
                                     bmp.greenBitField = *(uint32_t *)&main_header[44]; bmp.green_pos = getByte(bmp.greenBitField);
                                     bmp.blueBitField  = *(uint32_t *)&main_header[48]; bmp.blue_pos  = getByte(bmp.blueBitField);
                                     bmp.alphaBitField = (bmp.main_header_size >= 56 && bmp.bmp_bitdepth == 32) ? *(uint32_t *)&main_header[52] : 0;
                                     bmp.alpha_pos     = (bmp.bmp_bitdepth == 32) ? getByte(bmp.alphaBitField) : -1;

                                     char *src = (char *)malloc(bmp.non_pad_row);
                                     mos_flseek(file, last_row_offset);
                                     if (to_vdp) clear_buffer(slot);

                                     for (y = bmp.bmp_height - 1; y >= 0; y--, out_row_idx++) {
                                         mos_fread(file, src, bmp.non_pad_row);
                                         generic8888_to_rgba2222(src, row_rgba2222, bmp.bmp_width, bmp.bmp_bitdepth / 8,
                                                                 bmp.red_pos, bmp.green_pos, bmp.blue_pos, bmp.alpha_pos, dither, out_row_idx);
                                         if (to_vdp) add_stream_to_buffer(slot, row_rgba2222, bmp.bmp_width);
                                         if (out_file) mos_fwrite(out_file, row_rgba2222, bmp.bmp_width);
                                         if (y > 0) mos_flseek(file, fo->fptr - step_back);
                                     }
                                     free(src);
                                     bmp.valid = true;
                                 } else if (bmp.compression == 0 && bmp.bmp_bitdepth == 8) {
                                     mos_flseek(file, last_row_offset);
                                     if (to_vdp) clear_buffer(slot);
                                     for (y = bmp.bmp_height - 1; y >= 0; y--, out_row_idx++) {
                                         const uint8_t *bayer_row = bayer4x4[out_row_idx & 3];
                                         for (int16_t x = 0; x < bmp.bmp_width; x++) {
                                             uint8_t idx = (uint8_t)mos_fgetc(file);
                                             uint8_t b = (uint8_t)bmp.color_table[idx * 4];
                                             uint8_t g = (uint8_t)bmp.color_table[idx * 4 + 1];
                                             uint8_t r = (uint8_t)bmp.color_table[idx * 4 + 2];
                                             if (dither) {
                                                 uint8_t d = bayer_row[x & 3];
                                                 row_rgba2222[x] = quantize_channel(r, d) | (quantize_channel(g, d) << 2) | (quantize_channel(b, d) << 4) | 0xC0;
                                             } else {
                                                 row_rgba2222[x] = ((r >> 6) & 0x03) | (((g >> 6) & 0x03) << 2) | (((b >> 6) & 0x03) << 4) | 0xC0;
                                             }
                                         }
                                         if (to_vdp) add_stream_to_buffer(slot, row_rgba2222, bmp.bmp_width);
                                         if (out_file) mos_fwrite(out_file, row_rgba2222, bmp.bmp_width);
                                         if (y > 0) mos_flseek(file, fo->fptr - step_back);
                                     }
                                     bmp.valid = true;
                                 } else if (bmp.compression == 0 && (bmp.bmp_bitdepth == 24 || bmp.bmp_bitdepth == 32)) {
                                     uint8_t stride = bmp.bmp_bitdepth / 8;
                                     int8_t a_pos = (bmp.bmp_bitdepth == 32) ? 3 : -1;
                                     char *src = (char *)malloc(bmp.non_pad_row);
                                     mos_flseek(file, last_row_offset);
                                     if (to_vdp) clear_buffer(slot);
                                     for (y = bmp.bmp_height - 1; y >= 0; y--, out_row_idx++) {
                                         mos_fread(file, src, bmp.non_pad_row);
                                         generic8888_to_rgba2222(src, row_rgba2222, bmp.bmp_width, stride, 2, 1, 0, a_pos, dither, out_row_idx);
                                         if (to_vdp) add_stream_to_buffer(slot, row_rgba2222, bmp.bmp_width);
                                         if (out_file) mos_fwrite(out_file, row_rgba2222, bmp.bmp_width);
                                         if (y > 0) mos_flseek(file, fo->fptr - step_back);
                                     }
                                     free(src);
                                     bmp.valid = true;
                                 }

                                 if (out_file) mos_fclose(out_file);
                                 free(row_rgba2222);
                                 free(main_header);
                                 mos_fclose(file);
                                 return bmp;
                             }
                             typedef struct {
                                 char *file;
                                 char *out_file;
                                 uint16_t buffer;
                                 uint16_t x;
                                 uint16_t y;
                                 uint16_t cols;
                                 uint16_t rows;
                                 uint16_t mode;
                                 bool show;
                                 bool info;
                                 bool dither;
                             } cli;

                             typedef struct {
                                 char **keys;
                                 uint8_t num_keys;
                                 void *ptr;
                                 char type;
                                 bool is_set;
                             } arg_map;

                             arg_map args[] = {
                                 { .keys = (char *[]){ "-file", "-f" },   .num_keys = 2, .ptr = NULL, .type = 's', .is_set = false },
                                 { .keys = (char *[]){ "-buffer", "-b" }, .num_keys = 2, .ptr = NULL, .type = 'i', .is_set = false },
                                 { .keys = (char *[]){ "-x" },            .num_keys = 1, .ptr = NULL, .type = 'i', .is_set = false },
                                 { .keys = (char *[]){ "-y" },            .num_keys = 1, .ptr = NULL, .type = 'i', .is_set = false },
                                 { .keys = (char *[]){ "-cols", "-c" },   .num_keys = 2, .ptr = NULL, .type = 'i', .is_set = false },
                                 { .keys = (char *[]){ "-rows", "-r" },   .num_keys = 2, .ptr = NULL, .type = 'i', .is_set = false },
                                 { .keys = (char *[]){ "-show", "-s" },   .num_keys = 2, .ptr = NULL, .type = 'f', .is_set = false },
                                 { .keys = (char *[]){ "-info", "-i" },   .num_keys = 2, .ptr = NULL, .type = 'f', .is_set = false },
                                 { .keys = (char *[]){ "-mode", "-m" },   .num_keys = 2, .ptr = NULL, .type = 'i', .is_set = false },
                                 { .keys = (char *[]){ "-dither", "-d" }, .num_keys = 2, .ptr = NULL, .type = 'f', .is_set = false },
                                 { .keys = (char *[]){ "-out", "-o" },    .num_keys = 2, .ptr = NULL, .type = 's', .is_set = false }
                             };

                             void parse_args(int argc, char *argv[], cli *cli) {
                                 args[0].ptr  = &cli->file;
                                 args[1].ptr  = &cli->buffer;
                                 args[2].ptr  = &cli->x;
                                 args[3].ptr  = &cli->y;
                                 args[4].ptr  = &cli->cols;
                                 args[5].ptr  = &cli->rows;
                                 args[6].ptr  = &cli->show;
                                 args[7].ptr  = &cli->info;
                                 args[8].ptr  = &cli->mode;
                                 args[9].ptr  = &cli->dither;
                                 args[10].ptr = &cli->out_file;

                                 for (int i = 1; i < argc; ++i) {
                                     bool matched = false;
                                     for (unsigned int j = 0; j < sizeof(args) / sizeof(arg_map); ++j) {
                                         for (int k = 0; k < args[j].num_keys; ++k) {
                                             if (strcmp(argv[i], args[j].keys[k]) == 0) {
                                                 matched = true;
                                                 args[j].is_set = true;
                                                 if (args[j].type == 'f') {
                                                     *(bool *)(args[j].ptr) = true;
                                                 } else if (i + 1 < argc) {
                                                     i++;
                                                     switch (args[j].type) {
                                                         case 'i': *(uint16_t *)(args[j].ptr) = atoi(argv[i]); break;
                                                         case 's': *(char **)(args[j].ptr) = argv[i]; break;
                                                     }
                                                 }
                                             }
                                         }
                                     }
                                     if (!matched && argv[i][0] != '-' && !args[0].is_set) {
                                         cli->file = argv[i];
                                         args[0].is_set = true;
                                     }
                                 }
                             }

                             static volatile SYSVAR *sv;

                             int main(int argc, char *argv[]) {
                                 bmp_info bmp;
                                 sv = sys_vars;
                                 cli params = {0};

                                 parse_args(argc, argv, &params);

                                 if (argc < 2 || !args[0].is_set) {
                                     printf("Usage: vbmp <file.bmp> [options]\r\n");
                                     printf("  -b <id>     Target VDP buffer (default 0)\r\n");
                                     printf("  -s          Show image on screen\r\n");
                                     printf("  -d          Enable Bayer 4x4 ordered dithering\r\n");
                                     printf("  -o <file>   Export raw RGBA2222 file\r\n");
                                     printf("  -m <mode>   Set VDP screen mode before drawing\r\n");
                                     printf("  -x <pos>    X position\r\n");
                                     printf("  -y <pos>    Y position\r\n");
                                     printf("  -c <cols>   Split into N columns\r\n");
                                     printf("  -r <rows>   Split into N rows\r\n");
                                     printf("  -i          Show BMP file info\r\n");
                                     return 0;
                                 }

                                 if (args[7].is_set) {
                                     print_info(params.file);
                                     return 0;
                                 }

                                 // Modo visor rapido (solo archivo, con o sin -d, sin -s/-b/-o/-c/-r)
                                 bool has_other_opts = args[1].is_set || args[4].is_set || args[5].is_set || args[6].is_set || args[10].is_set;
                                 if (args[0].is_set && !has_other_opts) {
                                     if (args[8].is_set) vdp_set_mode((uint8_t)params.mode);
                                     bmp = load_bmp_clean(params.file, 0, true, NULL, params.dither);
                                     if (bmp.valid) {
                                         assign_buffer_to_bitmap(0, 1, bmp.bmp_width, bmp.bmp_height);
                                         vdp_cls();
                                         vdp_cursor_enable(false);
                                         uint16_t draw_x = (sv->scrWidth  > bmp.bmp_width)  ? ((sv->scrWidth  - bmp.bmp_width)  / 2) : 0;
                                         uint16_t draw_y = (sv->scrHeight > bmp.bmp_height) ? ((sv->scrHeight - bmp.bmp_height) / 2) : 0;
                                         vdp_draw(draw_x, draw_y);
                                         // Esperar pulsacion de tecla usando vdp_getKeyCode() para ignorar Enter residual
                                         while (vdp_getKeyCode() != 0);
                                         while (vdp_getKeyCode() == 0);
                                     }
                                     clear_buffer(0);
                                     vdp_cursor_enable(true);
                                     vdp_cls();
                                     return 0;
                                 }

                                 if (args[8].is_set) {
                                     vdp_set_mode((uint8_t)params.mode);
                                 }

                                 // Si solo se pidio exportar (-o) sin -s, -b, -c ni -r, no hace falta subirlo al VDP
                                 bool need_vdp = args[6].is_set || args[1].is_set || args[4].is_set || args[5].is_set || !args[10].is_set;

                                 if (args[4].is_set || args[5].is_set) {
                                     if (!args[4].is_set) params.cols = 1;
                                     if (!args[5].is_set) params.rows = 1;

                                     uint16_t working_bufferid = params.buffer + (params.cols * params.rows) - 1;
                                     bmp = load_bmp_clean(params.file, working_bufferid, true, params.out_file, params.dither);
                                     if (!bmp.valid) return 1;

                                     uint16_t tile_height = bmp.bmp_height / params.rows;
                                     uint16_t tile_width  = bmp.bmp_width / params.cols;
                                     uint16_t tile_n      = params.rows * params.cols;

                                     consolidate_buffer(working_bufferid);

                                     uint16_t row_base = working_bufferid - params.rows + 1;
                                     split_into_from(working_bufferid, (bmp.bmp_height * bmp.bmp_width) / params.rows, row_base);

                                     for (uint16_t y = 0; y < params.rows; y++) {
                                         split_into_cols_from(row_base + y, tile_width, params.cols, params.buffer + (y * params.cols));
                                     }

                                     for (uint16_t i = 0; i < tile_n; i++) {
                                         assign_buffer_to_bitmap(params.buffer + i, 1, tile_width, tile_height);
                                     }

                                     if (args[10].is_set) {
                                         printf("Exported %s (%ux%u, RGBA2222%s)\r\n",
                                                params.out_file, bmp.bmp_width, bmp.bmp_height, params.dither ? ", dithered" : "");
                                     }
                                     return 0;
                                 }

                                 bmp = load_bmp_clean(params.file, params.buffer, need_vdp, params.out_file, params.dither);
                                 if (!bmp.valid) return 1;

                                 if (need_vdp) {
                                     assign_buffer_to_bitmap(params.buffer, 1, bmp.bmp_width, bmp.bmp_height);

                                     if (args[6].is_set) {
                                         if (!args[2].is_set) params.x = (sv->scrWidth  > bmp.bmp_width)  ? ((sv->scrWidth  - bmp.bmp_width)  / 2) : 0;
                                         if (!args[3].is_set) params.y = (sv->scrHeight > bmp.bmp_height) ? ((sv->scrHeight - bmp.bmp_height) / 2) : 0;
                                         vdp_draw(params.x, params.y);
                                     }
                                 }

                                 if (args[10].is_set && !args[6].is_set) {
                                     printf("Exported %s (%ux%u, RGBA2222%s)\r\n",
                                            params.out_file, bmp.bmp_width, bmp.bmp_height, params.dither ? ", dithered" : "");
                                 }

                                 return 0;
                             }
