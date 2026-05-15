#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/adc.h"
#include "pico/bootrom.h"

//arquivo .pio
#include "pio_matrix.pio.h"

//número de LEDs
#define NUM_PIXELS 25

//pino de saída
#define OUT_PIN 7

//botão de interupção
const uint button_0 = 5;
const uint button_1 = 6;

//vetor para criar imagem na matriz de led - 1
// Vetor para criar imagem multicolorida na matriz de led
// Matriz com o desenho do tabuleiro da velha (linhas brancas com 0.05 de brilho)
double desenho_jogo_da_velha[25][3] = {
    // Linha 1 (Topo): Espaço | Linha | Espaço | Linha | Espaço
    {0.05, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0},
    
    // Linha 2: Linha horizontal completa
    {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0},
    
    // Linha 3 (Meio): Espaço | Linha | Espaço | Linha | Espaço
    {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0},
    
    // Linha 4: Linha horizontal completa
    {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0},
    
    // Linha 5 (Base): Espaço | Linha | Espaço | Linha | Espaço
    {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}
};

/* Guia das posições dentro da chave {R, G, B}:
  {1.0, 0.0, 0.0} = Vermelho
  {0.0, 1.0, 0.0} = Verde
  {0.0, 0.0, 1.0} = Azul
  {0.0, 0.0, 0.0} = Apagado
*/
double desenho2[25] =   {1.0, 0.0, 0.0, 0.0, 1.0,
                        0.0, 1.0, 0.0, 1.0, 0.0, 
                        0.0, 0.0, 1.0, 0.0, 0.0,
                        0.0, 1.0, 0.0, 1.0, 0.0,
                        1.0, 0.0, 0.0, 0.0, 1.0};

//imprimir valor binário
void imprimir_binario(int num) {
 int i;
 for (i = 31; i >= 0; i--) {
  (num & (1 << i)) ? printf("1") : printf("0");
 }
}

//rotina da interrupção
static void gpio_irq_handler(uint gpio, uint32_t events){
    printf("Interrupção ocorreu no pino %d, no evento %d\n", gpio, events);
    printf("HABILITANDO O MODO GRAVAÇÃO");
	reset_usb_boot(0,0); //habilita o modo de gravação do microcontrolador
}

//rotina para definição da intensidade de cores do led
uint32_t matrix_rgb(double b, double r, double g)
{
  unsigned char R, G, B;
  R = r * 255;
  G = g * 255;
  B = b * 255;
  return (G << 24) | (R << 16) | (B << 8);
}

//rotina para acionar a matrix de leds - ws2812b
// Nova rotina para acionar a matriz de leds
void desenho_pio(double *desenho, uint32_t valor_led, PIO pio, uint sm, double r, double g, double b){
    for (int16_t i = 0; i < NUM_PIXELS; i++) {
        // Pega a intensidade (ex: 0.0, 0.3, 1.0) do vetor
        double intensidade = desenho[24-i];
        
        // Multiplica a intensidade desejada pela cor (b, r, g)
        valor_led = matrix_rgb(b * intensidade, r * intensidade, g * intensidade);
        
        pio_sm_put_blocking(pio, sm, valor_led);
    }
    imprimir_binario(valor_led);
}

//função principal
//função principal
int main()
{
    PIO pio = pio0; 
    bool ok;
    uint16_t i;
    uint32_t valor_led;
    double r = 0.0, b = 0.0 , g = 0.0;

    //coloca a frequência de clock para 128 MHz, facilitando a divisão pelo clock
    ok = set_sys_clock_khz(128000, false);

    // Inicializa todos os códigos stdio padrão que estão ligados ao binário.
    stdio_init_all();

    printf("iniciando a transmissão PIO");
    if (ok) printf("clock set to %ld\n", clock_get_hz(clk_sys));

    //configurações da PIO
    uint offset = pio_add_program(pio, &pio_matrix_program);
    uint sm = pio_claim_unused_sm(pio, true);
    pio_matrix_program_init(pio, sm, offset, OUT_PIN);

    //inicializar o botão de interrupção - GPIO5 (Botão A)
    gpio_init(button_0);
    gpio_set_dir(button_0, GPIO_IN);
    gpio_pull_up(button_0);

    //inicializar o botão - GPIO6 (Botão B)
    gpio_init(button_1);
    gpio_set_dir(button_1, GPIO_IN);
    gpio_pull_up(button_1);

    // ALTERAÇÃO 1: Comente ou apague a linha abaixo para que o Botão A não resete a placa
    // gpio_set_irq_enabled_with_callback(button_0, GPIO_IRQ_EDGE_FALL, 1, & gpio_irq_handler);

    // (OPCIONAL) Se quiser passar a função de reset para o Botão B, descomente a linha abaixo:
    // gpio_set_irq_enabled_with_callback(button_1, GPIO_IRQ_EDGE_FALL, 1, & gpio_irq_handler);

 while (true) {
    
        // Lê o Botão A (nível alto significa que NÃO está apertado)
        if(gpio_get(button_0)) 
        {
            // Define a cor para o desenho 1 (Ex: Verde)
            // Lembre-se que a ordem dos seus parâmetros no código atual é (b, r, g) na declaração, 
            // mas na chamada original você declarou como (r, g, b) no escopo local. 
            // Para evitar confusão, vamos passar os valores diretos para r, g, b:
            double red = 0.5;
            double green = 0.5; // Verde no máximo (que será escalonado pelo vetor)
            double blue = 0.5;
            
            desenho_pio(desenho_jogo_da_velha, valor_led, pio, sm, red, green, blue);
        }
        else // (nível baixo significa que o Botão A ESTÁ apertado)
        {
            // Define a cor para o desenho 2 (Ex: Roxo/Magenta misturando Vermelho e Azul)
            double red = 1.0;
            double green = 0.0;
            double blue = 1.0;
            
            desenho_pio(desenho2, valor_led, pio, sm, red, green, blue);
        }

        sleep_ms(500);
        printf("\nfrequência de clock %ld\r\n", clock_get_hz(clk_sys));
    }
}