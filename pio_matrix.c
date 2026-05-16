#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/adc.h"
#include "pico/bootrom.h"

#include "pio_matrix.pio.h"

#define NUM_PIXELS 25
#define OUT_PIN 7

#define INTENSIDADE 0.15

const uint BUTTON_A = 5;
const uint JOYSTICK_X = 26;
const uint JOYSTICK_Y = 27;

int tabuleiro[3][3] = {0};
int cursor_x = 1;
int cursor_y = 1;
int jogador_atual = 1;

double led_buffer[25][3] = {0};

static void gpio_irq_handler(uint gpio, uint32_t events){
    reset_usb_boot(0,0); 
}

uint32_t matrix_rgb(double b, double r, double g) {
    unsigned char R = r * 255 * INTENSIDADE;
    unsigned char G = g * 255 * INTENSIDADE;
    unsigned char B = b * 255 * INTENSIDADE;
    return (G << 24) | (R << 16) | (B << 8);
}

void limpar_buffer() {
    for(int i=0; i<25; i++) {
        led_buffer[i][0] = 0.0;
        led_buffer[i][1] = 0.0;
        led_buffer[i][2] = 0.0;
    }
}

void set_pixel(int x, int y, double r, double g, double b) {
    if (x < 0 || x > 4 || y < 0 || y > 4) return;
    
    int linha = 4 - y;
    int index;
    if (linha % 2 == 0) {
        index = linha * 5 + (4 - x);
    } else {
        index = linha * 5 + x;
    }
    
    led_buffer[index][0] = r;
    led_buffer[index][1] = g;
    led_buffer[index][2] = b;
}

void atualizar_matriz(PIO pio, uint sm) {
    for (int i = 0; i < NUM_PIXELS; i++) {
        double r = led_buffer[i][0];
        double g = led_buffer[i][1];
        double b = led_buffer[i][2];
        pio_sm_put_blocking(pio, sm, matrix_rgb(b, r, g));
    }
}

int checar_vencedor() {
    for(int i=0; i<3; i++) {
        if(tabuleiro[i][0] != 0 && tabuleiro[i][0] == tabuleiro[i][1] && tabuleiro[i][1] == tabuleiro[i][2]) return tabuleiro[i][0];
        if(tabuleiro[0][i] != 0 && tabuleiro[0][i] == tabuleiro[1][i] && tabuleiro[1][i] == tabuleiro[2][i]) return tabuleiro[0][i];
    }
    if(tabuleiro[0][0] != 0 && tabuleiro[0][0] == tabuleiro[1][1] && tabuleiro[1][1] == tabuleiro[2][2]) return tabuleiro[0][0];
    if(tabuleiro[0][2] != 0 && tabuleiro[0][2] == tabuleiro[1][1] && tabuleiro[1][1] == tabuleiro[2][0]) return tabuleiro[0][2];
    
    return 0;
}

void resetar_jogo() {
    for(int y=0; y<3; y++) {
        for(int x=0; x<3; x++) {
            tabuleiro[y][x] = 0;
        }
    }
    cursor_x = 1;
    cursor_y = 1;
    jogador_atual = 1;
}

int main() {
    PIO pio = pio0; 
    set_sys_clock_khz(128000, false);
    stdio_init_all();

    uint offset = pio_add_program(pio, &pio_matrix_program);
    uint sm = pio_claim_unused_sm(pio, true);
    pio_matrix_program_init(pio, sm, offset, OUT_PIN);

    adc_init();
    adc_gpio_init(JOYSTICK_X);
    adc_gpio_init(JOYSTICK_Y);

    gpio_init(BUTTON_A);
    gpio_set_dir(BUTTON_A, GPIO_IN);
    gpio_pull_up(BUTTON_A);

    bool joy_movido = false;
    bool botao_pressionado = false;

    while (true) {
        adc_select_input(0);
        uint16_t vry = adc_read();
        
        adc_select_input(1);
        uint16_t vrx = adc_read();

        if (vry > 3000 && !joy_movido) { cursor_y = (cursor_y > 0) ? cursor_y - 1 : 0; joy_movido = true; }
        else if (vry < 1000 && !joy_movido) { cursor_y = (cursor_y < 2) ? cursor_y + 1 : 2; joy_movido = true; }
        else if (vrx < 1000 && !joy_movido) { cursor_x = (cursor_x > 0) ? cursor_x - 1 : 0; joy_movido = true; }
        else if (vrx > 3000 && !joy_movido) { cursor_x = (cursor_x < 2) ? cursor_x + 1 : 2; joy_movido = true; }
        else if (vry >= 1000 && vry <= 3000 && vrx >= 1000 && vrx <= 3000) { joy_movido = false; }

        if (!gpio_get(BUTTON_A) && !botao_pressionado) {
            botao_pressionado = true;
            
            if (tabuleiro[cursor_y][cursor_x] == 0) {
                tabuleiro[cursor_y][cursor_x] = jogador_atual;
                
                int vencedor = checar_vencedor();
                if (vencedor != 0) {
                    for(int i=0; i<25; i++) {
                        if(vencedor == 1) led_buffer[i][0] = 1.0;
                        else led_buffer[i][2] = 1.0;
                    }
                    atualizar_matriz(pio, sm);
                    sleep_ms(2000);
                    resetar_jogo();
                    continue;
                }

                jogador_atual = (jogador_atual == 1) ? 2 : 1;
            }
        } else if (gpio_get(BUTTON_A)) {
            botao_pressionado = false;
        }

        limpar_buffer();

        for(int i=0; i<5; i++) {
            set_pixel(1, i, 0.05, 0.05, 0.05);
            set_pixel(3, i, 0.05, 0.05, 0.05);
            set_pixel(i, 1, 0.05, 0.05, 0.05);
            set_pixel(i, 3, 0.05, 0.05, 0.05);
        }

        for(int y=0; y<3; y++) {
            for(int x=0; x<3; x++) {
                if (tabuleiro[y][x] == 1) set_pixel(x * 2, y * 2, 0.5, 0.0, 0.0);
                if (tabuleiro[y][x] == 2) set_pixel(x * 2, y * 2, 0.0, 0.0, 0.5);
            }
        }

        bool piscar = (time_us_32() / 200000) % 2;
        if (piscar) {
            if (jogador_atual == 1) set_pixel(cursor_x * 2, cursor_y * 2, 1.0, 0.0, 0.0);
            else set_pixel(cursor_x * 2, cursor_y * 2, 0.0, 0.0, 1.0);
        } else if (tabuleiro[cursor_y][cursor_x] != 0) {
            set_pixel(cursor_x * 2, cursor_y * 2, 0.1, 0.1, 0.1); 
        }

        atualizar_matriz(pio, sm);
        sleep_ms(50);
    }
}