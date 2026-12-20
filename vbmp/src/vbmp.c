/*
 * Title:           vbmp - BMP to VDP Buffer utility for Agon Light
 * Original Author: Dean Belfield / bmpb original program/ Agon Community
 * Updated:         Enhanced viewer mode, V4/V5 24-bit BMP support, memory fixes
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <ctype.h>
#include <stdint.h>
#include <string.h>
#include <agon/vdp.h>
#include <agon/mos.h>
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

void generic8888_to_rgba2222(char *input, char *output, size_t num_pixels, uint8_t stride, int8_t red_byte, int8_t green_byte, int8_t blue_byte, int8_t alpha_byte) {
    char *input_ptr = input;
    char *output_ptr = output;

    while (num_pixels--) {
        uint8_t r = (red_byte < 0)   ? 0 : input_ptr[red_byte];
        uint8_t g = (green_byte < 0) ? 0 : input_ptr[green_byte];
        uint8_t b = (blue_byte < 0)  ? 0 : input_ptr[blue_byte];
        uint8_t a = (alpha_byte < 0) ? 255 : input_ptr[alpha_byte];

        *output_ptr++ = ((r >> 6) & 0x03) |
        (((g >> 6) & 0x03) << 2) |
        (((b >> 6) & 0x03) << 4) |
        (((a >> 6) & 0x03) << 6);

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

    if (!file) {
        printf("Error: no se pudo abrir %s.\r\n", filename);
        return bmp;
    }

    mos_fread(file, initial_header, 18);
    if (initial_header[0] != 'B' || initial_header[1] != 'M') {
        printf("Error: %s no es un archivo BMP valido.\r\n", filename);
        mos_fclose(file);
        return bmp;
    }

    bmp.pixels_offset = *(uint32_t *)&initial_header[10];
    bmp.main_header_size = *(uint32_t *)&initial_header[14];

    main_header = malloc(bmp.main_header_size);
    if (!main_header) {
        printf("Error: memoria insuficiente.\r\n");
        mos_fclose(file);
        return bmp;
    }

    mos_flseek(file, 14);
    mos_fread(file, main_header, bmp.main_header_size);

    bmp.bmp_width = *(int32_t *)&main_header[4];
    bmp.bmp_height = *(int32_t *)&main_header[8];
    bmp.bmp_bitdepth = *(uint16_t *)&main_header[14];
    bmp.compression = *(uint32_t *)&main_header[16];
    bmp.color_table_size = *(uint32_t *)&main_header[32];

    if (bmp.color_table_size == 0 && bmp.bmp_bitdepth == 8) {
        bmp.color_table_size = 256;
    }

    printf("BMP: %u x %u x %u bits, compresion %lu, cabecera DIB %lu bytes\r\n",
           bmp.bmp_width, bmp.bmp_height, bmp.bmp_bitdepth, bmp.compression, bmp.main_header_size);

    if (((bmp.compression == 3) || (bmp.compression == 6)) && bmp.main_header_size >= 52) {
        if (bmp.bmp_bitdepth == 32 || bmp.bmp_bitdepth == 24) {
            bmp.redBitField   = *(uint32_t *)&main_header[40];
            bmp.red_pos       = getByte(bmp.redBitField);
            bmp.greenBitField = *(uint32_t *)&main_header[44];
            bmp.green_pos     = getByte(bmp.greenBitField);
            bmp.blueBitField  = *(uint32_t *)&main_header[48];
            bmp.blue_pos      = getByte(bmp.blueBitField);
            bmp.alphaBitField = (bmp.main_header_size >= 56) ? *(uint32_t *)&main_header[52] : 0;
            bmp.alpha_pos     = getByte(bmp.alphaBitField);

            printf("Red mask:   "); print_bin(&bmp.redBitField, 4);   printf(" (byte %d)\r\n", bmp.red_pos);
            printf("Green mask: "); print_bin(&bmp.greenBitField, 4); printf(" (byte %d)\r\n", bmp.green_pos);
            printf("Blue mask:  "); print_bin(&bmp.blueBitField, 4);  printf(" (byte %d)\r\n", bmp.blue_pos);
            if (bmp.alpha_pos == -1) printf("Sin canal alfa\r\n");
            else { printf("Alpha mask: "); print_bin(&bmp.alphaBitField, 4); printf(" (byte %d)\r\n", bmp.alpha_pos); }
        }
    }

    free(main_header);
    mos_fclose(file);
    bmp.valid = true;
    return bmp;
}

bmp_info load_bmp_clean(const char *filename, uint16_t slot) {
    uint8_t file;
    FIL *fo;
    bmp_info bmp;
    char initial_header[18];
    char *main_header;
    char *row_rgba2222;
    int16_t y = 0;

    memset(&bmp, 0, sizeof(bmp));
    file = mos_fopen(filename, 0x01);

    if (!file) {
        printf("Error: no se pudo abrir %s.\r\n", filename);
        return bmp;
    }

    fo = (FIL *)mos_getfil(file);
    mos_fread(file, initial_header, 18);

    if (initial_header[0] != 'B' || initial_header[1] != 'M') {
        printf("Error: %s no es un archivo BMP valido.\r\n", filename);
        mos_fclose(file);
        return bmp;
    }

    bmp.pixels_offset = *(uint32_t *)&initial_header[10];
    bmp.main_header_size = *(uint32_t *)&initial_header[14];

    main_header = malloc(bmp.main_header_size);
    if (!main_header) {
        printf("Error: sin memoria para cabecera.\r\n");
        mos_fclose(file);
        return bmp;
    }

    mos_flseek(file, 14);
    mos_fread(file, main_header, bmp.main_header_size);

    bmp.bmp_width = *(int32_t *)&main_header[4];
    bmp.bmp_height = *(int32_t *)&main_header[8];
    bmp.bmp_bitdepth = *(uint16_t *)&main_header[14];
    bmp.compression = *(uint32_t *)&main_header[16];
    bmp.color_table_size = *(uint32_t *)&main_header[32];

    if (bmp.color_table_size == 0 && bmp.bmp_bitdepth == 8) {
        bmp.color_table_size = 256;
    }

    if (bmp.color_table_size > 0 && bmp.color_table_size <= 256) {
        mos_fread(file, bmp.color_table, bmp.color_table_size * 4);
    }

    bmp.row_padding = (4 - (bmp.bmp_width * (bmp.bmp_bitdepth / 8)) % 4) % 4;
    bmp.non_pad_row = bmp.bmp_width * bmp.bmp_bitdepth / 8;

    if ((bmp.compression != 0) && (bmp.compression != 3) && (bmp.compression != 6)) {
        printf("Compresion BMP %lu no soportada.\r\n", bmp.compression);
        free(main_header);
        mos_fclose(file);
        return bmp;
    }

    if (bmp.bmp_bitdepth == 16) {
        printf("BMP de 16 bits no soportado. Usa 8, 24 o 32 bits.\r\n");
        free(main_header);
        mos_fclose(file);
        return bmp;
    }

    row_rgba2222 = (char *)malloc(bmp.bmp_width);
    if (!row_rgba2222) {
        printf("Error: sin memoria para linea.\r\n");
        free(main_header);
        mos_fclose(file);
        return bmp;
    }

    if (((bmp.compression == 3) || (bmp.compression == 6)) && bmp.main_header_size >= 52) {
        if (bmp.bmp_bitdepth == 32 || bmp.bmp_bitdepth == 24) {
            char *src;
            bmp.redBitField   = *(uint32_t *)&main_header[40];
            bmp.red_pos       = getByte(bmp.redBitField);
            bmp.greenBitField = *(uint32_t *)&main_header[44];
            bmp.green_pos     = getByte(bmp.greenBitField);
            bmp.blueBitField  = *(uint32_t *)&main_header[48];
            bmp.blue_pos      = getByte(bmp.blueBitField);
            bmp.alphaBitField = (bmp.main_header_size >= 56 && bmp.bmp_bitdepth == 32) ? *(uint32_t *)&main_header[52] : 0;
            bmp.alpha_pos     = (bmp.bmp_bitdepth == 32) ? getByte(bmp.alphaBitField) : -1;

            src = (char *)malloc(bmp.non_pad_row);
            mos_flseek(file, bmp.pixels_offset + ((uint32_t)(bmp.bmp_height - 1) * (bmp.non_pad_row + bmp.row_padding)));
            clear_buffer(slot);

            for (y = bmp.bmp_height - 1; y >= 0; y--) {
                mos_fread(file, src, bmp.non_pad_row);
                generic8888_to_rgba2222(src, row_rgba2222, bmp.bmp_width, bmp.bmp_bitdepth / 8,
                                        bmp.red_pos, bmp.green_pos, bmp.blue_pos, bmp.alpha_pos);
                add_stream_to_buffer(slot, row_rgba2222, bmp.bmp_width);
                if (y > 0) mos_flseek(file, fo->fptr - ((bmp.non_pad_row * 2) + bmp.row_padding));
            }
            free(src);
            bmp.valid = true;
        }
    } else if (bmp.compression == 0) {
        if (bmp.bmp_bitdepth == 8) {
            int16_t x;
            uint8_t index, b, g, r;

            mos_flseek(file, bmp.pixels_offset + ((uint32_t)(bmp.bmp_height - 1) * (bmp.non_pad_row + bmp.row_padding)));
            clear_buffer(slot);

            for (y = bmp.bmp_height - 1; y >= 0; y--) {
                for (x = 0; x < bmp.bmp_width; x++) {
                    index = (uint8_t)mos_fgetc(file);
                    b = bmp.color_table[index * 4];
                    g = bmp.color_table[index * 4 + 1];
                    r = bmp.color_table[index * 4 + 2];

                    row_rgba2222[x] = (((r >> 6) & 0x03) |
                    (((g >> 6) & 0x03) << 2) |
                    (((b >> 6) & 0x03) << 4) |
                    0xC0);
                }
                add_stream_to_buffer(slot, row_rgba2222, bmp.bmp_width);
                if (y > 0) mos_flseek(file, fo->fptr - ((bmp.non_pad_row * 2) + bmp.row_padding));
            }
            bmp.valid = true;
        } else if (bmp.bmp_bitdepth == 24) {
            char *src = (char *)malloc(bmp.non_pad_row);
            mos_flseek(file, bmp.pixels_offset + ((uint32_t)(bmp.bmp_height - 1) * (bmp.non_pad_row + bmp.row_padding)));
            clear_buffer(slot);

            for (y = bmp.bmp_height - 1; y >= 0; y--) {
                mos_fread(file, src, bmp.non_pad_row);
                generic8888_to_rgba2222(src, row_rgba2222, bmp.bmp_width, 3, 2, 1, 0, -1);
                add_stream_to_buffer(slot, row_rgba2222, bmp.bmp_width);
                if (y > 0) mos_flseek(file, fo->fptr - ((bmp.non_pad_row * 2) + bmp.row_padding));
            }
            free(src);
            bmp.valid = true;
        } else if (bmp.bmp_bitdepth == 32) {
            char *src = (char *)malloc(bmp.non_pad_row);
            mos_flseek(file, bmp.pixels_offset + ((uint32_t)(bmp.bmp_height - 1) * (bmp.non_pad_row + bmp.row_padding)));
            clear_buffer(slot);

            for (y = bmp.bmp_height - 1; y >= 0; y--) {
                mos_fread(file, src, bmp.non_pad_row);
                generic8888_to_rgba2222(src, row_rgba2222, bmp.bmp_width, 4, 2, 1, 0, 3);
                add_stream_to_buffer(slot, row_rgba2222, bmp.bmp_width);
                if (y > 0) mos_flseek(file, fo->fptr - ((bmp.non_pad_row * 2) + bmp.row_padding));
            }
            free(src);
            bmp.valid = true;
        }
    }

    free(row_rgba2222);
    free(main_header);
    mos_fclose(file);
    return bmp;
}

typedef struct {
    char *file;
    uint16_t buffer;
    uint16_t x;
    uint16_t y;
    uint16_t cols;
    uint16_t rows;
    uint16_t mode;
    bool show;
    bool info;
} cli;

typedef struct {
    char **keys;
    uint8_t num_keys;
    void *ptr;
    char type; // 'i' para int, 'f' para flag, 's' para string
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
    { .keys = (char *[]){ "-mode", "-m" },   .num_keys = 2, .ptr = NULL, .type = 'i', .is_set = false }
};

void parse_args(int argc, char *argv[], cli *cli) {
    args[0].ptr = &cli->file;
    args[1].ptr = &cli->buffer;
    args[2].ptr = &cli->x;
    args[3].ptr = &cli->y;
    args[4].ptr = &cli->cols;
    args[5].ptr = &cli->rows;
    args[6].ptr = &cli->show;
    args[7].ptr = &cli->info;
    args[8].ptr = &cli->mode;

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
        // Si el argumento no empieza por '-' y aun no hay archivo asignado, usarlo como archivo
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
        printf("Uso: bmpb <archivo.bmp> [opciones]\r\n");
        printf("  -b <id>    Buffer destino (defecto 0)\r\n");
        printf("  -s         Mostrar imagen en pantalla\r\n");
        printf("  -m <modo>  Cambiar modo de video (ej. 8 para 640x480x64)\r\n");
        printf("  -x <pos>   Posicion X\r\n");
        printf("  -y <pos>   Posicion Y\r\n");
        printf("  -c <cols>  Dividir en N columnas\r\n");
        printf("  -r <rows>  Dividir en N filas\r\n");
        printf("  -i         Mostrar info del archivo BMP\r\n");
        return 0;
    }

    if (args[7].is_set) {
        print_info(params.file);
        return 0;
    }

    // Modo visor rapido (solo se paso el nombre del archivo)
    if (argc == 2 && args[0].is_set) {
        bmp = load_bmp_clean(params.file, 0);
        if (bmp.valid) {
            assign_buffer_to_bitmap(0, 1, bmp.bmp_width, bmp.bmp_height);
            vdp_cls();
            vdp_cursor_enable(false);
            uint16_t draw_x = (sv->scrWidth  > bmp.bmp_width)  ? ((sv->scrWidth  - bmp.bmp_width)  / 2) : 0;
            uint16_t draw_y = (sv->scrHeight > bmp.bmp_height) ? ((sv->scrHeight - bmp.bmp_height) / 2) : 0;
            vdp_draw(draw_x, draw_y);
            wait_any_key();
        } else {
            wait_any_key();
        }

        clear_buffer(0);
        vdp_cursor_enable(true);
        //vdp_cls();
        return 0;
    }

    // Si se especifico -mode <n>
    if (args[8].is_set) {
        vdp_set_mode((uint8_t)params.mode);
    }

    // Modo division en tilesheet (-c o -r)
    if (args[4].is_set || args[5].is_set) {
        if (!args[4].is_set) params.cols = 1;
        if (!args[5].is_set) params.rows = 1;

        uint16_t working_bufferid = params.buffer + (params.cols * params.rows) - 1;
        clear_buffer(65535);
        bmp = load_bmp_clean(params.file, working_bufferid);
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

        return 0;
    }

    // Carga normal en buffer (y dibujado opcional con -s)
    clear_buffer(65535);
    bmp = load_bmp_clean(params.file, params.buffer);
    if (!bmp.valid) return 1;

    assign_buffer_to_bitmap(params.buffer, 1, bmp.bmp_width, bmp.bmp_height);

    if (args[6].is_set)
    {
        if (!args[2].is_set) params.x = (sv->scrWidth  > bmp.bmp_width)  ? ((sv->scrWidth  - bmp.bmp_width)  / 2) : 0;
        if (!args[3].is_set) params.y = (sv->scrHeight > bmp.bmp_height) ? ((sv->scrHeight - bmp.bmp_height) / 2) : 0;
        vdp_draw(params.x, params.y);
    }

    return 0;
}
