#include <string.h>
#include "test.h"
#include "packet.h"

static uint8_t out[2048];
static int out_len;
static void put(uint8_t b) { out[out_len++] = b; }

/* same bytes as tools/uart/test_protocol.py: HELLO, mode 1, model "cb120163" */
static const uint8_t golden[16] = {
    0xA5, 0x5A, 0x01, 0x09, 0x00, 0x01, 'c', 'b', '1', '2', '0', '1', '6', '3', 0x62, 0xD5
};

static int feed_all(pkt_decoder_t *d, const uint8_t *p, int n)
{
    int done = 0;
    for (int i = 0; i < n; i++) done += pkt_feed(d, p[i]);
    return done;
}

SUITE(packet)
{
    /* encoder matches the Python implementation */
    const uint8_t hello[9] = { 1, 'c', 'b', '1', '2', '0', '1', '6', '3' };
    out_len = 0;
    pkt_write(put, PKT_HELLO, hello, sizeof(hello));
    CHECK_EQ(out_len, 16);
    CHECK(memcmp(out, golden, sizeof(golden)) == 0);

    /* decoder: text before the packet is skipped */
    static uint8_t buf[1024];
    pkt_decoder_t d;
    pkt_decoder_init(&d, buf, sizeof(buf));
    const char *text = "recognition: preprocess 812 us\r\n";
    CHECK_EQ(feed_all(&d, (const uint8_t *)text, (int)strlen(text)), 0);
    CHECK_EQ(feed_all(&d, golden, 16), 1);
    CHECK(d.ready);
    CHECK_EQ(d.type, PKT_HELLO);
    CHECK_EQ(d.len, 9);
    CHECK(memcmp(buf, hello, 9) == 0);

    /* while a packet waits, input is ignored; release frees the decoder */
    CHECK_EQ(feed_all(&d, golden, 16), 0);
    pkt_release(&d);
    CHECK_EQ(d.ready, 0);

    /* corrupted payload: rejected and counted, the next packet still decodes */
    uint8_t bad[16];
    memcpy(bad, golden, 16);
    bad[8] ^= 0x01;
    CHECK_EQ(feed_all(&d, bad, 16), 0);
    CHECK_EQ(d.errors, 1);
    CHECK_EQ(feed_all(&d, golden, 16), 1);
    pkt_release(&d);

    /* repeated sync bytes before the real start */
    const uint8_t pre[3] = { 0xA5, 0xA5, 0xA5 };
    feed_all(&d, pre, 3);
    CHECK_EQ(feed_all(&d, golden + 1, 15), 1);         /* the last 0xA5 starts it */
    pkt_release(&d);

    /* a full IMAGE packet, payload in two parts */
    uint8_t head[3] = { 7, 0xFF, 0x03 }, img[784];
    for (int i = 0; i < 784; i++) img[i] = (uint8_t)(i * 7);
    out_len = 0;
    pkt_write2(put, PKT_IMAGE, head, 3, img, 784);
    CHECK_EQ(out_len, 2 + 3 + PKT_IMAGE_LEN + 2);
    CHECK_EQ(feed_all(&d, out, out_len), 1);
    CHECK_EQ(d.type, PKT_IMAGE);
    CHECK_EQ(d.len, PKT_IMAGE_LEN);
    CHECK_EQ(buf[0], 7);
    CHECK_EQ(buf[1] | (buf[2] << 8), 0x03FF);
    CHECK(memcmp(buf + 3, img, 784) == 0);
    pkt_release(&d);

    /* a length larger than the buffer cannot be ours: resynchronize */
    pkt_decoder_t small;
    uint8_t sbuf[16];
    pkt_decoder_init(&small, sbuf, sizeof(sbuf));
    CHECK_EQ(feed_all(&small, out, out_len), 0);
    CHECK(small.errors >= 1);
    CHECK_EQ(feed_all(&small, golden, 16), 1);

    /* zero-length packet */
    out_len = 0;
    pkt_write(put, 0x7E, 0, 0);
    pkt_release(&small);
    CHECK_EQ(feed_all(&small, out, out_len), 1);
    CHECK_EQ(small.len, 0);
}
