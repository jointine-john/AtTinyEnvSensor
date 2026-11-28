/*
 * Digispark test node: sends the same 433 MHz frames as the sensor node,
 * every INTERVAL_S seconds, from a Digispark board.
 *
 * Differences from sensor-node/src/main.c:
 *   - Runs at 16.5 MHz from the PLL (the Digispark's fuses), not 1 MHz.
 *   - Leaves PB3/PB4 (USB D-/D+) as inputs: PB3 has a 1.5k pull-up, so
 *     driving it low would waste ~3 mA.
 *   - Sleeps in 1 s watchdog periods so short test intervals work.
 *   - With FAKE_SENSOR, sends a ramping fake temperature instead of
 *     reading a sensor, so only the transmitter needs wiring.
 *
 * Pins (Digispark labels):
 *   P0 PB0 - sensor SDA
 *   P1 PB1 - transmitter DATA (the onboard LED flickers while sending)
 *   P2 PB2 - sensor SCL
 *   P3/P4  - USB, unused
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/power.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <util/delay.h>

#include "protocol.h"
#include "i2c.h"
#include "sensor.h"
#include "radio.h"

#ifndef NODE_ID
#define NODE_ID 251
#endif

#ifndef INTERVAL_S
#define INTERVAL_S 10
#endif

#ifndef BANDGAP_MV
#define BANDGAP_MV 1100
#endif

#define WDT_16MS 0
#define WDT_1S   (_BV(WDP2) | _BV(WDP1))

EMPTY_INTERRUPT(WDT_vect);

static void sleep_wdt(uint8_t prescale)
{
    cli();
    wdt_reset();
    MCUSR &= ~_BV(WDRF);
    WDTCR = _BV(WDCE) | _BV(WDE);
    WDTCR = _BV(WDIE) | prescale;

    set_sleep_mode(SLEEP_MODE_PWR_DOWN);
    sleep_enable();
    sei();
    sleep_cpu();
    sleep_disable();

    cli();
    WDTCR = _BV(WDCE) | _BV(WDE);
    WDTCR = 0;
    sei();
}

void sleep_16ms(void)
{
    sleep_wdt(WDT_16MS);
}

static uint16_t read_vcc_mv(void)
{
    power_adc_enable();
    ADMUX = _BV(MUX3) | _BV(MUX2);                              /* Vbg vs VCC */
    ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);  /* /128 = 129 kHz */
    _delay_ms(2);

    ADCSRA |= _BV(ADSC);
    while (ADCSRA & _BV(ADSC))
        ;
    ADCSRA |= _BV(ADSC);
    while (ADCSRA & _BV(ADSC))
        ;
    uint16_t adc = ADC;

    ADCSRA = 0;
    power_adc_disable();
    return adc ? (uint16_t)(((uint32_t)BANDGAP_MV * 1024) / adc) : 0;
}

#ifdef FAKE_SENSOR
void sensor_init(void) {}

/* 20.00 to 21.90 degC in 0.1 steps, so each packet is easy to tell apart. */
uint8_t sensor_read(int16_t *temp_c100, uint16_t *rh_c100)
{
    static uint8_t step;
    *temp_c100 = 2000 + 10 * step;
    *rh_c100 = 5000;
    step = (step + 1) % 20;
    return 1;
}
#endif

int main(void)
{
    clock_prescale_set(clock_div_1);

    ACSR |= _BV(ACD);
    ADCSRA = 0;
    power_all_disable();

    DDRB = 0;
    PORTB = 0;

    radio_init();
    i2c_init();
    sensor_init();

    uint8_t seq = 0;
    uint8_t packet[PROTO_MAX_PACKET_LEN];

    for (;;) {
        int16_t temp;
        uint16_t rh;

        uint8_t n = proto_begin(packet, NODE_ID, seq++, read_vcc_mv());
        if (sensor_read(&temp, &rh)) {
            n = proto_put16(packet, n, PROTO_TEMPERATURE, (uint16_t)temp);
            n = proto_put16(packet, n, PROTO_HUMIDITY, rh);
        } else {
            n = proto_put8(packet, n, PROTO_STATUS, PROTO_STATUS_SENSOR_ERROR);
        }
        radio_send(packet, proto_end(packet, n));

        for (uint16_t s = 0; s < INTERVAL_S; s++)
            sleep_wdt(WDT_1S);
    }
}
