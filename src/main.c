#include <stdint.h>
#include <stdbool.h>

#define REG8(addr) (*(volatile uint8_t *)(addr))

/* Clock & Flash/EEPROM */
#define CLK_CKDIVR      REG8(0x50C6)
#define FLASH_IAPSR     REG8(0x505F)
#define FLASH_DUKR      REG8(0x5064)
#define EEPROM_BASE     ((uint16_t)0x4000)

/* GPIO */
#define GPIOA_ODR       REG8(0x5000)
#define GPIOA_DDR       REG8(0x5002)
#define GPIOA_CR1       REG8(0x5003)
#define GPIOA_CR2       REG8(0x5004)

#define GPIOB_ODR       REG8(0x5005)
#define GPIOB_IDR       REG8(0x5006)
#define GPIOB_DDR       REG8(0x5007)
#define GPIOB_CR1       REG8(0x5008)
#define GPIOB_CR2       REG8(0x5009)

#define GPIOC_ODR       REG8(0x500A)
#define GPIOC_DDR       REG8(0x500C)
#define GPIOC_CR1       REG8(0x500D)
#define GPIOC_CR2       REG8(0x500E)

#define GPIOD_IDR       REG8(0x5010)
#define GPIOD_DDR       REG8(0x5011)
#define GPIOD_CR1       REG8(0x5012)
#define GPIOD_CR2       REG8(0x5013)

#define GPIOE_IDR       REG8(0x5015)
#define GPIOE_DDR       REG8(0x5016)
#define GPIOE_CR1       REG8(0x5017)
#define GPIOE_CR2       REG8(0x5018)

#define GPIOF_ODR       REG8(0x5019)
#define GPIOF_DDR       REG8(0x501B)
#define GPIOF_CR1       REG8(0x501C)
#define GPIOF_CR2       REG8(0x501D)

/* ADC1 */
#define ADC1_CSR        REG8(0x5400)
#define ADC1_CR1        REG8(0x5401)
#define ADC1_CR2        REG8(0x5402)
#define ADC1_CR3        REG8(0x5403)
#define ADC1_DRH        REG8(0x5404)
#define ADC1_DRL        REG8(0x5405)
#define ADC1_TDRL       REG8(0x5407)

/* Board pin mapping */
#define RELAY_TIEN_BIT  (1 << 4) /* PF4 */
#define RELAY_LUI_BIT   (1 << 7) /* PB7 */
#define COI_BIT         (1 << 3) /* PA3 */
#define LED_LCD_BIT     (1 << 6) /* PB6 */

#define VT1_PRESSED()   (!(GPIOB_IDR & (1 << 4))) /* PB4 */
#define VT2_PRESSED()   (!(GPIOB_IDR & (1 << 5))) /* PB5 */
#define VT3_PRESSED()   (!(GPIOD_IDR & (1 << 0))) /* PD0 */
#define VT4_PRESSED()   (!(GPIOD_IDR & (1 << 2))) /* PD2 */
#define VT5_PRESSED()   (!(GPIOD_IDR & (1 << 3))) /* PD3 */
#define VT6_PRESSED()   (!(GPIOD_IDR & (1 << 4))) /* PD4 */
#define VT7_PRESSED()   (!(GPIOE_IDR & (1 << 5))) /* PE5 */

#define LCD_RS_BIT      (1 << 1) /* PC1 */
#define LCD_RW_BIT      (1 << 2) /* PC2 */
#define LCD_EN_BIT      (1 << 3) /* PC3 */
#define LCD_MASK        0xFE     /* PC1..PC7 */

/* Calibration for Vmotion LA03P 400mm (10k pot feedback) */
#define ADC_AT_0_PERCENT    8U
#define ADC_AT_100_PERCENT  474U
#define STROKE_MM           400UL

static uint16_t position_adc[7];
static uint8_t current_target = 0xFF;
static bool setup_mode = false;
static uint8_t setup_index = 0;
static uint8_t motor_pol = 1;

static uint16_t adc_to_percent(uint16_t adc) {
    if (adc <= ADC_AT_0_PERCENT) return 0;
    if (adc >= ADC_AT_100_PERCENT) return 100;
    return (uint16_t)(((uint32_t)(adc - ADC_AT_0_PERCENT) * 100UL +
        ((ADC_AT_100_PERCENT - ADC_AT_0_PERCENT) / 2U)) /
        (ADC_AT_100_PERCENT - ADC_AT_0_PERCENT));
}

static uint16_t adc_to_mm(uint16_t adc) {
    if (adc <= ADC_AT_0_PERCENT) return 0;
    if (adc >= ADC_AT_100_PERCENT) return (uint16_t)STROKE_MM;
    return (uint16_t)(((uint32_t)(adc - ADC_AT_0_PERCENT) * STROKE_MM +
        ((ADC_AT_100_PERCENT - ADC_AT_0_PERCENT) / 2U)) /
        (ADC_AT_100_PERCENT - ADC_AT_0_PERCENT));
}

static void delay_ms(uint16_t ms) {
    while (ms--) {
        uint16_t i;
        for (i = 0; i < 1600; i++) {
            __asm__("nop");
        }
    }
}

static void motor_stop(void) {
    GPIOF_ODR &= (uint8_t)~RELAY_TIEN_BIT;
    GPIOB_ODR &= (uint8_t)~RELAY_LUI_BIT;
}

static void motor_forward(void) {
    GPIOF_ODR |= RELAY_TIEN_BIT;
    GPIOB_ODR &= (uint8_t)~RELAY_LUI_BIT;
}

static void motor_backward(void) {
    GPIOB_ODR |= RELAY_LUI_BIT;
    GPIOF_ODR &= (uint8_t)~RELAY_TIEN_BIT;
}

static void beep(void) {
    GPIOA_ODR |= COI_BIT;
    delay_ms(100);
    GPIOA_ODR &= (uint8_t)~COI_BIT;
}

static void lcd_send4bit(uint8_t data) {
    GPIOC_ODR = (uint8_t)((GPIOC_ODR & 0x0F) | ((data & 0x0F) << 4));
    GPIOC_ODR |= LCD_EN_BIT;
    delay_ms(1);
    GPIOC_ODR &= (uint8_t)~LCD_EN_BIT;
    delay_ms(1);
}

static void lcd_cmd(uint8_t cmd) {
    GPIOC_ODR &= (uint8_t)~(LCD_RS_BIT | LCD_RW_BIT);
    lcd_send4bit(cmd >> 4);
    lcd_send4bit(cmd & 0x0F);
}

static void lcd_char(char c) {
    GPIOC_ODR |= LCD_RS_BIT;
    GPIOC_ODR &= (uint8_t)~LCD_RW_BIT;
    lcd_send4bit((uint8_t)c >> 4);
    lcd_send4bit((uint8_t)c & 0x0F);
}

static void lcd_puts(const char *s) {
    while (*s) lcd_char(*s++);
}

static void lcd_clear(void) {
    lcd_cmd(0x01);
    delay_ms(2);
}

static void lcd_gotoxy(uint8_t x, uint8_t y) {
    lcd_cmd((uint8_t)((y == 0 ? 0x80 : 0xC0) + x));
}

static void lcd_putnum3(uint16_t val) {
    lcd_char((char)('0' + (val / 100) % 10));
    lcd_char((char)('0' + (val / 10) % 10));
    lcd_char((char)('0' + (val % 10)));
}

static void lcd_putnum(uint16_t val) {
    char buf[6];
    uint8_t i = 0;
    if (val == 0) {
        lcd_char('0');
        return;
    }
    while (val > 0 && i < 5) {
        buf[i++] = (char)((val % 10) + '0');
        val /= 10;
    }
    while (i--) lcd_char(buf[i]);
}

static void lcd_init(void) {
    GPIOC_ODR &= (uint8_t)~LCD_MASK;
    GPIOC_DDR |= LCD_MASK;
    GPIOC_CR1 |= LCD_MASK;
    GPIOC_CR2 |= LCD_MASK;

    delay_ms(20);
    lcd_send4bit(0x03); delay_ms(5);
    lcd_send4bit(0x03); delay_ms(5);
    lcd_send4bit(0x03); delay_ms(5);
    lcd_send4bit(0x02); delay_ms(5);
    lcd_cmd(0x28);
    lcd_cmd(0x0C);
    lcd_cmd(0x06);
    lcd_cmd(0x01);
    delay_ms(5);
}

static void adc_init_ch3(void) {
    GPIOB_DDR &= (uint8_t)~(1 << 3);
    GPIOB_CR1 &= (uint8_t)~(1 << 3);
    GPIOB_CR2 &= (uint8_t)~(1 << 3);

    ADC1_CSR = 0x03;
    ADC1_CR2 = 0x08;
    ADC1_CR3 = 0x00;
    ADC1_TDRL |= (1 << 3);
    ADC1_CR1 = 0x21;
    delay_ms(1);
}

static uint16_t read_adc(void) {
    uint32_t sum = 0;
    uint8_t i;
    for (i = 0; i < 20; i++) {
        uint8_t l, h;
        ADC1_CSR = 0x03;
        ADC1_CR1 |= 0x01;
        while (!(ADC1_CSR & 0x80));
        l = ADC1_DRL;
        h = ADC1_DRH;
        sum += (uint16_t)(((uint16_t)h << 8) | l);
    }
    return (uint16_t)(sum / 20);
}

static bool reach(uint16_t adc_val, uint8_t target) {
    uint16_t target_adc = position_adc[target];
    uint16_t diff = (adc_val >= target_adc) ? (adc_val - target_adc) : (target_adc - adc_val);
    return (diff <= 5);
}

static uint16_t eeprom_read(uint8_t index) {
    uint16_t addr = (uint16_t)(EEPROM_BASE + index * 2);
    uint8_t high = REG8(addr);
    uint8_t low  = REG8(addr + 1);
    return (uint16_t)(((uint16_t)high << 8) | low);
}

static void eeprom_write(uint8_t index, uint16_t value) {
    uint16_t addr = (uint16_t)(EEPROM_BASE + index * 2);
    uint16_t t;

    FLASH_DUKR = 0xAE;
    FLASH_DUKR = 0x56;
    t = 50000;
    while (!(FLASH_IAPSR & 0x08) && --t);

    REG8(addr) = (uint8_t)(value >> 8);
    t = 50000;
    while (!(FLASH_IAPSR & 0x05) && --t);

    REG8(addr + 1) = (uint8_t)(value & 0xFF);
    t = 50000;
    while (!(FLASH_IAPSR & 0x05) && --t);

    FLASH_IAPSR &= (uint8_t)~0x08;
}

static void check_position_buttons(void) {
    static bool lock[7] = {0, 0, 0, 0, 0, 0, 0};
    uint8_t states[7];
    uint8_t i;

    states[0] = VT1_PRESSED();
    states[1] = VT2_PRESSED();
    states[2] = VT3_PRESSED();
    states[3] = VT4_PRESSED();
    states[4] = VT5_PRESSED();
    states[5] = VT6_PRESSED();
    states[6] = VT7_PRESSED();

    for (i = 0; i < 7; i++) {
        if (states[i] && !lock[i]) {
            current_target = i;
            lock[i] = 1;
            beep();
        }
        if (!states[i]) {
            lock[i] = 0;
        }
    }
}

static void save_current_position(uint8_t index) {
    uint16_t adc_val = read_adc();
    position_adc[index] = adc_val;
    eeprom_write(index, adc_val);
    lcd_clear();
    lcd_puts("Da luu VT");
    lcd_putnum((uint16_t)(index + 1));
    lcd_gotoxy(0, 1);
    lcd_puts("Vi tri: ");
    lcd_putnum3(adc_to_mm(adc_val));
    lcd_puts("mm");
    beep();
    delay_ms(700);
}

static uint8_t check_enter_setup_combo(uint16_t ms_required) {
    uint16_t cnt = 0;
    while (VT1_PRESSED() && VT2_PRESSED()) {
        delay_ms(10);
        cnt += 10;
        if (cnt >= ms_required) return 1;
    }
    return 0;
}

static uint8_t check_hold_exit_setup(uint16_t ms_required) {
    uint16_t cnt = 0;
    while (VT2_PRESSED()) {
        delay_ms(10);
        cnt += 10;
        if (cnt >= ms_required) return 1;
    }
    return 0;
}

static void display_live_adc(uint16_t adc_val) {
    uint16_t mm  = adc_to_mm(adc_val);
    uint16_t pct = adc_to_percent(adc_val);
    lcd_gotoxy(0, 1);
    lcd_putnum3(mm);
    lcd_puts("mm   HT:");
    if (pct < 100) lcd_char(' ');
    if (pct < 10)  lcd_char(' ');
    lcd_putnum(pct);
    lcd_puts("% ");
}

void main(void) {
    uint16_t adc_val = 0;
    uint8_t i;

    CLK_CKDIVR = 0x00;

    GPIOF_ODR &= (uint8_t)~RELAY_TIEN_BIT;
    GPIOF_DDR |= RELAY_TIEN_BIT;
    GPIOF_CR1 |= RELAY_TIEN_BIT;
    GPIOF_CR2 |= RELAY_TIEN_BIT;

    GPIOB_ODR &= (uint8_t)~(RELAY_LUI_BIT | LED_LCD_BIT);
    GPIOB_DDR |= (RELAY_LUI_BIT | LED_LCD_BIT);
    GPIOB_CR1 |= (RELAY_LUI_BIT | LED_LCD_BIT);
    GPIOB_CR2 |= (RELAY_LUI_BIT | LED_LCD_BIT);

    GPIOA_ODR &= (uint8_t)~COI_BIT;
    GPIOA_DDR |= COI_BIT;
    GPIOA_CR1 |= COI_BIT;
    GPIOA_CR2 |= COI_BIT;

    GPIOB_DDR &= (uint8_t)~((1 << 4) | (1 << 5));
    GPIOB_CR1 |= ((1 << 4) | (1 << 5));
    GPIOB_CR2 &= (uint8_t)~((1 << 4) | (1 << 5));

    GPIOD_DDR &= (uint8_t)~((1 << 0) | (1 << 2) | (1 << 3) | (1 << 4));
    GPIOD_CR1 |= ((1 << 0) | (1 << 2) | (1 << 3) | (1 << 4));
    GPIOD_CR2 &= (uint8_t)~((1 << 0) | (1 << 2) | (1 << 3) | (1 << 4));

    GPIOE_DDR &= (uint8_t)~(1 << 5);
    GPIOE_CR1 |= (1 << 5);
    GPIOE_CR2 &= (uint8_t)~(1 << 5);

    GPIOB_ODR |= LED_LCD_BIT;

    adc_init_ch3();
    lcd_init();
    lcd_clear();
    lcd_puts("Piston Ready 400");
    beep();
    delay_ms(800);

    for (i = 0; i < 7; i++) {
        position_adc[i] = eeprom_read(i);
    }

    setup_mode = false;
    current_target = 0xFF;
    motor_stop();
    lcd_clear();
    lcd_puts("CHE DO VAN HANH");

    while (1) {
        adc_val = read_adc();

        if (!setup_mode && check_enter_setup_combo(1500)) {
            setup_mode = true;
            motor_stop();
            beep();
            lcd_clear();
            lcd_puts("CHE DO CAI DAT");
            delay_ms(700);
            lcd_clear();
        }

        while (setup_mode) {
            adc_val = read_adc();

            if (VT3_PRESSED() && !VT4_PRESSED()) motor_forward();
            else if (VT4_PRESSED() && !VT3_PRESSED()) motor_backward();
            else motor_stop();

            if (VT5_PRESSED()) {
                setup_index = (setup_index < 6) ? (uint8_t)(setup_index + 1) : 0;
                beep();
                delay_ms(220);
            }
            if (VT6_PRESSED()) {
                setup_index = (setup_index > 0) ? (uint8_t)(setup_index - 1) : 6;
                beep();
                delay_ms(220);
            }

            if (VT1_PRESSED()) {
                motor_stop();
                save_current_position(setup_index);
                lcd_clear();
            }

            if (check_hold_exit_setup(1000)) {
                motor_stop();
                setup_mode = false;
                beep();
                lcd_clear();
                lcd_puts("THOAT CAI DAT");
                delay_ms(600);
                lcd_clear();
                lcd_puts("CHE DO VAN HANH");
                break;
            }

            lcd_gotoxy(0, 0);
            lcd_puts("SET:VT");
            lcd_putnum((uint16_t)(setup_index + 1));
            lcd_puts(" L:");
            if (position_adc[setup_index] <= 1023) {
                lcd_putnum3(adc_to_mm(position_adc[setup_index]));
                lcd_puts("mm ");
            } else {
                lcd_puts("---mm ");
            }
            display_live_adc(adc_val);
            delay_ms(60);
        }

        if (!setup_mode) {
            lcd_gotoxy(0, 0);
            lcd_puts("CHE DO VAN HANH ");
            display_live_adc(adc_val);

            check_position_buttons();

            if (current_target != 0xFF) {
                uint16_t target_adc = position_adc[current_target];

                if (target_adc > 1023) {
                    motor_stop();
                    lcd_clear();
                    lcd_puts("Chua cai VT");
                    lcd_putnum((uint16_t)(current_target + 1));
                    beep();
                    delay_ms(800);
                    lcd_clear();
                    current_target = 0xFF;
                    continue;
                }

                lcd_clear();
                lcd_puts("Den VT");
                lcd_putnum((uint16_t)(current_target + 1));
                lcd_puts(" T:");
                lcd_putnum3(adc_to_mm(target_adc));
                lcd_puts("mm");

                {
                    uint16_t check_adc = adc_val;
                    uint16_t stall_ms = 0;
                    uint8_t flip_count = 0;

                    while (1) {
                        uint8_t prev_target;
                        uint8_t want_up;
                        int16_t moved;

                        if (check_enter_setup_combo(1500)) {
                            motor_stop();
                            setup_mode = true;
                            beep();
                            lcd_clear();
                            lcd_puts("CHE DO CAI DAT");
                            delay_ms(700);
                            lcd_clear();
                            break;
                        }

                        adc_val = read_adc();
                        display_live_adc(adc_val);

                        if (reach(adc_val, current_target)) {
                            motor_stop();
                            lcd_clear();
                            lcd_puts("Da den VT");
                            lcd_putnum((uint16_t)(current_target + 1));
                            beep();
                            delay_ms(900);
                            lcd_clear();
                            break;
                        }

                        want_up = (adc_val < target_adc) ? 1 : 0;
                        if ((want_up && motor_pol) || (!want_up && !motor_pol)) {
                            motor_forward();
                        } else {
                            motor_backward();
                        }

                        moved = (int16_t)adc_val - (int16_t)check_adc;
                        if ((want_up && moved <= -12) || (!want_up && moved >= 12)) {
                            motor_stop();
                            delay_ms(200);
                            motor_pol ^= 1;
                            flip_count++;
                            check_adc = read_adc();
                            stall_ms = 0;
                        } else if ((want_up && moved >= 4) || (!want_up && moved <= -4)) {
                            check_adc = adc_val;
                            stall_ms = 0;
                            flip_count = 0;
                        } else {
                            stall_ms += 60;
                            if (stall_ms >= 1500) {
                                if (flip_count == 0) {
                                    motor_stop();
                                    delay_ms(200);
                                    motor_pol ^= 1;
                                    flip_count = 1;
                                    check_adc = read_adc();
                                    stall_ms = 0;
                                } else {
                                    motor_stop();
                                    lcd_clear();
                                    lcd_puts("Loi: Ket motor!");
                                    beep(); delay_ms(150); beep();
                                    delay_ms(900);
                                    lcd_clear();
                                    break;
                                }
                            }
                        }

                        prev_target = current_target;
                        check_position_buttons();
                        if (current_target != prev_target && current_target != 0xFF) {
                            if (position_adc[current_target] <= 1023) {
                                motor_stop();
                                beep();
                                target_adc = position_adc[current_target];
                                check_adc = adc_val;
                                stall_ms = 0;
                                flip_count = 0;
                                lcd_clear();
                                lcd_puts("Den VT");
                                lcd_putnum((uint16_t)(current_target + 1));
                                lcd_puts(" T:");
                                lcd_putnum3(adc_to_mm(target_adc));
                                lcd_puts("mm");
                            } else {
                                current_target = prev_target;
                            }
                        }
                        delay_ms(60);
                    }
                }
                current_target = 0xFF;
            }
            delay_ms(50);
        }
    }
}
