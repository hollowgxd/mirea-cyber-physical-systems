#include <assert.h>
#include <stdio.h>
#include "logic.c"

// Соединяет передатчик и приёмник двумя очередями. Передаёт разборщику по одному символу. Для
// STEP ждёт завершения шагов и только потом сверяет каждый байт ответа.
static void exchange(Receiver *r, Motors *m, const char *cmd, const char *ans) {
    Link a = {0}, b = {0};
    unsigned t = 0;
    int result = 0;
    assert(send_text(&a, cmd));
    while (a.count) {
        result = receive(r, m, (char)pop(&a), t++);
    }
    if (result == PENDING) {
        assert(m->left > 0);
        int start = m->position;
        while (m->left && t < 50000) {
            int edge = step_tick(m, t);
            if (edge && !m->left)
                result = OK;
            ++t;
        }
        assert(result == OK && m->position != start);
    }
    assert(result == OK || result == ERROR || result == STATE);
    assert(reply_to(&b, m, result));
    printf("8,%s,%s,%d,%u,%u\n", cmd, ans, m->position, m->angle, t);
    while (*ans)
        assert(pop(&b) == *ans++);
    assert(pop(&b) == -1);
}

// Последовательно проверяет восемь тем: порт, светофор, таймеры, ШИМ, приводы, АЦП, экран и
// последовательный обмен. Число перед запятой в журнале показывает номер опыта.
int main(void) {
    Config cfg = configure();
    assert(cfg.core_hz == 8000000 && cfg.gpio_b_crl == 2);
    led_write(&cfg, 1);
    assert(cfg.odr_b == 1);
    led_write(&cfg, 0);
    assert(cfg.odr_b == 0);
    printf("1,%u,%u,%u\n", cfg.core_hz, cfg.apb_hz, cfg.gpio_b_crl);
    Light l = {0}, quiet = {0};
    Time tm = {0};
    unsigned prev = 0, prevled = 0, edges[] = {0, 0, 0};
    assert(elapsed(5u, 0xfffffffbu, 10) && !elapsed(5u, 0xfffffffbu, 11));
    assert((cfg.psc2 + 1) * (cfg.arr2 + 1) == 4000000);
    assert((cfg.psc4 + 1) * (cfg.arr4 + 1) == 8000);
    for (unsigned t = 0; t <= 21000; t++) {
        if (t) {
            tim4_update(&tm);
            if (t % 500 == 0)
                tim2_update(&tm);
        }
        unsigned key = (t >= 8000 && t < 8002) || (t >= 8006 && t < 8120);
        unsigned lamps = traffic(&l, tm.ms, key);
        unsigned ref = traffic(&quiet, tm.ms, 0);
        unsigned phase = t % 14000;
        unsigned expected = phase < 5000 ? 1 : phase < 7000 ? 3 : phase < 12000 ? 4 : 2;
        assert(ref == expected);
        assert(lamps == (t < 14000 ? expected : t < 19000 ? 9 : t < 21000 ? 3 : 4));
        assert(!(lamps & 8) || (lamps & 7) == 1);
        if (lamps != prev)
            printf("2,%u,%u,%u\n", t, lamps, l.pending);
        if (t <= 2000 && prevled != tm.leds)
            printf("3,%u,%u\n", t, tm.leds);
        if (t <= 2000)
            for (unsigned i = 0; i < 3; i++)
                edges[i] += ((prevled ^ tm.leds) >> i) & 1;
        prev = lamps;
        prevled = tm.leds;
    }
    assert(edges[0] == 8 && edges[1] == 4 && edges[2] == 2 && tm.half_ticks == 42);
    assert((cfg.psc3 + 1) * (cfg.arr3 + 1) == 8000);
    assert(fade(0) == 0 && fade(1000) == 1000 && fade(2000) == 0);
    for (unsigned t = 0; t <= 2000; t++) {
        assert(fade(t) <= 1000 && fade(t) == fade(2000 - t));
        if (t % 100 == 0)
            printf("4,%u,%u\n", t, fade(t));
    }
    assert(adjust(980, 1, 0) == 1000 && adjust(30, 0, 1) == 0 && adjust(300, 1, 1) == 300);
    assert(adjust(500, 1, 0) == 550 && adjust(500, 0, 1) == 450);
    assert((cfg.psc1 + 1) * (cfg.arr1 + 1) == 160000);
    assert(pulse_us(0) == 1000 && pulse_us(90) == 1500 && pulse_us(180) == 2000);
    for (unsigned raw = 0; raw < 4096; raw++) {
        assert(knob_deg(raw) <= 180 && knob_ms(raw) >= 2 && knob_ms(raw) <= 20);
        assert(mv(raw) <= 3300 && pct(raw) <= 100);
        int delta = (int)(4095 * mv(raw)) - (int)(3300 * raw);
        assert(delta >= -2047 && delta <= 2047);
        if (raw % 1024 == 0 || raw == 4095) {
            printf("5,%u,%u,%u,%u\n", raw, knob_deg(raw), pulse_us(knob_deg(raw)), knob_ms(raw));
            printf("6,%u,%u,%u\n", raw, mv(raw), pct(raw));
        }
    }
    LCD screen = {0};
    for (unsigned t = 0; t < 1000; t++) {
        unsigned raw = (t / 200) * 1024;
        if (raw > 4095)
            raw = 4095;
        if (show(&screen, t, raw))
            printf("7,%u,%s,%s\n", t, screen.line[0], screen.line[1]);
    }
    assert(screen.draws == 5 && screen.writes < 160);
    assert(eq(screen.line[0], "U=3.300 V", 9) && eq(screen.line[1], "ADC=4095  100%", 14));
    assert(show(&screen, 1000, 4095) == 0 && show(&screen, 1200, 4096) == 0);
    assert(mv(2048) == 1650 && mv(0) == 0 && mv(4095) == 3300);
    assert(cfg.brr2 == 69);
    Motors m = {.period = 5};
    Receiver r = {0};
    exchange(&r, &m, "SERV:090;", "OK");
    exchange(&r, &m, "STEP:FWD,200;", "OK");
    exchange(&r, &m, "STEP:REV,100;", "OK");
    exchange(&r, &m, "STATUS?", "A=090 P=+000100");
    exchange(&r, &m, "SERV:181;", "ERROR");
    exchange(&r, &m, "STEP:FWD,0;", "ERROR");
    exchange(&r, &m, "STEP:ABC,1;", "ERROR");
    exchange(&r, &m, "SERV:0z0;", "ERROR");
    exchange(&r, &m, "STEP:REV,2001;", "ERROR");
    exchange(&r, &m, "123456789012345678901234567890;", "ERROR");
    assert(m.position == 100 && m.angle == 90);
    exchange(&r, &m, "SERV:180;", "OK");
    assert(receive(&r, &m, 'S', 1) == NONE && receive(&r, &m, ';', 102) == ERROR);
    assert(step_start(&m, 1, 2, 0xfffffffdu) && !step_start(&m, 1, 1, 1));
    assert(!step_tick(&m, 1) && step_tick(&m, 2) && !step_tick(&m, 6) && step_tick(&m, 7));
    assert(m.position == 102);
    Link ring = {0};
    for (unsigned i = 0; i < 64; i++)
        assert(push(&ring, (uint8_t)i));
    assert(!push(&ring, 0));
    for (unsigned i = 0; i < 64; i++)
        assert(pop(&ring) == (int)i);
    puts("PASS,8 projects; 21001 signal states; 4096 ADC codes; LCD and USART");
    return 0;
}
