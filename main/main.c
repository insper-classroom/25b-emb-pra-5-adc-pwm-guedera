#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include <stdio.h>
#include "pico/stdlib.h"
#include "adc.h"

#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"

#include "pico/stdlib.h"
#include "pins.h"
#include "ssd1306.h"

#define UART_TX_PIN 0
#define UART_RX_PIN 1

// === Definições para SSD1306 ===
ssd1306_t disp;


QueueHandle_t xQueueBtn, xQueueADC;

// == funcoes de inicializacao ===
void btn_callback(uint gpio, uint32_t events) {
    if (events & GPIO_IRQ_EDGE_FALL) xQueueSendFromISR(xQueueBtn, &gpio, 0);
}

void oled_display_init(void) {
    i2c_init(i2c1, 400000);
    gpio_set_function(2, GPIO_FUNC_I2C);
    gpio_set_function(3, GPIO_FUNC_I2C);
    gpio_pull_up(2);
    gpio_pull_up(3);

    disp.external_vcc = false;
    ssd1306_init(&disp, 128, 64, 0x3C, i2c1);
    ssd1306_clear(&disp);
    ssd1306_show(&disp);
}

void btns_init(void) {
    gpio_init(BTN_PIN_R);
    gpio_set_dir(BTN_PIN_R, GPIO_IN);
    gpio_pull_up(BTN_PIN_R);

    gpio_init(BTN_PIN_G);
    gpio_set_dir(BTN_PIN_G, GPIO_IN);
    gpio_pull_up(BTN_PIN_G);

    gpio_init(BTN_PIN_B);
    gpio_set_dir(BTN_PIN_B, GPIO_IN);
    gpio_pull_up(BTN_PIN_B);

    gpio_set_irq_enabled_with_callback(BTN_PIN_R,
                                       GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
                                       true, &btn_callback);
    gpio_set_irq_enabled(BTN_PIN_G, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
                         true);
    gpio_set_irq_enabled(BTN_PIN_B, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
                         true);
}

void led_rgb_init(void) {
    gpio_init(LED_PIN_R);
    gpio_set_dir(LED_PIN_R, GPIO_OUT);
    gpio_put(LED_PIN_R, 1);

    gpio_init(LED_PIN_G);
    gpio_set_dir(LED_PIN_G, GPIO_OUT);
    gpio_put(LED_PIN_G, 1);

    gpio_init(LED_PIN_B);
    gpio_set_dir(LED_PIN_B, GPIO_OUT);
    gpio_put(LED_PIN_B, 1);
}

void task_1(void *p) {
    btns_init();
    led_rgb_init();
    oled_display_init();

    uint btn_data;

    while (1) {
        if (xQueueReceive(xQueueBtn, &btn_data, pdMS_TO_TICKS(2000))) {
            printf("btn: %d \n", btn_data);

            switch (btn_data) {
                case BTN_PIN_B:
                    gpio_put(LED_PIN_B, 0);
                    ssd1306_draw_string(&disp, 8, 0, 2, "BLUE");
                    ssd1306_show(&disp);
                    break;
                case BTN_PIN_G:
                    gpio_put(LED_PIN_G, 0);
                    ssd1306_draw_string(&disp, 8, 24, 2, "GREEN");
                    ssd1306_show(&disp);
                    break;
                case BTN_PIN_R:
                    gpio_put(LED_PIN_R, 0);

                    ssd1306_draw_string(&disp, 8, 48, 2, "RED");
                    ssd1306_show(&disp);
                    break;
                default:
                    // Handle other buttons if needed
                    break;
            }
        } else {
            ssd1306_clear(&disp);
            ssd1306_show(&disp);
            gpio_put(LED_PIN_R, 1);
            gpio_put(LED_PIN_G, 1);
            gpio_put(LED_PIN_B, 1);
        }
    }
}
// === Funcoes do ADC ===


int media_movel_x(uint16_t n, int index){
    static int buffer[5] = {0, 0 ,0 ,0 ,0};
    static int soma = 0;

    // if (soma!=0){
    //     printf("%d\n", (soma/5));
    // }
    soma = soma - buffer[index];
    buffer[index] = n;
    
    soma+=buffer[index];
    return soma/5;
}


int media_movel_y(uint16_t n, int index){
    static int buffer[5] = {0, 0 ,0 ,0 ,0};
    static int soma = 0;

    // if (soma!=0){
    //     printf("%d\n", (soma/5));
    // }
    soma = soma - buffer[index];
    buffer[index] = n;
    
    soma+=buffer[index];
    return soma/5;
}

void y_task(void *p){

    adc_gpio_init(27); // gpio 27
    static int i = 0;
    static adc_t adc;
    adc.axis = 1;
    // float conversion_factor =  3.3/(1<<12);

    
    while(1){
        adc_select_input(1);
        uint16_t result = adc_read();  
        // printf("result:%d\n", result);

        
        int result_media_mov = media_movel_y(result,i);

        // primeira normalizacao:
        result_media_mov = result_media_mov - (((1<<12)/2) - 1);

        // segunda normalizacao:
        result_media_mov = (result_media_mov)/8 ; 
        
        if ((result_media_mov > -30) &&(result_media_mov < 30)){
            adc.val= 0;
        }else{
            adc.val = -result_media_mov;
            // printf("adc.val : %d\n", result_media_mov);
        }
    
       if (adc.val != 0){

            xQueueSend(xQueueADC,&adc,0);
        }


        // index circular
        i = (i+1)%5;


        vTaskDelay(pdMS_TO_TICKS(11));
    }
}

void x_task(void *p){

    adc_gpio_init(26); // gpio 26
    static int i = 0;
    static adc_t adc;
    adc.axis = 0;
    // float conversion_factor =  3.3/(1<<12);

    while(1){
        adc_select_input(0); 
        uint16_t result = adc_read();  

        // printf("result:%d\n", result);

        int result_media_mov = media_movel_x(result,i);

        // primeira normalizacao:
        result_media_mov = result_media_mov - (((1<<12)/2) - 1);

        // segunda normalizacao:
        result_media_mov = (result_media_mov)/8 ; 

        
        if ((result_media_mov > -30) &&(result_media_mov < 30)){
            adc.val = 0;
            // printf("adc.val : 0\n");
            
        }else{
            adc.val = result_media_mov;
            // printf("adc.val : %d\n", result_media_mov);
        }
        
        if (adc.val != 0){

            xQueueSend(xQueueADC,&adc,0);
        }

        // index circular
        i = (i+1)%5;


        vTaskDelay(pdMS_TO_TICKS(10));
    }


}


void uart_task(void *p){
    adc_t adc;
    uart_init(uart0, 115200);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);
    
    while(1){

        if(xQueueReceive(xQueueADC, &adc, portMAX_DELAY)){
            // printf("%d , %d\n", adc.axis, adc.val);

            // byte de sincronismo
            uart_putc_raw(uart0, 0xFF);

            // byte representando eixo
            uart_putc_raw(uart0, adc.axis);

            // LSB
            uart_putc_raw(uart0, adc.val);
            // MSB
            uart_putc_raw(uart0, adc.val >> 8);

            // stop byte
            // uart_putc_raw(uart0, -1);
        }
        
                
    }
}




int main() {
    stdio_init_all();
    adc_init();

    xQueueBtn = xQueueCreate(32, sizeof(uint));
    xQueueADC = xQueueCreate(10, sizeof(adc_t));

    xTaskCreate(task_1, "Task 1", 8192, NULL, 1, NULL);
    xTaskCreate(x_task, "Task 2", 1024, NULL, 1, NULL);
    xTaskCreate(y_task, "Task 3", 1024, NULL, 1, NULL);
    xTaskCreate(uart_task, "Task 4", 1024, NULL, 1, NULL);


    vTaskStartScheduler();

    while (true);
}