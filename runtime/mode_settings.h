/* Shared settings actions. Reads the stored seed before every explicit action. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

static uint32_t stored_seed(void) {
    char value[32] = "";
    MODE_GET("randomizer_seed", value, sizeof value);
    return (uint32_t)strtoul(value, NULL, 10);
}
static int mode_enabled(const char *key) {
    char value[8] = "";
    return MODE_GET(key, value, sizeof value) && !strcmp(value, "1");
}
static void write_seed(int initial) {
    uint32_t old = stored_seed(), value = old;
#ifdef _WIN32
    unsigned int random_value;
    if (rand_s(&random_value) == 0) value = random_value;
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (f) { if (fread(&value, sizeof value, 1, f) != 1) value = old; fclose(f); }
#endif
    if (!value || value == old) value = old == UINT32_MAX ? 1 : old + 1;
    char text[16];
    snprintf(text, sizeof text, "%u", (unsigned)value);
    option_write(MODE_PATH, "randomizer_seed", text, initial);
}
static void generate_seed(void) { write_seed(0); }
static void toggle_randomizer(void) {
    int on = mode_enabled("randomizer");
    if (!on && !stored_seed()) {
        write_seed(1);
        if (!stored_seed()) return;
    }
    MODE_SET("randomizer", on ? "0" : "1");
}
static const char *seed_button(void) {
    static char label[64];
    snprintf(label, sizeof label, "Generate New Seed (Seed: %u)", (unsigned)stored_seed());
    return label;
}
