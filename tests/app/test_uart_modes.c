/* Data collection and UART input screens, talking packets over the simulated UART. */
#include <string.h>
#include "test.h"
#include "sim.h"
#include "sim_scenes.h"
#include "sim_strokes.h"
#include "ui.h"
#include "io.h"
#include "packet.h"
#include "recog.h"
#include "model_selftest.h"

extern uint8_t sim_uart_tx[];
extern int sim_uart_tx_len;
void sim_uart_rx(const uint8_t *p, int n);
int sim_uart_rx_hooked(void);

static uint8_t pbuf[2048];
static pkt_decoder_t dec;

/* returns the next packet the kit sent (type, or 0 if none); payload in pbuf */
static int tx_pos;
static int next_packet(void)
{
    while (tx_pos < sim_uart_tx_len) {
        if (pkt_feed(&dec, sim_uart_tx[tx_pos++])) {
            int t = dec.type;
            pkt_release(&dec);
            return t;
        }
    }
    return 0;
}

static uint8_t out[1024];
static int out_len;
static void put(uint8_t b) { out[out_len++] = b; }

SUITE(uart_modes)
{
    sim_reset(0);
    sim_uart_tx_len = 0;
    tx_pos = 0;
    pkt_decoder_init(&dec, pbuf, sizeof(pbuf));
    ui_init(SCR_HOME);

    /* ---- data collection ---- */
    sim_tap(42, 219);
    sim_tap(87, 82);
    CHECK_EQ(ui_current(), SCR_COLLECT);
    CHECK_EQ(next_packet(), PKT_HELLO);
    CHECK_EQ(dec.len, PKT_HELLO_LEN);
    CHECK_EQ(pbuf[0], HELLO_COLLECT);
    CHECK(memcmp(pbuf + 1, MODEL_ID, 8) == 0);

    sim_tap(160, 64);                       /* 다음: label 1 */
    sim_write_char('1');
    CHECK_EQ(next_packet(), PKT_SAMPLE);
    CHECK_EQ(dec.len, PKT_SAMPLE_LEN);
    CHECK_EQ(pbuf[0], 1);
    int ink = 0;
    for (int i = 1; i <= 784; i++) ink += pbuf[i] > 0;
    CHECK(ink > 20);

    sim_press(SW2);                         /* next label: 2 */
    sim_write_char('7');
    CHECK_EQ(next_packet(), PKT_SAMPLE);
    CHECK_EQ(pbuf[0], 2);
    sim_tap(36, 64);                        /* 이전 */
    sim_tap(36, 64);
    sim_write_char('0');
    CHECK_EQ(next_packet(), PKT_SAMPLE);
    CHECK_EQ(pbuf[0], 0);
    sim_tap(282, 19);
    CHECK_EQ(ui_current(), SCR_HOME);

    /* ---- UART input ---- */
    sim_tap(42, 219);
    sim_tap(232, 82);
    CHECK_EQ(ui_current(), SCR_UART_IN);
    CHECK(sim_uart_rx_hooked());
    CHECK_EQ(next_packet(), PKT_HELLO);
    CHECK_EQ(pbuf[0], HELLO_UART_INPUT);

    for (int n = 0; n < MODEL_SELFTEST_N; n++) {
        uint8_t head[3] = { (uint8_t)(40 + n), (uint8_t)MASK_ALL, (uint8_t)(MASK_ALL >> 8) };
        out_len = 0;
        pkt_write2(put, PKT_IMAGE, head, 3, model_selftest_pixels[n], 784);
        /* some log text and a corrupted copy first: both ignored */
        sim_uart_rx((const uint8_t *)"noise\r\n", 7);
        out[10] ^= 0x40;
        sim_uart_rx(out, out_len);
        sim_wait(20);
        CHECK_EQ(next_packet(), 0);
        out[10] ^= 0x40;
        sim_uart_rx(out, out_len);
        sim_wait(20);
        CHECK_EQ(next_packet(), PKT_RESULT);
        CHECK_EQ(dec.len, PKT_RESULT_LEN);
        CHECK_EQ(pbuf[0], 40 + n);
        /* the kit's logits are the TFLite reference logits */
        CHECK(memcmp(pbuf + 4, model_selftest_logits[n], MODEL_CLASSES) == 0);
    }

    /* leaving the screen stops listening */
    sim_tap(282, 19);
    CHECK_EQ(ui_current(), SCR_HOME);
    CHECK(!sim_uart_rx_hooked());
    CHECK_EQ(sim_errors, 0);
}
