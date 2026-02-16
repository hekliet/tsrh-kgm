#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <byteswap.h>
#include <time.h>

#include "crc32_table.h"
#include "section_10_table.h"

#define ROL(d, n) (d << n) | (d >> (32 - n))
#define ROR(d, n) (d << (32 - n)) | (d >> n)

/*
 * Constants used in scramble() function
 */
#define K0 0x74BB0851u
#define K1 0x698098D8u
#define K2 0x28955B88u
#define K3 0x2B96AFFu
#define K4 0x57CFB9EDu
#define K5 0x4787C62Au
#define K6 0xA83F051u
#define K7 0x05595558u
#define K8 0x28955B88u
#define K9 0x242070DBu
#define KA 0x173848AAu
#define KB 0x28955B88u

/*
 * Newton-Raphson solver for quintic
 */
float solve_quintic(float k5, float k2, float k1, float k0, float initial_guess) {
    float x = initial_guess;
    float fx, f_prime;

    for (int i = 0; i < 100; i++) {
        float x2 = x * x;
        float x4 = x2 * x2;
        float x5 = x4 * x;

        fx = k5 * x5 + k2 * x2 + k1 * x + k0;
        f_prime = 5.0f * k5 * x4 + 2.0f * k2 * x + k1;

        if (fabsf(f_prime) < 1e-20f) break;

        float delta = fx / f_prime;
        x = x - delta;

        if (fabsf(delta) < 1e-10f) break;
    }
    return x;
}

/**
 * Wrapper that searches for a root satisfying |x| >= 7.77
 */
float solve_quintic_bounded(float k5, float k2, float k1, float k0) {
    float search_points[] = {100.0f, 50.0f, -50.0f, 10.0f, -10.0f, 1.0f};
    int num_guesses = sizeof(search_points) / sizeof(float);

    for (int i = 0; i < num_guesses; i++) {
        float root = solve_quintic(k5, k2, k1, k0, search_points[i]);

        if (!isnan(root) && !isinf(root)) {
            if (fabsf(root) >= 7.77f) {
                return root; // Found it!
            }
        }
    }

    return NAN;
}

uint32_t scramble(uint32_t temp) {
    for (int i=0; i<2004; i++) {
        temp += K0;
        temp = ROR(temp, 22);
        temp ^= K1;
        temp -= K2;

        temp = ROL(temp, 9);
        temp += K3;

        temp = ROR(temp, 14);
        temp ^= K4;
        temp -= K5;

        temp = ROL(temp, 7);
        temp += K6;

        temp = ROR(temp, 18);
        temp ^= K7;
        temp -= K8;

        temp = ROL(temp, 7);
        temp += K9;

        temp = ROR(temp, 14);
        temp ^= KA;
        temp -= KB;

        temp = ROL(temp, 7);
    }
    return temp;
}

uint32_t calculate_username_hash(const uint8_t *data, uint32_t length) {
    uint32_t crc = 0x54535268;  // Seed: "TSRh"

    for (uint32_t i = 0; i < length; i++) {
        uint8_t b = data[i];
        crc = (crc >> 8) ^ crc32_table[(b ^ crc) & 0xFF];
    }

    return ~crc;
}

char username[80];
uint32_t section1;
uint32_t section2;
uint32_t section3;
uint32_t section4;

/*
 * Based on username
 */
uint32_t hash1;
uint8_t username_sum;
uint8_t byte_49;
uint8_t byte_4a;
uint8_t byte_4b;
uint8_t value_40;
uint8_t value_44;
uint32_t value_48;

/*
 * Based on username and section3
 */
float value_24;

/*
 * Based on username and section2
 */
float sin_val;
float value_2c;

/*
 * Based on username, section1 and section2
 */
float value_30;

/*
 * Coefficients of the quintic
 */
float k0, k1, k2, k5;

void calc_username_based_values() {
    uint32_t username_len = strlen(username);
    hash1 = calculate_username_hash(username, username_len);

    username_sum = 0;
    for (int i = 0; i < username_len; i++) {
        username_sum += username[i];
    }

    uint32_t uVar11 = ~(hash1 + 0xA7DEAD55 ^ hash1);
    byte_49 = uVar11 & 0xF;
    byte_4a = ((uVar11 >> 8) & 0xF) | 2;
    byte_4b = (uVar11 >> 16) & 0xF;

    uint32_t not_hash1 = ~hash1;

    char strbuf[9] = "00000000";
    sprintf(strbuf, "%08X", ~hash1);
    uint32_t hash2 = calculate_username_hash(strbuf, 8);

    value_48 = (~hash2 & 0xFFFF) | 0x40001;    // 0x40001 .. 0x4FFF1
    int value_20 = ~hash2 + 0x54535268;
    value_44 = ((value_20 >> 8) & 0xDF) + 1;   // 01..E0
    value_40 = (value_20 & 0xF7) + 1;          // 01..F8
}

void calc_section2_hiword_and_value_24() {
    uint32_t temp = scramble(section3);
    uint32_t result = temp ^ ~hash1 ^ 0x7446u;
    uint16_t low_result = result & 0xFFFFu;

    int count1 = 0;
    for (int i = 0; i < 255; i++) {
        if (section_10_table[i] - (low_result & 0xFF) == 0) {
            break;
        }
        count1++;
    }

    int count2 = 0;
    for (int i = 0; i < 255; i++) {
        if (section_10_table[i] - ((low_result >> 8) & 0xFF) == 0) {
            break;
        }
        count2++;
    }

    uint16_t interleaved = 0;
    for (int i = 0; i < 8; i++) {
        interleaved = (interleaved << 1) | ((count1 >> i) & 1);
        interleaved = (interleaved << 1) | ((count2 >> i) & 1);
    }

    section2 = (((uint32_t)interleaved) << 16) | (section2 & 0xFFFF);

    uint32_t _interl_const = 0x40b30ed0;
    float interl_const = *(float*)&_interl_const;
    value_24 = (float)((uint8_t)(interleaved - username_sum)) * interl_const * interl_const;
}

void calc_sin_val_and_value_2c() {
    uint8_t section2__5 = (section2 >> 8) & 0xF;
    uint8_t section2__4 = (section2 >> 12) & 0xF;

    uint32_t _u32_pidiv8 = 0x3ec90fdb;
    float PI_DIV_8 = *(float*)&_u32_pidiv8;
    float angle = (section2__4 + byte_49) * PI_DIV_8;
    sin_val = sin(angle); // {0, ±0.382, ±0.707, ±0.923, ±1}

    //                            [0, 3.907] u [7.925, 7.994]
    //                        ------------------------------------
    value_2c = log10f(2.0f) * log2f((float)(byte_4a - section2__5)); // [0, 1.176] u [2.386, 2.407]
    //                                      ---------------------
    //                                      [0, 15] u [243, 255]
}

void calc_value_30() {
    uint8_t section2__6 = (section2 >> 4) & 0xF;

    char strbuf[9] = "00000000";
    sprintf(strbuf, "%08X", section1 ^ 0x2099);
    uint32_t hash3 = calculate_username_hash(strbuf, 8);

    uint8_t nibble_hash3 = (hash3 >> 4) & 0xF;
    uint8_t term1_byte = nibble_hash3 - byte_4b;
    int32_t term1 = (int32_t)term1_byte;

    uint8_t term2_byte = (section2__6 ^ 3) - byte_4b;
    int32_t term2 = (int32_t)term2_byte;

    value_30 = (float)(term1 + term2); // 0 .. 30
}

void calc_coefficients() {
    k5 = value_30 + value_2c;               // k5 is in [0, 32.407]
    k2 = sin_val + value_40;                // k2 is in [0, 249]
    k1 = value_44;                          // k1 is in [1, 224]
    k0 = value_24 - fabsf((float)value_48); // k0 is in [-262145, 335649.119]
}

void calc_section4(float root) {
    uint32_t _f = *(uint32_t*)&root;
    _f ^= 0xFADEC0DE;
    _f += ~hash1;
    section4 = bswap_32(_f);
}

uint32_t urand() {
    return ((uint32_t)rand() << 17) |
           ((uint32_t)rand() << 2)  |
           ((uint32_t)rand() & 0x03);
}

void randomize() {
    // RAND_MAX is 0x7FFF in mingw32.
    section1 = rand();
    section3 = urand();
    section2 = urand() | 0xF;
    if (((section2 >> 8) & 0xF) == byte_4a)
        section2 = (section2 & 0xFFFFF0FF) | (((byte_4a + 1) & 0xF) << 8);
}

int main(int argc, char *argv[]) {
    srand(time(NULL));

    char *line = NULL;
    size_t len = 0;
    if (getline(&line, &len, stdin) == -1) return 1;
    line[strcspn(line, "\n")] = '\0';
    if (strlen(line) > 79) return 1;
    strcpy(username, line);

    calc_username_based_values();

    int pass = 0;
    float root;
    do {
        randomize();
        calc_section2_hiword_and_value_24();
        calc_sin_val_and_value_2c();
        calc_value_30();
        calc_coefficients();
        root = solve_quintic_bounded(k5, k2, k1, k0);
        pass++;
    } while (isnan(root));

    calc_section4(root);
    printf("%04X-%08X-%08X-%08X\n", section1, section2, section3, section4);

    return 0;
}
