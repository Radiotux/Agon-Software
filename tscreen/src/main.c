// A screen test for Agon microomputers

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <agon/vdp.h>
#include <agon/mos.h>

#define SCREEN_MODE 27
#define TOTAL_COLORS 64
#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 256
#define WHITE_COLOR 63

// Índices de paleta dedicados al efecto Cooper
#define FIRST_COOPER_INDEX 32
#define TOTAL_COOPER_LINES 30

#define send_vdu(b) putch(b)

void set_vdp_custom_palette(uint8_t logical_color, uint8_t r, uint8_t g, uint8_t b) {
    send_vdu(19);
    send_vdu(logical_color);
    send_vdu(255);
    send_vdu(r);
    send_vdu(g);
    send_vdu(b);
}

void set_text_position(uint8_t col, uint8_t row) {
    send_vdu(31);
    send_vdu(col);
    send_vdu(row);
}

// Subrutinas auxiliares de dibujo para limpiar el bloque main
void draw_grid(uint8_t color, int spacing_x, int spacing_y) {
    vdp_set_graphics_fg_colour(0, color);
    for (int x = 0; x <= SCREEN_WIDTH; x += spacing_x) vdp_line(x, 0, x, SCREEN_HEIGHT);
    for (int y = 0; y <= SCREEN_HEIGHT; y += spacing_y) vdp_line(0, y, SCREEN_WIDTH, y);
}

void draw_corner_circles(uint8_t color) {
    vdp_set_graphics_fg_colour(0, color);
    vdp_circle(40, 32, 20);
    vdp_circle(600, 32, 20);
    vdp_circle(40, 224, 20);
    vdp_circle(600, 224, 20);
}

void draw_64_bars(void) {
    int bar_width = SCREEN_WIDTH / TOTAL_COLORS;
    for (int i = 0; i < TOTAL_COLORS; i++) {
        vdp_set_graphics_fg_colour(0, i);
        vdp_filled_rectangle(i * bar_width, 40, (i * bar_width) + bar_width, 120);
    }
}

int main(void)
{
    vdp_mode(SCREEN_MODE);
    vdp_cursor_enable(false);
    vdp_clear_screen();
    vdp_set_pixel_coordinates();

    int current_test = 1;
    bool force_redraw = true;
    uint32_t frame_counter = 0;

    // 7. BUCLE INTERACTIVO DE LA SUITE DE DIAGNÓSTICO
    while (true) {
        int key = vdp_getKeyCode();

        if (key == 27) break; // ESC para salir a MOS

        // Detectar tecla ESPACIO (ASCII 32) para avanzar el test
        if (key == 32) {
            // --- ANTIRREBOTE DE HARDWARE NATIVO ---
            // Forzamos un bucle que consuma caracteres y espere hasta que
            // vdp_getKeyCode() devuelva 0 (lo que significa que soltaste la tecla espacio)
            while (vdp_getKeyCode() == 32 || vdp_getKeyCode() > 0) {
                for (volatile int i = 0; i < 200; i++); // Pequeña pausa de estabilización
            }

            current_test++;
            if (current_test > 6) current_test = 1;
            vdp_clear_screen();
            force_redraw = true;
        }


        // Renderizado único estático o actualización dinámica por estados
        if (force_redraw || current_test == 3) {

            // Imprimir cabecera informativa compartida
            send_vdu(17); send_vdu(WHITE_COLOR);
            set_text_position(2, 2);
            printf("Screen diagnostics - TEST %d/6  (Press space to change. Esc key to exit)", current_test);

            switch (current_test) {

                case 1: // Test 1: Patrón de colores en franjas gruesas (EGA/VGA clásico)
                    if (force_redraw) {
                        int thick_width = SCREEN_WIDTH / 8;
                        uint8_t basic_palette[] = {1, 2, 4, 3, 5, 6, 7, 63}; // Colores primarios base
                        for (int i = 0; i < 8; i++) {
                            vdp_set_graphics_fg_colour(0, basic_palette[i]);
                            vdp_filled_rectangle(i * thick_width, 60, (i * thick_width) + thick_width, 200);
                        }
                        force_redraw = false;
                    }
                    break;

                case 2: // Test 2: Patrón puro de los 64 colores lineales del VDP
                    if (force_redraw) {
                        draw_64_bars();
                        force_redraw = false;
                    }
                    break;

                case 3: // Test 3: Patrón de 64 colores más la barra Cooper dinámica
                    if (force_redraw) {
                        draw_64_bars();
                        // Trazar las líneas físicas fijas del Cooper
                        for (int i = 0; i < TOTAL_COOPER_LINES; i++) {
                            vdp_set_graphics_fg_colour(0, FIRST_COOPER_INDEX + i);
                            vdp_line(0, 150 + i, SCREEN_WIDTH, 150 + i);
                        }
                        force_redraw = false;
                    }
                    // Animación en tiempo real modificando los registros de paleta con balance RGB corregido
                    for (int i = 0; i < TOTAL_COOPER_LINES; i++) {
                        int wave_index = (i + frame_counter) % TOTAL_COOPER_LINES;
                        int half = TOTAL_COOPER_LINES / 2;
                        int step = (wave_index < half) ? wave_index : (TOTAL_COOPER_LINES - 1 - wave_index);

                        // Balance optimizado para paletas indexadas de 6 bits (Modo 27):
                        // El Rojo se mantiene alto y el Verde sube exponencialmente para forzar el matiz anaranjado/cobre.
                        uint8_t r = 140 + (step * 7);  // Escala suave de Rojo (140 a 245)
                        uint8_t g = 60 + (step * 10);  // ¡Aumentado! Escala de Verde (60 a 210) para romper el truncamiento
                        uint8_t b = 10 + (step * 2);   // Pizca mínima de Azul para dar brillo metálico en el centro

                        set_vdp_custom_palette(FIRST_COOPER_INDEX + i, r, g, b);
                    }
                    frame_counter++;

                    break;

                case 4: // Test 4: Grilla blanca para líneas, intersecciones en AZUL y fondo negro
                    if (force_redraw) {
                        // 1. Dibujar líneas de la grilla principal en blanco (63)
                        draw_grid(WHITE_COLOR, 40, 32);

                        // 2. Marcar las intersecciones con cruces en AZUL puro (Color 2)
                        vdp_set_graphics_fg_colour(0, 2);

                        // Recorrer los puntos de cruce internos de la grilla
                        for (int x = 40; x < SCREEN_WIDTH; x += 40) {
                            for (int y = 32; y < SCREEN_HEIGHT; y += 32) {
                                // Dibujar el punto central de la intersección
                                vdp_point(x, y);
                                // Engrosar dibujando píxeles adyacentes para formar una cruz visible
                                vdp_point(x - 1, y);
                                vdp_point(x + 1, y);
                                vdp_point(x, y - 1);
                                vdp_point(x, y + 1);
                            }
                        }
                        force_redraw = false;
                    }
                    break;


                case 5: // Test 5: Carta de ajuste con cuadrículas de alta densidad (pequeñas)
                    if (force_redraw) {
                        draw_grid(11, 20, 16); // Grilla densa en color cian/celeste
                        draw_corner_circles(WHITE_COLOR);
                        force_redraw = false;
                    }
                    break;

                case 6: // Test 6: Barras de fondo con patrón menos denso de cuadros de ajuste alternados
                    if (force_redraw) {
                        draw_grid(2, 80, 64); // Grilla ancha azul
                        // Dibujar bloques de color de fondo alternados espaciados
                        for (int i = 0; i < 4; i++) {
                            vdp_set_graphics_fg_colour(0, 1 + i);
                            vdp_filled_rectangle((i * 160) + 20, 100, (i * 160) + 140, 180);
                        }
                        force_redraw = false;
                    }
                    break;
            }
        }

        // Pequeño delay volátil para controlar el timing general en el emulador
        for (volatile int delay = 0; delay < 1200; delay++);
    }

    // Restaurar entorno limpio de MOS
    vdp_mode(SCREEN_MODE);
    vdp_clear_screen();
    vdp_cursor_enable(true);

    return 0;
}
