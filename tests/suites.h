/* suites.h - X-macro list of test suites; add one line per tests/test_*.c */
#define TEST_SUITES(X) \
    X(tone)            \
    X(debounce)        \
    X(font)            \
    X(crc_store)       \
    X(touch_cal)       \
    X(touch_track)     \
    X(stroke)          \
    X(canvas)          \
    X(preprocess)      \
    X(mlp)             \
    X(recog)           \
    X(quiz)            \
    X(calc)            \
    X(packet)          \
    X(wirecheck)
